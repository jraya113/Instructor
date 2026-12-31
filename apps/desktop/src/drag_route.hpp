#pragma once

#include "instructor/core/flexible.hpp"
#include "instructor/core/model.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

// What the pages for flexible parts and for cables do with the points that the author drags
namespace instructor::desktop {

[[nodiscard]] inline core::Point PointOf(const core::Vec3& v) {
    return {v.x, v.y, v.z};
}

[[nodiscard]] inline core::Vec3 Vec3Of(const core::Point& p) {
    return {p[0], p[1], p[2]};
}

/// Moves a point to this place. `all` moves the others along.
inline void MovePointTo(std::vector<core::Point>& points, std::size_t point, const core::Vec3& to, bool all) {
    const core::Point from = points.at(point);
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (all || i == point) {
            points[i] = {points[i][0] + to.x - from[0], points[i][1] + to.y - from[1], points[i][2] + to.z - from[2]};
        }
    }
}

/// Adds a point halfway from the chosen one to the next, or before the last one when none is chosen. Gives its number.
/// There must be two points.
inline std::size_t AddPointBetween(std::vector<core::Point>& points, std::optional<std::size_t> chosen) {
    // Behind the last one there is no other to be halfway to.
    const std::size_t before = std::min(chosen.value_or(points.size() - 2), points.size() - 2);
    const auto& a = points[before];
    const auto& b = points[before + 1];
    const core::Point middle{(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2};
    points.insert(points.begin() + static_cast<std::ptrdiff_t>(before) + 1, middle);
    return before + 1;
}

} // namespace instructor::desktop
