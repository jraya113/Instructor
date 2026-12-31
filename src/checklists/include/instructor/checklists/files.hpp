#pragma once

#include "instructor/checklists/calendar.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// What all files in the shop folder have in common
namespace instructor::checklists {

/// Nothing when the file is not there or cannot be read.
[[nodiscard]] std::optional<std::string> ReadFile(const std::filesystem::path& path);

/// The name without the folder, in UTF-8
[[nodiscard]] std::string NameOf(const std::filesystem::path& path);

/// The name of a new file, without its ending: the time, the source, such as the ID of a station, and a random number,
/// so that two devices never choose the same.
[[nodiscard]] std::string NewFileId(const Moment& now, std::string_view source);

/// Only names as NewFileId makes them. A file from elsewhere could otherwise lead out of the folder.
[[nodiscard]] bool IsSafeId(std::string_view id);

} // namespace instructor::checklists
