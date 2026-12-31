#pragma once

#include "instructor/core/project.hpp"

#include <nlohmann/json_fwd.hpp>

namespace instructor::spark {

/// Adds the steps of a presentation of Spark3D. The project needs its model already, for steps without a title.
void AddSteps(const nlohmann::json& presentation, core::Project& project);

} // namespace instructor::spark
