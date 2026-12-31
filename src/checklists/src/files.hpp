#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace instructor::checklists {

/// Nothing when the file is not there or cannot be read.
[[nodiscard]] std::optional<std::string> ReadFile(const std::filesystem::path& path);

/// The name without the folder, in UTF-8
[[nodiscard]] std::string NameOf(const std::filesystem::path& path);

} // namespace instructor::checklists
