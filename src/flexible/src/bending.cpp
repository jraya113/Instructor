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

BendingMesh::BendingMesh(Mesh mesh, Line rest, const std::optional<Vec3>& across) : mesh_(std::move(mesh)), rest_(std::move(rest)) {
    const auto direction = across ? std::optional(Unit(*across)) : std::nullopt;
    ties_.reserve(mesh_.points.size());
    for (std::size_t i = 0; i < mesh_.points.size(); ++i) {
        const auto place = NearestPlace(rest_.points, mesh_.points[i], direction);
        const auto start = Back(rest_.frames[place.piece]);
        const auto end = Back(rest_.frames[place.piece + 1]);
        ties_.push_back({place.piece, place.share, Turned(start, mesh_.points[i] - rest_.points[place.piece]),
                         Turned(end, mesh_.points[i] - rest_.points[place.piece + 1]), Turned(start, mesh_.normals[i]),
                         Turned(end, mesh_.normals[i])});
    }
}

Mesh BendingMesh::In(const Line& shape, const Squeeze& squeeze) const {
    const double wider = 1.0 / std::sqrt(squeeze.height);
    const auto pressed = [&](const Vec3& p) { return Vec3{p.x, p.y * wider, squeeze.floor + (p.z - squeeze.floor) * squeeze.height}; };
    Mesh out;
    out.triangles = mesh_.triangles;
    out.points.reserve(ties_.size());
    out.normals.reserve(ties_.size());
    for (const auto& tie : ties_) {
        const auto& start = shape.frames[tie.piece];
        const auto& end = shape.frames[tie.piece + 1];
        out.points.push_back(Mix(shape.points[tie.piece] + Turned(start, pressed(tie.fromStart)),
                                 shape.points[tie.piece + 1] + Turned(end, pressed(tie.fromEnd)), tie.share));
        out.normals.push_back(Unit(Mix(Turned(start, tie.normalAtStart), Turned(end, tie.normalAtEnd), tie.share)));
    }
    return out;
}

} // namespace instructor::flexible
