#pragma once

#include "instructor/assistant/connection_file.hpp"

#include <filesystem>
#include <string>
#include <utility>

namespace instructor::assistant {

/// Carries messages between an AI program that starts its tools itself and talks to them by standard input and output,
/// such as the Claude desktop app, and the open Author.
class Bridge {
public:
    explicit Bridge(std::filesystem::path file) : file_(std::move(file)) {}

    /// The answer to one JSON-RPC message in one line, or an empty text when it needs none.
    [[nodiscard]] std::string Answer(const std::string& message) const;

private:
    std::filesystem::path file_;
};

} // namespace instructor::assistant
