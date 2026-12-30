#pragma once

#include "instructor/core/project.hpp"

#include <string_view>
#include <vector>

namespace instructor::core {

/// True when the name of a part sounds like a screw, a nut, a washer or the like.
[[nodiscard]] bool IsFastenerName(std::string_view name);

/// The fasteners among the parts that a step adds, with the equal ones counted together. The names of the
/// parts are all that is known, so the user has to check the result. The torque stays empty.
[[nodiscard]] std::vector<Fastener> FastenersIn(const Model& model, const Step& step);

} // namespace instructor::core
