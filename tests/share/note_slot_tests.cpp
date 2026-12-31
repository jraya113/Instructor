// Notes of operators, as the server for a shared instruction takes them

#include "instructor/share/server.hpp"

#include "test_files.hpp"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace {

using namespace std::string_literals;
using instructor::share::BrowserNote;
using instructor::share::Server;
using instructor::test::TestFolder;
using nlohmann::json;

constexpr auto kBytes = "application/octet-stream";
const std::string kJpeg = "\xff\xd8\xff\xe0 a picture\nwith two lines";

json Written() {
    return {{"kind", "tool"}, {"text", "It needs\n30 Nm"}, {"about", {"Torque wrench, 25 Nm"}}, {"name", "Sam"}, {"step", "step-2"}, {"station", "a"}, {"place", "l"}};
}

/// A shared instruction that takes notes
struct Shared {
    TestFolder folder;
    std::mutex mutex;
    std::vector<BrowserNote> notes;
    std::vector<std::string> asked;
    std::string problem; // What the author's side answers
    Server server;
    std::string host;
    std::string path;

    explicit Shared(bool takesNotes = true) {
        std::ofstream(folder / "index.html") << "<p>Pump</p>";
        using Taken = instructor::core::Result<std::string>;
        instructor::share::NoteKeeper keeper;
        if (takesNotes) {
            keeper.take = [this](const BrowserNote& note) {
                const std::scoped_lock lock(mutex);
                notes.push_back(note);
                return problem.empty() ? Taken::Success("n" + std::to_string(notes.size())) : Taken::Failure(problem);
            };
            keeper.find = [this](const std::vector<std::string>& ids) {
                const std::scoped_lock lock(mutex);
                asked = ids;
                return std::vector<instructor::share::NoteState>{{"n1", "tool", "Text", {"Wrench"}, "step-2", "done", "It is the long one now"}};
            };
        }
        const auto started = server.Start("127.0.0.1", folder / "", keeper);
        EXPECT_TRUE(started) << started.error;
        const auto slash = started.value.find('/', "http://"s.size());
        host = started.value.substr(0, slash);
        path = started.value.substr(slash);
    }

    [[nodiscard]] int Send(const std::string& body, const char* type = kBytes) const {
        const auto answer = httplib::Client(host).Post(path + "notes", body, type);
        return answer ? answer->status : 0;
    }
};

TEST(BrowserNote, ArrivesWithItsPicture) {
    Shared shared;
    const auto offer = httplib::Client(shared.host).Get(shared.path + "notes");
    ASSERT_TRUE(offer);
    EXPECT_EQ(json::parse(offer->body)["takesNotes"], true);
    EXPECT_EQ(shared.Send(Written().dump() + "\n" + kJpeg), 200);
    EXPECT_EQ(shared.Send(Written().dump() + "\n"), 200) << "Without a picture";
    ASSERT_EQ(shared.notes.size(), 2U);
    const auto& note = shared.notes[0];
    EXPECT_EQ(note.kind, "tool");
    EXPECT_EQ(note.text, "It needs\n30 Nm");
    EXPECT_EQ(note.about, std::vector{"Torque wrench, 25 Nm"s});
    EXPECT_EQ(note.name, "Sam");
    EXPECT_EQ(note.step, "step-2");
    EXPECT_EQ(note.station, "a");
    EXPECT_EQ(note.place, "l");
    EXPECT_EQ(note.picture, kJpeg);
    EXPECT_EQ(httplib::Client(shared.host).Get(shared.path)->body, "<p>Pump</p>");
}

TEST(BrowserNote, FindsItsAnswer) {
    Shared shared;
    httplib::Client client(shared.host);
    EXPECT_EQ(json::parse(client.Post(shared.path + "notes", Written().dump() + "\n", kBytes)->body)["id"], "n1");
    EXPECT_TRUE(json::parse(client.Get(shared.path + "notes")->body)["notes"].empty()) << "Nobody gets the notes of others";
    EXPECT_TRUE(json::parse(client.Get(shared.path + "notes?ids=" + std::string(5000, 'x'))->body)["notes"].empty());
    EXPECT_TRUE(shared.asked.empty());
    const auto found = json::parse(client.Get(shared.path + "notes?ids=n1.n7")->body)["notes"];
    EXPECT_EQ(shared.asked, (std::vector{"n1"s, "n7"s}));
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0], (json{{"id", "n1"}, {"kind", "tool"}, {"text", "Text"}, {"about", {"Wrench"}}, {"step", "step-2"}, {"state", "done"}, {"answer", "It is the long one now"}}));
}

TEST(BrowserNote, IsNotTakenWhenTheAuthorDoesNotWantIt) {
    Shared shared(false);
    EXPECT_EQ(httplib::Client(shared.host).Get(shared.path + "notes")->status, 404);
    EXPECT_NE(shared.Send(Written().dump() + "\n"), 200);
    EXPECT_TRUE(shared.notes.empty());
}

TEST(BrowserNote, NothingElseIsTaken) {
    Shared shared;
    const auto with = [](const char* name, const json& value) {
        auto j = Written();
        j[name] = value;
        return j.dump() + "\n";
    };
    for (const auto& body : {""s, "\n"s, "no JSON\n"s, "[]\n"s, Written().dump(), Written().dump() + "\nMZ a program", Written().dump() + "\n\x89PNG\r\n\x1a\n",
                             with("text", std::string(9000, 'x')), with("name", std::string(500, 'x')), with("step", 2), with("about", "one"),
                             with("about", json(std::vector(60, "x"s))), with("about", {std::string(500, 'x')}), std::string(40000, '[') + "\n"}) {
        EXPECT_EQ(shared.Send(body), 400) << body.substr(0, 60);
    }
    EXPECT_EQ(shared.Send(Written().dump() + "\n", "text/plain"), 400) << "A page from elsewhere could send this";
    const auto large = shared.Send(Written().dump() + "\n" + kJpeg + std::string(3'000'000, 'x'));
    EXPECT_TRUE(large == 413 || large == 0) << large;
    httplib::Client client(shared.host);
    EXPECT_EQ(client.Post("/wrongcode123/notes", Written().dump() + "\n", kBytes)->status, 404);
    EXPECT_EQ(client.Post(shared.path + "index.html", "changed", kBytes)->status, 404);
    EXPECT_TRUE(shared.notes.empty());
}

TEST(BrowserNote, OneDeviceCannotFloodTheAuthor) {
    Shared shared;
    for (int i = 0; i < 10; ++i) {
        EXPECT_EQ(shared.Send(Written().dump() + "\n"), 200) << i;
    }
    EXPECT_EQ(shared.Send(Written().dump() + "\n"), 429);
    EXPECT_EQ(shared.notes.size(), 10U);
}

TEST(BrowserNote, TheOperatorHearsWhatWentWrong) {
    Shared shared;
    shared.problem = "The shop folder is away.";
    const auto answer = httplib::Client(shared.host).Post(shared.path + "notes", Written().dump() + "\n", kBytes);
    ASSERT_TRUE(answer);
    EXPECT_EQ(answer->status, 503);
    EXPECT_EQ(answer->body, "The shop folder is away.");
}

} // namespace
