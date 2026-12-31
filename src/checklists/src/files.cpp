#include "files.hpp"

#include <fstream>
#include <iterator>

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

} // namespace instructor::checklists
