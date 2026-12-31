#include "instructor/flexible/bending.hpp"

#include "vectors.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <utility>

namespace instructor::flexible {

Mesh Refined(Mesh mesh, double longest, const std::optional<Vec3>& across) {
    if (!(longest > 0.0)) {
        return mesh;
    }
    const auto direction = across ? std::optional(Unit(*across)) : std::nullopt;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> middles; // Neighbors share the new point.
    const auto middleOf = [&](std::uint32_t a, std::uint32_t b) {
        const auto [entry, isNew] = middles.try_emplace(std::minmax(a, b), static_cast<std::uint32_t>(mesh.points.size()));
        if (isNew) {
            mesh.points.push_back((mesh.points[a] + mesh.points[b]) * 0.5);
            mesh.normals.push_back(Unit(mesh.normals[a] + mesh.normals[b]));
        }
        return entry->second;
    };
    std::vector<std::array<std::uint32_t, 3>> done;
    auto open = std::move(mesh.triangles);
    while (!open.empty()) {
        const auto t = open.back();
        open.pop_back();
        // The longest edge is the one to split. Whether an edge is split depends only on the edge, so no gaps open.
        std::size_t side = 0;
        double most = -1.0;
        for (std::size_t i = 0; i < 3; ++i) {
            const double size = Length(Beside(mesh.points[t[(i + 1) % 3]] - mesh.points[t[i]], direction));
            if (size > most) {
                most = size;
                side = i;
            }
        }
        if (most <= longest) {
            done.push_back(t);
            continue;
        }
        const auto a = t[side];
        const auto b = t[(side + 1) % 3];
        const auto c = t[(side + 2) % 3];
        const auto middle = middleOf(a, b);
        open.push_back({a, middle, c});
        open.push_back({middle, b, c});
    }
    mesh.triangles = std::move(done);
    return mesh;
}

double LongestEdgeFor(const Line& line) {
    constexpr double kPieces = 1.5;
    return line.points.size() < 2 ? 0.0 : kPieces * LengthOf(line.points) / static_cast<double>(line.points.size() - 1);
}

double WidthWhenStretched(double stretch) {
    return 1.0 / std::sqrt(stretch);
}

Placement CarriedBy(const Line& rest, const Line& now, double place) {
    const auto last = std::min(rest.points.size(), now.points.size()) - 1;
    const auto at = static_cast<std::size_t>(std::lround(std::clamp(place, 0.0, 1.0) * static_cast<double>(last)));
    const Rotation turn = now.frames[at] * Back(rest.frames[at]);
    return {turn, now.points[at] - Turned(turn, rest.points[at])};
}

BendingMesh::BendingMesh(Mesh mesh, Bendable rest) : mesh_(std::move(mesh)), rest_(std::move(rest.line)) {
    const auto direction = rest.across ? std::optional(Unit(*rest.across)) : std::nullopt;
    ties_.reserve(mesh_.points.size());
    for (std::size_t i = 0; i < mesh_.points.size(); ++i) {
        const auto place = NearestPlace(rest_.points, mesh_.points[i], direction);
        const auto start = Back(rest_.frames[place.piece]);
        const auto end = Back(rest_.frames[place.piece + 1]);
        ties_.push_back({place.piece, place.share, Turned(start, mesh_.points[i] - rest_.points[place.piece]),
                         Turned(end, mesh_.points[i] - rest_.points[place.piece + 1]), Turned(start, mesh_.normals[i]),
                         Turned(end, mesh_.normals[i])});
        floor_ = std::min(floor_, ties_.back().fromStart.z);
    }
}

std::vector<double> BendingMesh::PlacesAlong() const {
    std::vector<double> places;
    places.reserve(ties_.size());
    for (const auto& tie : ties_) {
        places.push_back(static_cast<double>(tie.piece) + tie.share);
    }
    return places;
}

Mesh BendingMesh::In(const BentShape& shape) const {
    const auto& [points, frames] = shape.line;
    const double wider = 1.0 / std::sqrt(shape.squeeze);
    const auto pressed = [&](const Vec3& p, std::size_t at) {
        const double width = shape.width * (shape.widths.empty() ? 1.0 : shape.widths[at]);
        return Vec3{p.x, p.y * wider * width, (floor_ + (p.z - floor_) * shape.squeeze) * width};
    };
    Mesh out;
    out.triangles = mesh_.triangles;
    out.points.reserve(ties_.size());
    out.normals.reserve(ties_.size());
    for (const auto& tie : ties_) {
        const auto& start = frames[tie.piece];
        const auto& end = frames[tie.piece + 1];
        out.points.push_back(Mix(points[tie.piece] + Turned(start, pressed(tie.fromStart, tie.piece)), points[tie.piece + 1] + Turned(end, pressed(tie.fromEnd, tie.piece + 1)), tie.share));
        out.normals.push_back(Unit(Mix(Turned(start, tie.normalAtStart), Turned(end, tie.normalAtEnd), tie.share)));
    }
    return out;
}

} // namespace instructor::flexible
