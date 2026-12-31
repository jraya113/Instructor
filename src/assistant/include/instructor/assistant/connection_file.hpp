#pragma once

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>

namespace instructor::assistant {

/// What Author tells the program that an AI program starts: where it listens, and its answers to the questions that come
/// when the AI program starts, so that these can be answered while Author is closed.
struct Connection {
    int port = 0;     // 0 while the connection is off
    std::string code; // Goes with every message, so that only programs of this user can connect
    nlohmann::json replies = nlohmann::json::object(); // A result for "initialize", "tools/list" and "prompts/list"
};

/// Where programs of this user keep their data. Empty when the system does not say
[[nodiscard]] std::filesystem::path UserDataFolder();

/// The file that holds it, in the user's own folder for the data of programs. The environment variable
/// INSTRUCTOR_CONNECTION_FILE names another one.
[[nodiscard]] std::filesystem::path ConnectionFile();
/// False when the file cannot be written. Other users cannot read it.
bool WriteConnection(const std::filesystem::path& file, const Connection& connection);
/// Port 0 when there is no such file.
[[nodiscard]] Connection ReadConnection(const std::filesystem::path& file);

} // namespace instructor::assistant
