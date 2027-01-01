#include "instructor/assistant/bridge.hpp"
#include "instructor/assistant/cad_programs.hpp"
#include "instructor/assistant/connection_file.hpp"
#include "instructor/assistant/listener.hpp"
#include "instructor/assistant/mcp_server.hpp"
#include "instructor/assistant/schema.hpp"
#include "test_files.hpp"

#include <httplib.h>

#include <stdexcept>

namespace {

using instructor::assistant::Bridge;
using instructor::assistant::Listener;
using instructor::assistant::McpServer;
using instructor::assistant::ObjectWith;
using instructor::assistant::Property;
using instructor::assistant::ShownInSpark3D;
using instructor::assistant::ToolAnswer;
using instructor::test::TestFolder;
using nlohmann::json;

std::string Request(const std::string& method, const json& params = json::object()) {
    return json{{"jsonrpc", "2.0"}, {"id", 7}, {"method", method}, {"params", params}}.dump();
}

json CallTool(const McpServer& server, const std::string& name, const json& arguments) {
    return json::parse(server.Answer(Request("tools/call", {{"name", name}, {"arguments", arguments}})));
}

McpServer WithTools() {
    McpServer server;
    server.AddTool({"greet", "Says hello", ObjectWith({{"name", Property("string", "Whom")}}, {"name"}), false,
                    [](const json& arguments) { return ToolAnswer{true, "Hello " + arguments["name"].get<std::string>(), "abc"}; }});
    server.AddTool({"fail", "Does not work", ObjectWith(json::object()), true, [](const json&) -> ToolAnswer { throw std::runtime_error("no disk"); }});
    return server;
}

// The Claude desktop app has a copy of instructor-connect from an earlier version, which looks there.
TEST(Assistant, KeepsTheFolderWithTheOldNameOfTheProgram) {
    EXPECT_EQ(instructor::assistant::ConnectionFile(), instructor::assistant::UserDataFolder() / "Instructor" / "assistant.json");
}

TEST(McpServer, TellsWhatItCanDo) {
    const auto server = WithTools();
    const auto hello = json::parse(server.Answer(Request("initialize", {{"protocolVersion", "2025-03-26"}})));
    EXPECT_EQ(hello["id"], 7);
    EXPECT_EQ(hello["result"]["protocolVersion"], "2025-03-26");
    EXPECT_EQ(json::parse(server.Answer(Request("initialize", {{"protocolVersion", "1999-01-01"}})))["result"]["protocolVersion"], "2025-11-25");
    const auto tools = json::parse(server.Answer(Request("tools/list")))["result"]["tools"];
    ASSERT_EQ(tools.size(), 2U);
    EXPECT_EQ(tools[0]["name"], "greet");
    EXPECT_EQ(tools[0]["annotations"]["readOnlyHint"], true);
    EXPECT_EQ(tools[1]["annotations"]["readOnlyHint"], false);
    const auto prompt = json::parse(server.Answer(Request("prompts/get", {{"name", "start_instruction"}})));
    EXPECT_EQ(prompt["result"]["messages"][0]["role"], "user");
    EXPECT_EQ(server.Answer(R"({"jsonrpc":"2.0","method":"notifications/initialized"})"), "");
}

TEST(McpServer, RunsToolsAndTellsWhatWentWrong) {
    auto server = WithTools();
    std::string log;
    server.SetLog([&log](const std::string& tool, const std::string& problem) { log += tool + ":" + problem + ";"; });
    const auto good = CallTool(server, "greet", {{"name", "Ann"}})["result"];
    EXPECT_EQ(good["isError"], false);
    EXPECT_EQ(good["content"][0]["data"], "YWJj");
    EXPECT_EQ(good["content"][1]["text"], "Hello Ann");
    EXPECT_EQ(CallTool(server, "fail", json::object())["result"]["isError"], true);
    EXPECT_EQ(log, "greet:;fail:This did not work: no disk;");
    server.SetGate([](const auto& tool) { return tool.changes ? std::string("Only look") : std::string(); });
    EXPECT_EQ(CallTool(server, "fail", json::object())["result"]["content"][0]["text"], "Only look");
    EXPECT_EQ(CallTool(server, "greet", {{"name", "Ann"}})["result"]["isError"], false);
}

TEST(McpServer, RefusesWrongMessages) {
    const auto server = WithTools();
    const auto code = [&server](const std::string& message) { return json::parse(server.Answer(message))["error"]["code"].get<int>(); };
    EXPECT_EQ(code("{"), -32700);
    EXPECT_EQ(code(std::string(100000, '[')), -32700);
    EXPECT_EQ(code("[]"), -32600);
    EXPECT_EQ(code(Request("nothing")), -32601);
    EXPECT_EQ(CallTool(server, "nobody", json::object())["error"]["code"], -32602);
    EXPECT_EQ(CallTool(server, "greet", json::object())["error"]["message"], "arguments.name is missing.");
    EXPECT_EQ(CallTool(server, "greet", {{"name", 3}})["error"]["code"], -32602);
    EXPECT_EQ(CallTool(server, "greet", {{"name", "Ann"}, {"nam", "Bob"}})["error"]["code"], -32602);
    EXPECT_EQ(CallTool(server, "greet", json::array())["error"]["code"], -32602);
}

TEST(Listener, AnswersOnlyThoseWithTheCode) {
    Listener listener;
    const int port = listener.Start("secret", [](const std::string& message) { return message == "quiet" ? std::string() : "<" + message + ">"; });
    ASSERT_GT(port, 0);
    httplib::Client client("127.0.0.1", port);
    const auto status = [&client](const httplib::Headers& headers) { return client.Post("/mcp", headers, "hello", "application/json")->status; };
    EXPECT_EQ(client.Post("/mcp", {{"Authorization", "Bearer secret"}}, "hello", "application/json")->body, "<hello>");
    EXPECT_EQ(client.Post("/mcp", {{"Authorization", "Bearer secret"}}, "quiet", "application/json")->status, 202);
    EXPECT_EQ(status({}), 403);
    EXPECT_EQ(status({{"Authorization", "Bearer wrong"}}), 403);
    EXPECT_EQ(status({{"Authorization", "Bearer secret"}, {"Origin", "http://example.com"}}), 403); // A web page
    EXPECT_EQ(status({{"Authorization", "Bearer secret"}, {"Host", "example.com:" + std::to_string(port)}}), 403);
    listener.Stop();
    EXPECT_FALSE(listener.IsRunning());
    EXPECT_FALSE(client.Post("/mcp", {{"Authorization", "Bearer secret"}}, "hello", "application/json"));
}

TEST(Bridge, PassesMessagesOnAndAnswersAloneWhileAuthorIsClosed) {
    const TestFolder folder;
    const auto file = folder / "data" / "assistant.json";
    const Bridge bridge(file);
    const auto call = Request("tools/call", {{"name", "greet"}, {"arguments", {{"name", "Ann"}}}});
    // Before Author has ever run
    EXPECT_EQ(json::parse(bridge.Answer(Request("initialize", {{"protocolVersion", "2025-06-18"}})))["result"]["protocolVersion"], "2025-06-18");
    EXPECT_EQ(json::parse(bridge.Answer(Request("tools/list")))["result"]["tools"].size(), 0U);
    EXPECT_EQ(json::parse(bridge.Answer(call))["result"]["isError"], true);
    EXPECT_EQ(bridge.Answer(R"({"jsonrpc":"2.0","method":"notifications/initialized"})"), "");
    EXPECT_EQ(bridge.Answer("nonsense"), "");

    const auto server = WithTools();
    Listener listener;
    const int port = listener.Start("secret", [&server](const std::string& message) { return server.Answer(message); });
    ASSERT_TRUE(instructor::assistant::WriteConnection(file, {port, "secret", server.FirstReplies()}));
#ifndef _WIN32
    EXPECT_EQ(std::filesystem::status(file).permissions(), std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
#endif
    EXPECT_EQ(json::parse(bridge.Answer(call))["result"]["content"][1]["text"], "Hello Ann");

    listener.Stop();
    ASSERT_TRUE(instructor::assistant::WriteConnection(file, {0, "", server.FirstReplies()}));
    EXPECT_EQ(json::parse(bridge.Answer(call))["result"]["isError"], true);
    EXPECT_EQ(json::parse(bridge.Answer(Request("tools/list")))["result"]["tools"].size(), 2U);
}

TEST(CadPrograms, FindTheModelThatSpark3DShows) {
    const auto answer = [](const json& documents) { return ShownInSpark3D(json{{"documents", documents}}.dump()); };
    const json pump{{"name", "Pump"}, {"file", "C:/m/pump.sparkasm"}, {"kind", "assembly"}, {"unsaved_changes", false}, {"shown", true}};
    json other{{"name", "Lid"}, {"file", "C:/m/lid.spark"}, {"kind", "part"}, {"unsaved_changes", false}, {"shown", false}};
    const json drawing{{"name", "Sheet"}, {"file", "C:/m/a.sparkdrw"}, {"kind", "drawing"}, {"unsaved_changes", false}, {"shown", true}};
    const auto shown = answer({other, pump});
    ASSERT_TRUE(shown) << shown.error;
    EXPECT_EQ(shown.value.file, std::filesystem::path("C:/m/pump.sparkasm"));
    EXPECT_EQ(answer({drawing, other}).value.name, "Lid"); // The only model
    auto second = other;
    second["name"] = "Base";
    EXPECT_NE(answer({drawing, other, second}).error.find("Several"), std::string::npos);
    other["unsaved_changes"] = true;
    EXPECT_NE(answer(json::array({other})).error.find("not saved"), std::string::npos);
    other["file"] = "";
    EXPECT_NE(answer(json::array({other})).error.find("never been saved"), std::string::npos);
    EXPECT_FALSE(answer(json::array()));
    EXPECT_FALSE(ShownInSpark3D("nonsense"));
}

} // namespace
