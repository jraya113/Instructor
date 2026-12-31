#pragma once

#include "instructor/core/project.hpp"
#include "instructor/tools/tool_library.hpp"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// What AI programs change in the steps. Each function does all of it or nothing. An error is a sentence for the AI
// program. Otherwise the result is the position of the first step that is new or different. Files that no step uses any more
// stay in the project, so that the change can be taken back. Drop them later with Project::RemoveUnusedMedia.
namespace instructor::assistant {

/// Gives the picture of a tool in the library, as the bytes of a JPEG file.
using ToolPictures = std::function<std::string(const tools::ToolChoice& tool)>;

/// The JSON schema of a step in AddSteps. The same fields are in ChangeStep.
[[nodiscard]] nlohmann::json StepSchema();

/// Adds steps behind the step with the ID `after`, at the beginning when that is "start", or at the end when it is empty.
[[nodiscard]] core::Result<std::size_t> AddSteps(core::Project& project, const nlohmann::json& steps, const std::string& after,
                                                 const ToolPictures& pictures);
/// Changes the fields of a step that `fields` has. The others stay.
[[nodiscard]] core::Result<std::size_t> ChangeStep(core::Project& project, const std::string& id, const nlohmann::json& fields,
                                                   const ToolPictures& pictures);
[[nodiscard]] core::Result<std::size_t> RemoveSteps(core::Project& project, const std::vector<std::string>& ids);
/// `after` is as for AddSteps.
[[nodiscard]] core::Result<std::size_t> MoveStep(core::Project& project, const std::string& id, const std::string& after);


/// The JSON schema of the phases in SetPhases
[[nodiscard]] nlohmann::json PhasesSchema();
/// Replaces all phases by these, each with a name and its first step. The steps stay in their order. A phase that keeps its
/// name keeps its ID.
[[nodiscard]] core::Result<std::size_t> SetPhases(core::Project& project, const nlohmann::json& phases);

} // namespace instructor::assistant
