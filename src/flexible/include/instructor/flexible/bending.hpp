#pragma once

#include "instructor/core/flexible.hpp"
#include "instructor/flexible/line.hpp"
#include "instructor/flexible/mesh.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace instructor::flexible {

/// Splits triangles until no edge is longer than `longest`, because a flat triangle cannot bend. For a sheet, only the
/// length at right angles to `across` counts.
[[nodiscard]] Mesh Refined(Mesh mesh, double longest, const std::optional<core::Vec3>& across = std::nullopt);

/// The longest edge that a triangle may have to follow the bends of this line. Shorter ones only cost time.
[[nodiscard]] double LongestEdgeFor(const Line& line);

/// A part that can bend: the line through it in the shape that the model has, and for a sheet the direction that stays
/// straight.
struct Bendable {
    Line line;
    std::optional<core::Vec3> across{};
    std::optional<core::Neck> neck{}; // Only for a plug
    std::map<std::string, double> carries{}; // The parts that move with a cable, as in core::FlexiblePart. No assemblies
};

/// A shape of such a part. Its line has as many points as the one in Bendable.
struct BentShape {
    Line line;
    /// The height compared with the model, along the z of the frames. The lowest side of the part stays in its place,
    /// because it lies on something. The part gets wider as it gets lower, because rubber keeps its volume.
    double squeeze = 1.0;
    /// How wide the part is around each point of the line, compared with the model. Empty when it is as wide everywhere.
    std::vector<double> widths{};
    /// How wide the part is everywhere, on top of that. A part that is stretched gets thinner, see WidthWhenStretched.
    double width = 1.0;
};

/// How wide a part is when it is this many times as long as in the model, because rubber keeps its volume
[[nodiscard]] double WidthWhenStretched(double stretch);

/// How a stiff part has moved: first turned about the origin, and then shifted
struct Placement {
    Rotation turn{};
    core::Vec3 shift{};
};

/// How a part moves with the cable that carries it at this place, from 0 at the start of the cable to 1 at its end.
/// `rest` is the line in the shape of the model, and `now` has as many points.
[[nodiscard]] Placement CarriedBy(const Line& rest, const Line& now, double place);

/// A mesh that follows a line.
class BendingMesh {
public:
    /// The line of `rest` is for the shape that the mesh has now. It needs at least two points.
    BendingMesh(Mesh mesh, Bendable rest);

    /// The points and normals in another shape. The triangles stay the same.
    [[nodiscard]] Mesh In(const BentShape& shape) const;

    [[nodiscard]] const Line& AtRest() const { return rest_; }

    // For programs that move the points themselves, such as the browser viewer
    /// For each point of the mesh, where it is along the line: 2.5 is halfway from the third point to the fourth.
    [[nodiscard]] std::vector<double> PlacesAlong() const;
    /// The height of the lowest side of the part above the line, or 0. This side stays when the part is squeezed.
    [[nodiscard]] double Floor() const { return floor_; }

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
