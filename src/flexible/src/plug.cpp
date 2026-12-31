#include "instructor/flexible/plug.hpp"

#include "instructor/flexible/bending.hpp"
#include "vectors.hpp"

#include <array>
#include <cstddef>
#include <utility>

namespace instructor::flexible {

namespace {

using Found = core::Result<core::FlexiblePart>;
using Matrix = std::array<std::array<double, 3>, 3>;

constexpr int kPieces = 48;     // Of the line. Fine enough for the edges of a neck
constexpr double kWider = 1.05; // Beside a neck, on both sides, the plug is at least this many times as wide.

/// The axes along which the surface is spread, with how far, from the middle of the surface
struct Spread {
    Vec3 middle;
    std::array<Vec3, 3> axes;
    std::array<double, 3> sizes{};
};

/// Turns the axes until the matrix has only a diagonal. This is the method of Jacobi.
void Straighten(Matrix& m, Matrix& axes) {
    constexpr int kSweeps = 12; // Four or five are enough for three rows.
    for (int sweep = 0; sweep < kSweeps; ++sweep) {
        for (const auto& [p, q] : {std::pair<std::size_t, std::size_t>{0, 1}, {0, 2}, {1, 2}}) {
            if (std::abs(m[p][q]) < 1e-12 * (m[0][0] + m[1][1] + m[2][2])) {
                continue;
            }
            const double angle = 0.5 * std::atan2(2.0 * m[p][q], m[q][q] - m[p][p]);
            const double c = std::cos(angle);
            const double s = std::sin(angle);
            for (auto& row : m) {
                const double left = row[p];
                const double right = row[q];
                row[p] = c * left - s * right;
                row[q] = s * left + c * right;
            }
            const auto a = m[p];
            const auto b = m[q];
            const auto first = axes[p];
            const auto second = axes[q];
            for (std::size_t k = 0; k < 3; ++k) {
                m[p][k] = c * a[k] - s * b[k];
                m[q][k] = s * a[k] + c * b[k];
                axes[p][k] = c * first[k] - s * second[k];
                axes[q][k] = s * first[k] + c * second[k];
            }
        }
    }
}

Spread SpreadOf(const Mesh& mesh) {
    Spread out;
    std::vector<std::pair<Vec3, double>> pieces; // The middle of each triangle, and its area
    double area = 0.0;
    for (const auto& t : mesh.triangles) {
        const auto& a = mesh.points[t[0]];
        const auto& b = mesh.points[t[1]];
        const auto& c = mesh.points[t[2]];
        pieces.emplace_back((a + b + c) * (1.0 / 3.0), Length(Cross(b - a, c - a)) / 2.0);
        area += pieces.back().second;
        out.middle = out.middle + pieces.back().first * pieces.back().second;
    }
    out.middle = out.middle * (1.0 / std::max(area, 1e-12));
    Matrix m{};
    for (const auto& [place, weight] : pieces) {
        const Vec3 d = place - out.middle;
        const std::array<double, 3> v{d.x, d.y, d.z};
        for (std::size_t i = 0; i < 3; ++i) {
            for (std::size_t k = 0; k < 3; ++k) {
                m[i][k] += v[i] * v[k] * weight;
            }
        }
    }
    Matrix axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Straighten(m, axes);
    for (std::size_t i = 0; i < 3; ++i) {
        out.axes[i] = {axes[i][0], axes[i][1], axes[i][2]};
        out.sizes[i] = m[i][i];
    }
    return out;
}

/// The surface is spread alike in all directions across the axis of a round part.
Vec3 RoundAxisOf(const Spread& spread) {
    const auto differenceAcross = [&spread](std::size_t i) {
        const double a = spread.sizes[(i + 1) % 3];
        const double b = spread.sizes[(i + 2) % 3];
        return std::abs(a - b) / std::max(a + b, 1e-12);
    };
    std::size_t best = 0;
    for (const std::size_t i : {std::size_t{1}, std::size_t{2}}) {
        if (differenceAcross(i) < differenceAcross(best)) {
            best = i;
        }
    }
    return spread.axes[best];
}

/// Straight along the axis, from one end of the part to the other
std::vector<Vec3> LineAlong(const Mesh& mesh, const Vec3& middle, const Vec3& axis) {
    double least = std::numeric_limits<double>::max();
    double most = std::numeric_limits<double>::lowest();
    for (const auto& point : mesh.points) {
        least = std::min(least, Dot(point - middle, axis));
        most = std::max(most, Dot(point - middle, axis));
    }
    return Evenly({middle + axis * least, middle + axis * most}, kPieces, most - least);
}

/// The narrowest place that has wider ones on both sides, and how far it goes on. Nothing without one
std::optional<core::Neck> NeckIn(const std::vector<double>& radii) {
    const std::size_t count = radii.size();
    std::optional<std::size_t> best;
    for (std::size_t i = 1; i + 1 < count; ++i) {
        const auto here = radii.begin() + static_cast<std::ptrdiff_t>(i);
        const double before = *std::max_element(radii.begin(), here);
        const double after = *std::max_element(here + 1, radii.end());
        if (std::min(before, after) >= kWider * *here && (!best || *here < radii[*best])) {
            best = i;
        }
    }
    if (!best) {
        return std::nullopt;
    }
    constexpr double kSame = 1.02;
    std::size_t from = *best;
    std::size_t to = *best;
    while (from > 0 && radii[from - 1] <= kSame * radii[*best]) {
        --from;
    }
    while (to + 1 < count && radii[to + 1] <= kSame * radii[*best]) {
        ++to;
    }
    const double widest = *std::max_element(radii.begin() + static_cast<std::ptrdiff_t>(from), radii.begin() + static_cast<std::ptrdiff_t>(to) + 1);
    const auto shareOf = [count](std::size_t i) { return static_cast<double>(i) / static_cast<double>(count - 1); };
    return core::Neck{shareOf(from), shareOf(to), 2.0 * widest};
}

} // namespace

std::vector<double> RadiiAlong(const Mesh& mesh, const Line& line) {
    std::vector<double> radii(line.points.size(), 0.0);
    if (line.points.size() < 2) {
        return radii;
    }
    for (const auto& point : mesh.points) {
        const auto place = NearestPlace(line.points, point, std::nullopt);
        const Vec3 along = Unit(line.points[place.piece + 1] - line.points[place.piece]);
        const double radius = Length(Beside(point - line.points[place.piece], along));
        for (const std::size_t end : {place.piece, place.piece + 1}) { // The point follows both.
            radii[end] = std::max(radii[end], radius);
        }
    }
    return radii;
}

core::Result<core::FlexiblePart> SuggestPlug(const Mesh& mesh, const std::optional<Vec3>& axis) {
    if (mesh.triangles.empty()) {
        return Found::Failure("The part has no surface.");
    }
    const auto spread = SpreadOf(mesh);
    auto line = LineAlong(mesh, spread.middle, axis ? Unit(*axis) : RoundAxisOf(spread));
    if (line.empty()) {
        return Found::Failure("The part is flat, so it cannot be a plug.");
    }
    const auto fine = Refined(mesh, LongestEdgeFor({line, {}}) / 2.0); // So that each point of the line has some points around it
    auto radii = RadiiAlong(fine, {line, {}});
    const auto middle = radii.begin() + static_cast<std::ptrdiff_t>(radii.size() / 2);
    if (*std::max_element(radii.begin(), middle) > *std::max_element(middle, radii.end())) {
        std::ranges::reverse(line);
        std::ranges::reverse(radii);
    }
    const auto neck = NeckIn(radii);
    if (!neck) {
        return Found::Failure("The part has no neck between two wider places, so nothing has to squeeze through its hole. It can arrive like a stiff part.");
    }
    core::FlexiblePart part{.kind = core::FlexibleKind::Plug, .neck = neck};
    for (const auto& p : line) {
        part.line.push_back({p.x, p.y, p.z});
    }
    return Found::Success(std::move(part));
}

std::vector<double> WidthsOnTheWay(const Line& line, const core::Neck& neck, const std::vector<double>& radii, double ahead) {
    std::vector<double> widths(radii.size(), 1.0);
    const double length = LengthOf(line.points);
    const double narrow = neck.diameter / 2.0;
    // Rubber cannot get wide at once behind the hole. When the plug has arrived, it has to: its neck has sharp edges.
    const double soft = std::min(narrow, std::abs(ahead));
    for (std::size_t i = 0; i < radii.size(); ++i) {
        const double place = length * static_cast<double>(i) / static_cast<double>(radii.size() - 1) + ahead;
        const double outside = std::max({neck.from * length - place, place - neck.to * length, 0.0}); // Of the hole
        const double share = outside == 0.0 ? 0.0 : outside < soft ? outside / soft : 1.0;
        if (radii[i] > narrow) {
            widths[i] = std::lerp(narrow / radii[i], 1.0, share * share * (3.0 - 2.0 * share));
        }
    }
    return widths;
}

} // namespace instructor::flexible
