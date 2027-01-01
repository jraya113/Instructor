#include "instructor/assistant/bridge.hpp"

#include <httplib.h>

#include <algorithm>
#include <optional>

namespace instructor::assistant {

namespace {

using nlohmann::json;

constexpr auto kNotOpen = "Spark Assembler does not answer. Ask the person to open Spark Assembler Author and to turn the connection on: "
                          "menu AI, Connect an AI program, Turn on. Then try again.";
constexpr time_t kConnectSeconds = 3;
constexpr time_t kLongestAnswer = 600; // In seconds. Large models take a while.

/// Sends a message to Author. Nothing when it is not there
std::optional<std::string> Ask(const Connection& connection, const std::string& message) {
    if (connection.port == 0) {
        return std::nullopt;
    }
    httplib::Client author("127.0.0.1", connection.port); // Not "localhost", which can also mean an address that Author does not use
    author.set_connection_timeout(kConnectSeconds);
    author.set_read_timeout(kLongestAnswer);
    author.set_write_timeout(kLongestAnswer);
    const auto result = author.Post("/mcp", {{"Authorization", "Bearer " + connection.code}}, message, "application/json");
    if (!result || (result->status != httplib::StatusCode::OK_200 && result->status != httplib::StatusCode::Accepted_202)) {
        return std::nullopt;
    }
    return result->body;
}

std::string Result(const json& id, json result) {
    return json{{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}}.dump(-1, ' ', false, json::error_handler_t::replace);
}

/// What the AI program gets while Author is closed
std::string AnswerAlone(const json& request, const json& replies) {
    const bool wantsAnswer = request.is_object() && request.contains("id") && request.contains("method") && request["method"].is_string();
    if (!wantsAnswer) {
        return {};
    }
    const auto& id = request["id"];
    const auto method = request["method"].get<std::string>();
    if (method == "tools/call") {
        return Result(id, {{"content", json::array({{{"type", "text"}, {"text", kNotOpen}}})}, {"isError", true}});
    }
    if (method == "ping") {
        return Result(id, json::object());
    }
    const auto params = request.value("params", json());
    const auto version = params.is_object() ? params.value("protocolVersion", json("2025-06-18")) : json("2025-06-18");
    if (const auto known = replies.find(method); known != replies.end() && known->is_object()) {
        json result = *known;
        if (method == "initialize") {
            result["protocolVersion"] = version;
        }
        return Result(id, std::move(result));
    }
    if (method == "initialize") {
        return Result(id, {{"protocolVersion", version},
                           {"serverInfo", {{"name", "spark-assembler"}, {"title", "Spark Assembler"}, {"version", "0"}}},
                           {"capabilities", {{"tools", json::object()}}},
                           {"instructions", kNotOpen}});
    }
    if (method == "tools/list") {
        return Result(id, {{"tools", json::array()}});
    }
    return json{{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", -32000}, {"message", kNotOpen}}}}.dump();
}

} // namespace

std::string Bridge::Answer(const std::string& message) const {
    const auto connection = ReadConnection(file_); // Read again each time, because Author may have started meanwhile
    if (auto reply = Ask(connection, message)) {
        std::erase_if(*reply, [](char c) { return c == '\n' || c == '\r'; }); // A line stands for one message.
        return *reply;
    }
    return AnswerAlone(json::parse(message, nullptr, false), connection.replies);
}

} // namespace instructor::assistant
