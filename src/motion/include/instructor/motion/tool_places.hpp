#pragma once

#include "instructor/core/project.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace instructor::motion {

/// A tool of the built-in library, where it works
struct ToolAtWork {
    core::Model model; // In the place where it holds the screw or the nut
    std::string part;  // The ID of that part
    core::Vec3 side{}; // From where the tool comes. The length is 1.
};

/// The tools of a step that fit a hexagon of a part that the step adds: keys, bits, wrenches and sockets. The
/// size of the tool has to be the size of the hexagon. Each tool is there once, at the first part that it fits.
[[nodiscard]] std::vector<ToolAtWork> ToolsAtWork(const core::Project& project, std::size_t step);

/// A hexagon that a tool can hold: the head of a screw, a nut, or the recess in a head
struct Hexagon {
    core::Vec3 start{}; // On the axis, at the end where the tool stops
    core::Vec3 out{};   // Along the axis to where the tool comes from. The length is 1.
    core::Vec3 corner{}; // From the axis to a corner. The length is 1.
    double flats = 0.0; // Across flats, in millimeters
    double height = 0.0;
    bool isRecess = false;
    bool isOpenOnBothSides = false; // A nut can also be turned from the other side.
};
[[nodiscard]] std::vector<Hexagon> HexagonsIn(const core::Shape& shape);

} // namespace instructor::motion
