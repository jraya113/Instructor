#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Project files are described in docs/project_file.md.
namespace instructor::core {

inline constexpr std::string_view kProjectEnding = ".winst";
/// The newest version that this program reads. It saves version 1 when the project uses nothing newer.
inline constexpr int kProjectVersion = 2;

/// True for a file that nobody may write to, such as one that is not checked out of a vault.
[[nodiscard]] bool IsReadOnly(const std::filesystem::path& file);

/// Tells whether someone else has changed a file since it was looked at.
struct FileState {
    std::filesystem::file_time_type changed;
    std::uintmax_t size = 0;

    friend bool operator==(const FileState&, const FileState&) = default;
};
/// Nothing when there is no such file.
[[nodiscard]] std::optional<FileState> StateOf(const std::filesystem::path& file);

/// Writes the whole project with its model. A failure leaves the file as it was. Never replaces a read-only file.
[[nodiscard]] Result<bool> SaveProject(const Project& project, const std::filesystem::path& path);

/// The steps as in a project file, as a JSON list.
[[nodiscard]] std::string StepsToJson(const std::vector<Step>& steps);

/// The error is a sentence for the user.
[[nodiscard]] Result<Project> LoadProject(const std::filesystem::path& path);

} // namespace instructor::core
