#include "instructor/flexible/suggestion.hpp"

#include "instructor/flexible/bending.hpp"
#include "instructor/flexible/middle_line.hpp"
#include "instructor/flexible/plug.hpp"
#include "vectors.hpp"

#include <array>
#include <numbers>
#include <utility>

namespace instructor::flexible {

namespace {

using core::FlexibleKind;
using core::FlexiblePart;
using Found = core::Result<FlexiblePart>;

struct Size {
    double area = 0.0;
    double volume = 0.0;
};

Vec3 TwiceAreaOf(const Mesh& mesh, const std::array<std::uint32_t, 3>& t) {
    return Cross(mesh.points[t[1]] - mesh.points[t[0]], mesh.points[t[2]] - mesh.points[t[0]]);
}

Size SizeOf(const Mesh& mesh) {
    Size size;
    if (mesh.points.empty()) {
        return size;
    }
    const Vec3 inside = mesh.points.front(); // Close to the part, so that the volumes do not get lost in rounding
    for (const auto& t : mesh.triangles) {
        const Vec3 twice = TwiceAreaOf(mesh, t);
        size.area += Length(twice) / 2.0;
        size.volume += Dot(mesh.points[t[0]] - inside, twice) / 6.0;
    }
    size.volume = std::abs(size.volume);
    return size;
}

double WidthAlong(const Mesh& mesh, const Vec3& direction) {
    double least = std::numeric_limits<double>::max();
    double most = std::numeric_limits<double>::lowest();
    for (const auto& point : mesh.points) {
        least = std::min(least, Dot(point, direction));
        most = std::max(most, Dot(point, direction));
    }
    return most - least;
}

/// The axis along which the sheet is straight: the least of its surface faces that way. A flat sheet has two of
/// them, and bends along its longer side.
Vec3 StraightAxisOf(const Mesh& mesh) {
    constexpr double kAlike = 0.1; // As a share of the surface
    const std::array<Vec3, 3> axes{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
    std::array<double, 3> facing{};
    double area = 0.0;
    for (const auto& t : mesh.triangles) {
        const Vec3 twice = TwiceAreaOf(mesh, t);
        area += Length(twice);
        for (std::size_t i = 0; i < axes.size(); ++i) {
            facing[i] += std::abs(Dot(twice, axes[i]));
        }
    }
    const double least = *std::ranges::min_element(facing);
    std::optional<std::size_t> best;
    for (std::size_t i = 0; i < axes.size(); ++i) {
        if (facing[i] <= least + kAlike * area && (!best || WidthAlong(mesh, axes[i]) < WidthAlong(mesh, axes[*best]))) {
            best = i;
        }
    }
    return axes[*best];
}

/// Across the ring, on the side of the axis that is closest. That side is pressed when the ring lies on the ground.
core::Point UpOf(const std::vector<Vec3>& ring) {
    Vec3 up;
    for (std::size_t i = 1; i < ring.size(); ++i) {
        up = up + Cross(ring[i - 1] - ring[0], ring[i] - ring[0]);
    }
    up = Unit(up);
    const double most = std::max({up.x, up.y, up.z});
    if (most < -std::min({up.x, up.y, up.z})) {
        up = up * -1.0;
    }
    return Length(up) > 0.0 ? core::Point{up.x, up.y, up.z} : core::Point{0, 0, 1};
}

double LengthOf(const FlexiblePart& part) {
    double length = 0.0;
    for (std::size_t i = 1; i < part.line.size(); ++i) {
        length += std::hypot(part.line[i][0] - part.line[i - 1][0], part.line[i][1] - part.line[i - 1][1], part.line[i][2] - part.line[i - 1][2]);
    }
    return length;
}

/// Insulation around a pipe is long too, and so a line goes along it. But it is thin for its width, and not as long as
/// a hose, which is thin as well.
bool IsLikeSheet(const Size& size, const FlexiblePart& cord) {
    constexpr double kThin = 12.0; // How many times wider than thick. A flat cable is less
    constexpr double kLong = 3.0;  // How many times longer than wide
    const double length = LengthOf(cord);
    const double width = size.area / 2.0 / length;
    const double thickness = 2.0 * size.volume / size.area;
    return width > kThin * thickness && length < kLong * width;
}

/// `thickness` is a first guess. It decides how fine the triangles and the line are.
core::Result<MiddleLine> LineThrough(const Mesh& mesh, double thickness, const std::optional<Vec3>& across) {
    constexpr int kFewest = 40;
    constexpr int kMost = 200;
    const auto size = SizeOf(mesh);
    // A cord with this thickness has about this length, and a sheet with this width too.
    const double length = across ? size.area / 2.0 / std::max(WidthAlong(mesh, Unit(*across)), thickness)
                                 : size.area / (std::numbers::pi * thickness);
    const int pieces = std::clamp(static_cast<int>(length / thickness), kFewest, kMost);
    const double longest = std::max(thickness, length / kMost);
    return FindMiddleLine(Refined(mesh, longest, across), pieces, across);
}

/// `isHollow` becomes true for a hose.
Found AsCord(const Mesh& mesh, FlexibleKind kind, bool* isHollow = nullptr) {
    const auto size = SizeOf(mesh);
    const auto line = LineThrough(mesh, 4.0 * size.volume / size.area, std::nullopt);
    if (!line) {
        return Found::Failure(line.error);
    }
    if (isHollow) {
        *isHollow = line.value.hollow;
    }
    FlexiblePart part{.kind = kind, .closed = line.value.closed};
    for (const auto& p : line.value.points) {
        part.line.push_back({p.x, p.y, p.z});
    }
    if (kind == FlexibleKind::Seal) {
        part.up = part.closed ? UpOf(line.value.points) : core::Point{0, 0, 1};
    }
    return Found::Success(std::move(part));
}

Found AsSheet(const Mesh& mesh, const std::optional<Vec3>& wanted) {
    const auto size = SizeOf(mesh);
    const Vec3 across = wanted ? Unit(*wanted) : StraightAxisOf(mesh);
    const auto line = LineThrough(mesh, 2.0 * size.volume / size.area, across);
    if (!line) {
        return Found::Failure(line.error);
    }
    FlexiblePart part{.kind = FlexibleKind::Sheet, .across = core::Point{across.x, across.y, across.z}, .closed = line.value.closed};
    for (const auto& p : line.value.points) {
        part.line.push_back({p.x, p.y, p.z});
    }
    constexpr double kLeastSlender = 2.0;
    if (LengthOf(part) < kLeastSlender * ThicknessOf(mesh, part)) {
        return Found::Failure("The part is too thick to bend as a sheet.");
    }
    return Found::Success(std::move(part));
}

} // namespace

core::Result<FlexiblePart> SuggestFlexible(const Mesh& mesh, std::optional<FlexibleKind> kind, const std::optional<Vec3>& across) {
    const auto size = SizeOf(mesh);
    if (!(size.volume > 0.0)) {
        return Found::Failure("The part has no volume, so it cannot bend.");
    }
    if (kind == FlexibleKind::Plug) {
        return SuggestPlug(mesh, across);
    }
    if (kind) {
        return *kind == FlexibleKind::Sheet ? AsSheet(mesh, across) : AsCord(mesh, *kind);
    }
    bool isHollow = false; // The wall of a hose is as thin as a sheet.
    if (auto cord = AsCord(mesh, FlexibleKind::Cable, &isHollow); cord && (isHollow || !IsLikeSheet(size, cord.value))) {
        return cord.value.closed ? AsCord(mesh, FlexibleKind::Seal) : cord;
    }
    return AsSheet(mesh, across);
}

double ThicknessOf(const Mesh& mesh, const FlexiblePart& part) {
    const auto size = SizeOf(mesh);
    const double length = LengthOf(part);
    if (part.kind == FlexibleKind::Sheet) {
        const auto across = part.across.value_or(core::Point{0, 0, 1});
        const double width = WidthAlong(mesh, Unit({across[0], across[1], across[2]}));
        return length > 0.0 && width > 0.0 ? size.volume / length / width : 0.0;
    }
    // The outer diameter D of a hose with a hole of d: its girths add up to pi * (D + d), and 4 * volume / area is D - d.
    // For a round cable, both are its diameter.
    return length > 0.0 && size.area > 0.0 ? (size.area / (std::numbers::pi * length) + 4.0 * size.volume / size.area) / 2.0 : 0.0;
}

} // namespace instructor::flexible
