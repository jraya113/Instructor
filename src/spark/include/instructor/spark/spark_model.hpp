#pragma once

#include "instructor/core/model.hpp"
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

} // namespace instructor::spark
