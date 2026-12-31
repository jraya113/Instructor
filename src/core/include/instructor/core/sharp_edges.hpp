#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace instructor::core {

/// Gives the triangles on both sides of a sharp edge points of their own there, each with the normal of its side.
///
/// The triangles of a mesh file share their points, and each point has only one normal. Without this, the light would run
/// smoothly around sharp edges, and flat faces would look round. Where the surface turns only a little from one triangle
/// to the next, as on a round part, the triangles still share their points. Each point needs a normal.
void SplitAtSharpEdges(std::vector<std::array<float, 3>>& points, std::vector<std::array<float, 3>>& normals,
                       std::vector<std::array<std::uint32_t, 3>>& triangles);

} // namespace instructor::core
