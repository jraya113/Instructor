#include "instructor/share/server.hpp"

#include "test_files.hpp"

#include <httplib.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace {

using instructor::share::IsPrivateAddress;
using instructor::share::Server;
using instructor::test::TestFolder;
namespace fs = std::filesystem;

constexpr auto kThisComputer = "127.0.0.1";

/// "http://127.0.0.1:50123/code/" in its two parts
struct Address {
    std::string host;
    std::string path;

    explicit Address(const std::string& whole) {
        const auto slash = whole.find('/', std::string("http://").size());
        host = whole.substr(0, slash);
        path = whole.substr(slash);
    }
};

/// A published folder with a letter beside it that nobody may read
fs::path Published(const TestFolder& folder) {
    const fs::path out = (folder / "x").replace_filename(u8"Käfig");
    fs::create_directories(out / "media");
    std::ofstream(out / "index.html") << "<p>Pump</p>";
    std::ofstream(out / "viewer.js") << "start();";
    std::ofstream(out / "media" / "clip.mp4") << "0123456789";
    std::ofstream(folder / "letter.txt") << "secret";
    return out;
}

TEST(Server, GivesOutThePublishedFolder) {
    const TestFolder folder;
    Server server;
    const auto started = server.Start(kThisComputer, Published(folder));
    ASSERT_TRUE(started) << started.error;
    EXPECT_TRUE(server.IsRunning());
    const Address address(started.value);
    httplib::Client client(address.host);

    const auto page = client.Get(address.path);
    ASSERT_TRUE(page);
    EXPECT_EQ(page->status, 200);
    EXPECT_EQ(page->body, "<p>Pump</p>");
    EXPECT_NE(page->get_header_value("Content-Type").find("text/html"), std::string::npos);
    const auto script = client.Get(address.path + "viewer.js");
    ASSERT_TRUE(script);
    EXPECT_NE(script->get_header_value("Content-Type").find("javascript"), std::string::npos) << "Browsers refuse it otherwise";

    const auto part = client.Get(address.path + "media/clip.mp4", httplib::Headers{httplib::make_range_header({{2, 4}})});
    ASSERT_TRUE(part);
    EXPECT_EQ(part->status, 206) << "Browsers need this to jump in a video";
    EXPECT_EQ(part->body, "234");

    server.Stop();
    EXPECT_FALSE(server.IsRunning());
    EXPECT_FALSE(httplib::Client(address.host).Get(address.path));
}

TEST(Server, RefusesEverythingElse) {
    const TestFolder folder;
    Server server;
    const auto started = server.Start(kThisComputer, Published(folder));
    ASSERT_TRUE(started) << started.error;
    const Address address(started.value);
    httplib::Client client(address.host);
    client.set_path_encode(false); // The paths go out as they are here.
    for (const auto& path : {std::string("/"), std::string("/index.html"), std::string("/wrongcode123/"), address.path + "../letter.txt",
                             address.path + "%2e%2e/letter.txt", address.path + "..%5cletter.txt", address.path + "media/", address.path + "none.js"}) {
        const auto answer = client.Get(path);
        ASSERT_TRUE(answer) << path;
        EXPECT_EQ(answer->status / 100, 4) << path;
        EXPECT_EQ(answer->body.find("secret"), std::string::npos) << path;
    }
    const auto written = client.Put(address.path + "index.html", "changed", "text/html");
    EXPECT_TRUE(!written || written->status / 100 == 4);
    EXPECT_EQ(client.Get(address.path)->body, "<p>Pump</p>");
}

TEST(Server, MakesANewCodeEachTime) {
    const TestFolder folder;
    const auto published = Published(folder);
    Server server;
    const Address first(server.Start(kThisComputer, published).value);
    const Address second(server.Start(kThisComputer, published).value);
    EXPECT_NE(first.path, second.path);
    EXPECT_EQ(first.path.size(), 14U);
}

TEST(Server, StaysOffTheInternet) {
    for (const auto* address : {"10.0.0.1", "127.0.0.1", "172.16.0.1", "172.31.255.255", "192.168.1.20", "169.254.3.4"}) {
        EXPECT_TRUE(IsPrivateAddress(address)) << address;
    }
    for (const auto* address : {"8.8.8.8", "172.32.0.1", "192.169.0.1", "11.0.0.1", "0.0.0.0", "", "10.0.0", "10.0.0.1.5", "10.0.0.256", "10.0.0.1x", "::1"}) {
        EXPECT_FALSE(IsPrivateAddress(address)) << address;
    }
    const TestFolder folder;
    Server server;
    EXPECT_FALSE(server.Start("0.0.0.0", Published(folder))) << "This would be all networks at once";
    EXPECT_FALSE(server.Start(kThisComputer, folder / "none"));
    EXPECT_FALSE(server.IsRunning());
}

} // namespace
