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

/// How much a part is pressed together. It gets wider by as much, because rubber keeps its volume.
struct Squeeze {
    double height = 1.0; // Compared with the model, along the z of the frames
    double floor = 0.0;  // This height above the line stays: where the part lies on something
};

/// A mesh that follows a line.
class BendingMesh {
public:
    /// `rest` is the line in the shape that the mesh has now. It needs at least two points.
    BendingMesh(Mesh mesh, Line rest, const std::optional<core::Vec3>& across = std::nullopt);

    /// The points and normals in another shape. The triangles stay the same. `shape` has as many points as the line
    /// at rest.
    [[nodiscard]] Mesh In(const Line& shape, const Squeeze& squeeze = {}) const;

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
};

} // namespace instructor::flexible
