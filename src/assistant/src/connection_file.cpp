#include "instructor/assistant/connection_file.hpp"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>

namespace instructor::assistant {

namespace {

using nlohmann::json;

std::optional<std::filesystem::path> PathIn(const char* variable) {
#ifdef _WIN32
    wchar_t* value = nullptr;
    std::size_t size = 0;
    const std::wstring name(variable, variable + std::char_traits<char>::length(variable));
    if (_wdupenv_s(&value, &size, name.c_str()) != 0 || !value) {
        return std::nullopt;
    }
    std::filesystem::path path(value);
    std::free(value);
#else
    const char* value = std::getenv(variable);
    if (!value) {
        return std::nullopt;
    }
    std::filesystem::path path(value);
#endif
    return path.empty() ? std::nullopt : std::optional(std::move(path));
}

} // namespace

std::filesystem::path UserDataFolder() {
#ifdef _WIN32
    const auto folder = PathIn("LOCALAPPDATA");
#else
    auto folder = PathIn("XDG_DATA_HOME");
    if (!folder) {
        if (const auto home = PathIn("HOME")) {
            folder = *home / ".local" / "share";
        }
    }
#endif
    return folder.value_or(std::filesystem::path());
}

std::filesystem::path ConnectionFile() {
    const auto file = PathIn("INSTRUCTOR_CONNECTION_FILE");
    // The folder keeps its old name, because an instructor-connect that Claude copied earlier looks there.
    return file ? *file : UserDataFolder() / "Instructor" / "assistant.json";
}

bool WriteConnection(const std::filesystem::path& file, const Connection& connection) {
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    const auto fresh = std::filesystem::path(file).concat(".new");
    std::filesystem::remove(fresh, ec);
    {
        std::ofstream out(fresh, std::ios::binary);
        using std::filesystem::perms;
        // Before the code is in it. On Windows, the folder already belongs to the user alone.
        std::filesystem::permissions(fresh, perms::owner_read | perms::owner_write, ec);
        out << json{{"port", connection.port}, {"code", connection.code}, {"replies", connection.replies}}.dump(-1, ' ', false, json::error_handler_t::replace);
        out.close();
        if (!out) {
            return false;
        }
    }
    std::filesystem::rename(fresh, file, ec);
    return !ec;
}

Connection ReadConnection(const std::filesystem::path& file) {
    Connection connection;
    std::ifstream in(file, std::ios::binary);
    const auto content = json::parse(std::string(std::istreambuf_iterator<char>(in), {}), nullptr, false);
    if (!content.is_object()) {
        return connection;
    }
    constexpr int kLastPort = 65535;
    if (const auto port = content.find("port"); port != content.end() && port->is_number_integer() && *port > 0 && *port <= kLastPort) {
        connection.port = port->get<int>();
    }
    if (const auto code = content.find("code"); code != content.end() && code->is_string()) {
        connection.code = code->get<std::string>();
    }
    if (const auto replies = content.find("replies"); replies != content.end() && replies->is_object()) {
        connection.replies = *replies;
    }
    return connection;
}

} // namespace instructor::assistant
