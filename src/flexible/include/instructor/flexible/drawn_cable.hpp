#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"
#include "instructor/flexible/mesh.hpp"

#include <string>
#include <vector>

// Cables that the CAD model leaves out, and that the author draws. Each is an ordinary part at the top of the model, so
// every program shows it without knowing that it was drawn. docs/flexible_parts.md has more about them.
namespace instructor::flexible {

/// A round cable along this line, with flat ends. The points should be close together. Empty without two of them.
[[nodiscard]] Mesh TubeAlong(const std::vector<core::Vec3>& line, double diameter);

/// The smooth curve through the points of the route. It is the middle of the cable.
[[nodiscard]] std::vector<core::Vec3> WayOf(const core::DrawnCable& cable);

/// The IDs of the drawn cables, in the order of the tree
[[nodiscard]] std::vector<std::string> DrawnCablesIn(const core::Project& project);

/// Adds a cable to the model, and lets it bend. Gives its ID. The route needs two different points.
[[nodiscard]] core::Result<std::string> AddCable(core::Project& project, const std::string& name, const core::Color& color, const core::DrawnCable& cable);

/// Gives a drawn cable another route or thickness. Its ID, name, color, smallest radius and shapes in the steps stay.
/// Gives what went wrong, or nothing. The cable is as before then.
[[nodiscard]] std::string ChangeCable(core::Project& project, const std::string& id, const core::DrawnCable& cable);

/// Takes a drawn cable out of the model and out of all steps. Other parts stay.
void RemoveCable(core::Project& project, const std::string& id);

} // namespace instructor::flexible
