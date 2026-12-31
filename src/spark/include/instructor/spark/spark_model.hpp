#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace instructor::spark {

/// True for the endings of Spark3D files, old ones included.
[[nodiscard]] bool IsSparkFile(const std::filesystem::path& path);

/// The models of a file that the user can choose from: the main one, and the assemblies that no other model of the file
/// places. The one that is most likely wanted comes first, which is the assembly with the most parts. Empty for a
/// presentation, and for a file that cannot be read.
[[nodiscard]] std::vector<core::ModelInFile> ModelsIn(const std::filesystem::path& path);

/// Opens a part, an assembly or a presentation of Spark3D. A presentation gives the model that it shows.
/// `document` names one as ModelsIn does. The file is only read.
///
/// Spark3D's features are not computed again. The shapes come from the finished bodies in the file, and
/// `Model::warnings` names what the file has no finished shape for.
[[nodiscard]] core::Result<core::Model> ReadSparkModel(const std::filesystem::path& path, const std::string& document = {});

/// The same, with the steps of a presentation. They come from the view that it opens with, or from the first
/// one with steps. A part or an assembly brings the steps of the first presentation of it that lies in the same file.
[[nodiscard]] core::Result<core::Project> ReadSparkProject(const std::filesystem::path& path, const std::string& document = {});

} // namespace instructor::spark
