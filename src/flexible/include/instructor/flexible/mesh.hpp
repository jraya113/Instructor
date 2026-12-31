#pragma once

#include "instructor/core/model.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace instructor::flexible {

/// The surface of a part. Each point has a normal. Where faces meet at an edge, there are two points at the same
/// place, with a normal for each face.
struct Mesh {
    std::vector<core::Vec3> points;
    std::vector<core::Vec3> normals;
    std::vector<std::array<std::uint32_t, 3>> triangles;
};

} // namespace instructor::flexible
