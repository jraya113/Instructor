#pragma once

#include <nlohmann/json.hpp>

#include <functional>
#include <string>
#include <vector>

namespace instructor::assistant {

/// What a tool gives back to the AI program.
struct ToolAnswer {
    bool ok = true;
    std::string text{};    // JSON or plain words. When it failed, why, and what to do about it
    std::string picture{}; // The bytes of a JPEG file, if there is a picture
};

struct Tool {
    std::string name;
    std::string description; // For the AI program
    nlohmann::json schema;   // Of the arguments
    bool changes = false;    // Whether it changes the instruction or writes a file
    /// Gets arguments that fit the schema.
    std::function<ToolAnswer(const nlohmann::json& arguments)> run;
};

/// Answers the messages of the Model Context Protocol, which are JSON-RPC 2.0. It knows no network and no window.
/// Not made for several threads at once.
class McpServer {
public:
    void AddTool(Tool tool) { tools_.push_back(std::move(tool)); }
    /// Asked before each tool. A text in the answer refuses the call and says why.
    void SetGate(std::function<std::string(const Tool& tool)> gate) { gate_ = std::move(gate); }
    /// Told about each call that was carried out or refused. `problem` is empty when it worked.
    void SetLog(std::function<void(const std::string& tool, const std::string& problem)> log) { log_ = std::move(log); }

    /// The answer to one message. Empty for a message that needs none.
    [[nodiscard]] std::string Answer(const std::string& message) const;
    /// The results that a program gets when it connects, by the name of the method. They do not change.
    [[nodiscard]] nlohmann::json FirstReplies() const;

private:
    [[nodiscard]] nlohmann::json Initialize(const nlohmann::json& params) const;
    [[nodiscard]] nlohmann::json ToolList() const;
    [[nodiscard]] nlohmann::json Call(const Tool& tool, const nlohmann::json& arguments) const;

    std::vector<Tool> tools_;
    std::function<std::string(const Tool&)> gate_;
    std::function<void(const std::string&, const std::string&)> log_;
};

} // namespace instructor::assistant
