#pragma once

#include "documents.hpp"
#include "instructor/core/project.hpp"

namespace instructor::spark {

/// True when a view of the presentation has steps.
[[nodiscard]] bool HasSteps(const Document& presentation);

/// Adds the steps of a presentation of Spark3D with their instructions and media. The project needs its model already, for
/// steps without a title.
void AddSteps(const Document& presentation, core::Project& project);

} // namespace instructor::spark
