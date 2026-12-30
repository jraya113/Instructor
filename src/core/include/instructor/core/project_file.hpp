#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <string_view>

// Project files are described in docs/project_file.md.
namespace instructor::core {

inline constexpr std::string_view kProjectEnding = ".winst";
inline constexpr int kProjectVersion = 1;

/// Writes the whole project with its model. A failure leaves the file as it was.
[[nodiscard]] Result<bool> SaveProject(const Project& project, const std::filesystem::path& path);

/// The error is a sentence for the user.
[[nodiscard]] Result<Project> LoadProject(const std::filesystem::path& path);

} // namespace instructor::core
