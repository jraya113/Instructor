#include "instructor/checklists/files.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <random>

namespace instructor::checklists {

std::optional<std::string> ReadFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    std::string bytes{std::istreambuf_iterator<char>(file), {}};
    return file.bad() ? std::nullopt : std::optional(std::move(bytes));
}

std::string NameOf(const std::filesystem::path& path) {
    const auto name = path.filename().u8string();
    return {name.begin(), name.end()};
}

std::string NewFileId(const Moment& now, std::string_view source) {
    std::string id = ToText(Moment{now.utc, {}}).substr(0, 19); // In UTC, so that the names are in order
    std::erase_if(id, [](char c) { return c == ':' || c == '-'; });
    id += "Z_";
    for (const char c : source.substr(0, 40)) {
        id += IsSafeId({&c, 1}) && c != '_' ? c : '-';
    }
    id += '_';
    std::random_device random;
    for (int i = 0; i < 8; ++i) {
        id += "0123456789abcdef"[random() & 0xfU];
    }
    return id;
}

bool IsSafeId(std::string_view id) {
    return !id.empty() && std::ranges::all_of(id, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

} // namespace instructor::checklists
