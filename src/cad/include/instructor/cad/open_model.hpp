#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace instructor::cad {

/// The endings of the files that OpenModel reads, in small letters and with the dot.
[[nodiscard]] std::vector<std::string> ModelEndings();

/// Opens a STEP, IGES, BREP or SPARK file, a mesh (STL, 3MF, OBJ, PLY, glTF or FBX), or a file of Alibre or Inventor. The file is only read. The error is a sentence for the user.
/// `document` names one of the models of a file with several, as ModelsIn does.
[[nodiscard]] core::Result<core::Model> OpenModel(const std::filesystem::path& path, const std::string& document = {});

/// The models that the user can choose from in this file, the one that is most likely wanted first. Only Spark3D's files
/// can hold several. Empty or one when there is nothing to choose.
[[nodiscard]] std::vector<core::ModelInFile> ModelsIn(const std::filesystem::path& path);

/// Opens a project, or starts a new one from a model file. Presentations of Spark3D bring their steps.
/// A new project is linked to the file that its model is from.
/// Without `document`, a file with several models gives the first one of ModelsIn, with a warning that names the others.
[[nodiscard]] core::Result<core::Project> OpenProject(const std::filesystem::path& path, const std::optional<std::string>& document = {});
/// True for the ending of Spark Assembler's own projects.
[[nodiscard]] bool IsProjectFile(const std::filesystem::path& path);

} // namespace instructor::cad
