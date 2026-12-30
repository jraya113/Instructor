#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>

namespace instructor::spark {

/// True for the endings of Spark3D files, old ones included.
[[nodiscard]] bool IsSparkFile(const std::filesystem::path& path);

/// Opens a part, an assembly or a presentation of Spark3D. A presentation gives the model that it shows.
/// The file is only read.
///
/// Spark3D's features are not computed again. The shapes come from the finished bodies in the file, and
/// `Model::warnings` names what the file has no finished shape for.
[[nodiscard]] core::Result<core::Model> ReadSparkModel(const std::filesystem::path& path);

/// The same, with the steps of a presentation. They come from the view that it opens with, or from the first
/// one with steps. Other files have no steps.
[[nodiscard]] core::Result<core::Project> ReadSparkProject(const std::filesystem::path& path);

} // namespace instructor::spark
