#pragma once

#include "instructor/flexible/line.hpp"
#include "instructor/flexible/mesh.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace instructor::flexible {

/// Splits triangles until no edge is longer than `longest`, because a flat triangle cannot bend. For a sheet, only the
/// length at right angles to `across` counts.
[[nodiscard]] Mesh Refined(Mesh mesh, double longest, const std::optional<core::Vec3>& across = std::nullopt);

/// A part that can bend: the line through it in the shape that the model has, and for a sheet the direction that stays
/// straight.
struct Bendable {
    Line line;
    std::optional<core::Vec3> across{};
};

/// A shape of such a part. Its line has as many points as the one in Bendable.
struct BentShape {
    Line line;
    /// The height compared with the model, along the z of the frames. The lowest side of the part stays in its place,
    /// because it lies on something. The part gets wider as it gets lower, because rubber keeps its volume.
    double squeeze = 1.0;
};

/// A mesh that follows a line.
class BendingMesh {
public:
    /// The line of `rest` is for the shape that the mesh has now. It needs at least two points.
    BendingMesh(Mesh mesh, Bendable rest);

    /// The points and normals in another shape. The triangles stay the same.
    [[nodiscard]] Mesh In(const BentShape& shape) const;

    [[nodiscard]] const Line& AtRest() const { return rest_; }

private:
    /// Ties a point of the mesh to a piece of the line. It is known from both ends of the piece, and mixed.
    struct Tie {
        std::size_t piece = 0;
        double share = 0.0; // How far along the piece, from 0 to 1
        core::Vec3 fromStart;
        core::Vec3 fromEnd;
        core::Vec3 normalAtStart;
        core::Vec3 normalAtEnd;
    };

    Mesh mesh_;
    Line rest_;
    std::vector<Tie> ties_;
    double floor_ = 0.0; // The height of the lowest side above the line
};

} // namespace instructor::flexible
