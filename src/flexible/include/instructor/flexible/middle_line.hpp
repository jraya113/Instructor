#pragma once

#include "instructor/core/result.hpp"
#include "instructor/flexible/mesh.hpp"

#include <optional>
#include <vector>

namespace instructor::flexible {

struct MiddleLine {
    std::vector<core::Vec3> points; // At equal distances
    bool closed = false;            // A ring. The last point is then at the same place as the first
    bool hollow = false;            // A hose or a tube. The line runs through its hole
};

/// Finds the line in the middle of a cable, hose, cord, ring or bent sheet from its triangles alone, with `pieces`
/// pieces. No triangle may be much longer than the part is thick, see Refined.
///
/// `across` is for a sheet: the direction in which it stays straight. Fails when the surface does not hang together,
/// or when no line fits, for example for a cube.
[[nodiscard]] core::Result<MiddleLine> FindMiddleLine(const Mesh& mesh, int pieces, const std::optional<core::Vec3>& across = std::nullopt);

} // namespace instructor::flexible
