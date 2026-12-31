#pragma once

#include "instructor/core/flexible.hpp"
#include "instructor/core/result.hpp"
#include "instructor/flexible/line.hpp"
#include "instructor/flexible/mesh.hpp"

#include <optional>
#include <vector>

// Plugs of rubber or silicone. They have a neck, which sits in the hole. While a plug moves along its axis, the part of
// it that is in the hole is as narrow as the neck. docs/flexible_parts.md has the design.
namespace instructor::flexible {

/// For each point of the line, how far the mesh reaches away from the line around it, up to the points beside it
[[nodiscard]] std::vector<double> RadiiAlong(const Mesh& mesh, const Line& line);

/// Finds the axis and the neck of a plug. The line runs from its narrower end, which goes through the hole first, to
/// its wider one. Without `axis`, that is the direction around which the part looks most alike. Fails without a neck.
[[nodiscard]] core::Result<core::FlexiblePart> SuggestPlug(const Mesh& mesh, const std::optional<core::Vec3>& axis = std::nullopt);

/// How wide a plug is on its way through its hole, for each point of its line: 1 is as in the model. `radii` are those
/// from RadiiAlong. `ahead` is how far the plug still has to go, in the direction of its line: above 0 it comes from the
/// side of its wider end. All are 1 when it has arrived.
[[nodiscard]] std::vector<double> WidthsOnTheWay(const Line& line, const core::Neck& neck, const std::vector<double>& radii, double ahead);

} // namespace instructor::flexible
