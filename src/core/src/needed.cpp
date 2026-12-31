#include "instructor/core/needed.hpp"

#include <algorithm>

namespace instructor::core {

Needed NeededFor(const std::vector<Step>& steps) {
    Needed all;
    for (const auto& step : steps) {
        for (const auto& tool : step.tools) {
            const auto known = std::ranges::find_if(all.tools, [&](const auto& other) { return other.name == tool.name && other.setting == tool.setting; });
            if (known == all.tools.end()) {
                all.tools.push_back(tool);
            } else {
                known->count = std::max(known->count, tool.count);
            }
        }
        for (const auto& each : step.fasteners) {
            const auto known = std::ranges::find_if(
                all.fasteners, [&](const auto& other) { return other.name == each.name && other.size == each.size && other.torque == each.torque; });
            if (known == all.fasteners.end()) {
                all.fasteners.push_back(each);
            } else {
                known->count += each.count;
            }
        }
    }
    return all;
}

} // namespace instructor::core
