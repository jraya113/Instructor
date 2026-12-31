#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace instructor::cad {

/// The endings of the files that OpenModel reads, in small letters and with the dot.
[[nodiscard]] std::vector<std::string> ModelEndings();

/// Opens a STEP, IGES, BREP or SPARK file, a mesh (STL, 3MF, OBJ, PLY, glTF or FBX), or a file of Alibre or Inventor. The file is only read. The error is a sentence for the user.
[[nodiscard]] core::Result<core::Model> OpenModel(const std::filesystem::path& path);

/// Opens a project, or starts a new one from a model file. Presentations of Spark3D bring their steps.
/// A new project is linked to the file that its model is from.
[[nodiscard]] core::Result<core::Project> OpenProject(const std::filesystem::path& path);
/// True for the ending of Instructor's own projects.
[[nodiscard]] bool IsProjectFile(const std::filesystem::path& path);

} // namespace instructor::cad
