#pragma once

#include "instructor/core/model.hpp"

#include <filesystem>
#include <optional>
#include <string>

// How a project file names the file that its model came from. See docs/model_link.md.
namespace instructor::core {

/// The home folder of the user. Its name often says who that is.
[[nodiscard]] std::filesystem::path HomeFolder();

/// The path that the project file `project` has for its model file, seen from its own folder. Nothing when there is none,
/// as between two drives, or when it would give away the name of the home folder.
[[nodiscard]] std::optional<std::string> PathToModel(const std::filesystem::path& model, const std::filesystem::path& project,
                                                     const std::filesystem::path& home = HomeFolder());

/// The file that such a path means. Nothing for a path that no project file may have, such as one to another computer.
[[nodiscard]] std::optional<std::filesystem::path> ModelAt(const std::string& path, const std::filesystem::path& project);

/// The checksum of all bytes of a file, for ModelSource. Empty when it cannot be read.
[[nodiscard]] std::string Sha256Of(const std::filesystem::path& file);

/// What is in a project file. A vault may change the path to the model in it, which is no change of the instruction.
struct ProjectMark {
    std::string content; // Stands for everything but that path
    std::optional<ModelSource> source;
};
/// Quick, also with large videos. Nothing when the file cannot be read.
[[nodiscard]] std::optional<ProjectMark> MarkOf(const std::filesystem::path& project);

} // namespace instructor::core
