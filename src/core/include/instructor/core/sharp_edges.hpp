#pragma once

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace instructor::core {

/// Gives the triangles on both sides of a sharp edge points of their own there, each with the normal of its side.
///
/// The triangles of a mesh file share their points, and each point has only one normal. Without this, the light would run
/// smoothly around sharp edges, and flat faces would look round. Where the surface turns only a little from one triangle
/// to the next, as on a round part, the triangles still share their points. Each point needs a normal.
void SplitAtSharpEdges(std::vector<std::array<float, 3>>& points, std::vector<std::array<float, 3>>& normals,
                       std::vector<std::array<std::uint32_t, 3>>& triangles);

struct SharpEdges {
    std::vector<std::pair<std::uint32_t, std::uint32_t>> lines; // Each as its two points
    bool isClosed = true; // The surface ends nowhere, unlike a thin sheet or a mesh with a gap.
};

/// The sides of triangles where the surface turns sharply or ends, each once. Points in the same place count as one,
/// because the faces of CAD models have points of their own. Where the normals on both sides are alike, the surface is
/// smooth, even if coarse triangles on a narrow fillet turn sharply. Without normals, only the triangles count.
[[nodiscard]] SharpEdges SharpEdgesOf(const std::vector<std::array<float, 3>>& points, const std::vector<std::array<float, 3>>& normals,
                                      const std::vector<std::array<std::uint32_t, 3>>& triangles);

} // namespace instructor::core
