#pragma once

#include "instructor/flexible/line.hpp"

#include <vector>

namespace instructor::flexible {

// Shapes that an author can choose from a list and then change. All begin where the line of the part begins, and run
// in the same direction there. They give points for Smooth, with few of them, so that the author can drag them. They
// are empty when the line has no two different points, or a size is not above 0.
//
// The smooth curve through a coil or a roll bends up to a third more tightly near its ends than the radius says. So
// take a radius that is half as large again as the smallest one that is allowed.

/// Pulled straight, or a sheet that lies flat
[[nodiscard]] std::vector<core::Vec3> Straight(const Line& line);

/// In place up to this share of the length, from 0 to 1, and straight on from there. Such as a cable with only its
/// first plug in
[[nodiscard]] std::vector<core::Vec3> InPlaceUpTo(const Line& line, double share);

/// A cable in rings of this radius, one on the other. `space` is from the middle of one ring to that of the next.
[[nodiscard]] std::vector<core::Vec3> Coiled(const Line& line, double radius, double space);

/// A sheet that is rolled up from its start, around a hole of this radius. `space` is from one layer to the next.
[[nodiscard]] std::vector<core::Vec3> Rolled(const Line& line, double radius, double space);

/// A ring that is this many times as large, around the same middle. `line` is closed.
[[nodiscard]] std::vector<core::Vec3> Widened(const Line& line, double by);

/// Makes a ring through these points this many times as large.
void ScaleAroundMiddle(std::vector<core::Vec3>& points, double by);

} // namespace instructor::flexible
