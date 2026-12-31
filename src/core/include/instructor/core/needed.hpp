#pragma once

#include "instructor/core/project.hpp"

#include <vector>

namespace instructor::core {

/// What has to be on the bench before the work begins
struct Needed {
    std::vector<Tool> tools;         // Each with the largest count that a step needs, because tools are used again
    std::vector<Fastener> fasteners; // Each with the sum of all steps
};

/// In the order in which the steps need it
[[nodiscard]] Needed NeededFor(const std::vector<Step>& steps);

} // namespace instructor::core
