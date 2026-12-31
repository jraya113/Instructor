#pragma once

#include "instructor/core/project.hpp"

#include <nlohmann/json.hpp>

namespace instructor::assistant {

/// What is still missing in an instruction or cannot be right: parts that no step adds, parts that are added twice, steps
/// without a text, and fasteners without a torque. A list of sentences with the IDs that they are about
[[nodiscard]] nlohmann::json CheckInstruction(const core::Project& project);

} // namespace instructor::assistant
