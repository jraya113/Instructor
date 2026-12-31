#include "instructor/share/phone_inbox.hpp"

#include "test_files.hpp"

#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

namespace {

using instructor::share::PhoneFile;
using instructor::share::PhoneInbox;
using instructor::share::PhonePage;
using instructor::test::TestFolder;
namespace fs = std::filesystem;
using namespace std::string_literals;

constexpr auto kThisComputer = "127.0.0.1";
constexpr auto kAnyBytes = "application/octet-stream";
const std::string kJpeg = "\xff\xd8\xff\xe0 a picture"s;
const std::string kMov = "\0\0\0\x18"s + "ftypqt  a video";

/// A running inbox, and what it has received
class Phone {
public:
    Phone() {
        const auto started = inbox.Start(kThisComputer, {"<p>Page</p>", "Pump \"A\"", {{"s1", "1. Base"}, {"s2", "2. Cover"}}, "s2"}, folder / "",
                                         [this](PhoneFile file) {
                                             const std::scoped_lock lock(guard);
                                             files.push_back(std::move(file));
                                         });
        EXPECT_TRUE(started) << started.error;
        const auto slash = started.value.find('/', "http://"s.size());
        host = started.value.substr(0, slash);
        path = started.value.substr(slash);
    }

    [[nodiscard]] int Send(const std::string& to, const std::string& bytes) {
        const auto answer = httplib::Client(host).Post(to, bytes, kAnyBytes);
        return answer ? answer->status : 0;
    }

    TestFolder folder;
    std::mutex guard;
    std::vector<PhoneFile> files;
    PhoneInbox inbox; // Ends first
    std::string host;
    std::string path;
};

std::string Read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

TEST(PhoneInbox, GivesOutThePageAndTheSteps) {
    Phone phone;
    httplib::Client client(phone.host);
    const auto page = client.Get(phone.path);
    ASSERT_TRUE(page);
    EXPECT_EQ(page->body, "<p>Page</p>");
    EXPECT_NE(page->get_header_value("Content-Security-Policy").find("default-src 'none'"), std::string::npos);
    const auto answer = client.Get(phone.path + "setup.json");
    ASSERT_TRUE(answer);
    const auto setup = nlohmann::json::parse(answer->body);
    EXPECT_EQ(setup["title"], "Pump \"A\"");
    EXPECT_EQ(setup["chosen"], "s2");
    EXPECT_EQ(setup["steps"][0]["name"], "1. Base");
    EXPECT_EQ(setup["largestFile"], PhoneInbox::kLargestFile);
}

TEST(PhoneInbox, TakesPicturesAndVideosForAStep) {
    Phone phone;
    const std::string large = kJpeg + std::string(3'000'000, 'x');
    EXPECT_EQ(phone.Send(phone.path + "files?step=s1", large), 200);
    EXPECT_EQ(phone.Send(phone.path + "files?step=s2", kMov), 200);
    phone.inbox.Stop();
    ASSERT_EQ(phone.files.size(), 2U);
    EXPECT_EQ(phone.files[0].step, "s1");
    EXPECT_EQ(phone.files[0].path.filename(), "photo-1.jpg");
    EXPECT_EQ(Read(phone.files[0].path), large);
    EXPECT_EQ(phone.files[1].step, "s2");
    EXPECT_EQ(phone.files[1].path.filename(), "video-2.mov");
}

TEST(PhoneInbox, RefusesEverythingElse) {
    Phone phone;
    EXPECT_EQ(phone.Send("/files?step=s1", kJpeg), 404) << "No access code";
    EXPECT_EQ(phone.Send("/wrongcode123/files?step=s1", kJpeg), 404);
    EXPECT_EQ(phone.Send(phone.path + "files?step=other", kJpeg), 400);
    EXPECT_EQ(phone.Send(phone.path + "files", kJpeg), 400);
    EXPECT_EQ(phone.Send(phone.path + "files?step=s1", ""), 400);
    EXPECT_EQ(phone.Send(phone.path + "files?step=s1", "MZ a program"), 415);
    EXPECT_EQ(phone.Send(phone.path + "files?step=s1", "%PDF-1.7"), 415) << "Drawings are added in Author";
    EXPECT_EQ(phone.Send(phone.path + "files?step=s1", "\0\0\0\x18"s + "ftypheic...."), 415);
    httplib::Client client(phone.host);
    const auto put = client.Put(phone.path, "changed", "text/html");
    EXPECT_TRUE(!put || put->status == 405);
    EXPECT_EQ(client.Get(phone.path)->body, "<p>Page</p>");
    phone.inbox.Stop();
    EXPECT_TRUE(phone.files.empty());
    EXPECT_TRUE(fs::is_empty(phone.folder / "")) << "Nothing is left over";
    EXPECT_FALSE(httplib::Client(phone.host).Get(phone.path)) << "It has stopped";
}

TEST(PhoneInbox, RefusesFilesThatAreTooLarge) {
    Phone phone;
    httplib::Client client(phone.host);
    // It only says how large it is, because the answer has to come before all of it is sent.
    const auto answer = client.Post(phone.path + "files?step=s1", static_cast<std::size_t>(PhoneInbox::kLargestFile) + 1,
                                    [](std::size_t, std::size_t, httplib::DataSink&) { return false; }, kAnyBytes);
    EXPECT_TRUE(!answer || answer->status == 413);
    phone.inbox.Stop();
    EXPECT_TRUE(phone.files.empty());
}

TEST(PhoneInbox, StaysOffTheInternet) {
    PhoneInbox inbox;
    const auto ignore = [](const PhoneFile&) {};
    EXPECT_FALSE(inbox.Start("0.0.0.0", PhonePage{}, {}, ignore));
    EXPECT_FALSE(inbox.Start("8.8.8.8", PhonePage{}, {}, ignore));
    EXPECT_FALSE(inbox.IsRunning());
}

} // namespace
