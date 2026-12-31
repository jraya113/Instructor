#include "instructor/flexible/drawn_cable.hpp"

#include "instructor/flexible/line.hpp"
#include "spark3d/kernel/mesh_shape.hpp"
#include "vectors.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <utility>

namespace instructor::flexible {

namespace {

constexpr std::uint32_t kSides = 16; // Of the outline, which is almost round

/// Closes an end of the tube. The outline there gets points of its own, so that the edge looks sharp.
void AddEnd(Mesh& mesh, std::uint32_t firstOfOutline, const Vec3& middle, const Vec3& outward, bool isLast) {
    const auto center = static_cast<std::uint32_t>(mesh.points.size());
    mesh.points.push_back(middle);
    for (std::uint32_t k = 0; k < kSides; ++k) {
        mesh.points.push_back(Vec3(mesh.points[firstOfOutline + k]));
    }
    mesh.normals.resize(mesh.points.size(), outward);
    for (std::uint32_t k = 0; k < kSides; ++k) {
        const std::uint32_t a = center + 1 + k;
        const std::uint32_t b = center + 1 + (k + 1) % kSides;
        mesh.triangles.push_back(isLast ? std::array{center, a, b} : std::array{center, b, a});
    }
}

/// What the project keeps of a drawn cable, besides the cable itself
struct Made {
    core::Shape shape;
    std::vector<core::Point> line;
};

core::Result<Made> Make(const core::DrawnCable& cable) {
    using Out = core::Result<Made>;
    const auto way = WayOf(cable);
    const double length = LengthOf(way);
    if (!(cable.diameter > 0.0) || !(length > 0.0)) {
        return Out::Failure("A cable needs a thickness and two different points.");
    }
    constexpr double kFewest = 40.0; // Pieces of the line, as for the parts of a CAD model
    constexpr double kMost = 200.0;
    const int pieces = static_cast<int>(std::clamp(length / cable.diameter, kFewest, kMost));
    constexpr int kFiner = 3; // The surface is finer than the line, so that it looks smooth.
    const auto mesh = TubeAlong(Evenly(way, pieces * kFiner, length), cable.diameter);
    auto shape = spark3d::kernel::MakeMeshShape({mesh.points, mesh.triangles});
    if (!shape) {
        return Out::Failure("The cable cannot be made. " + shape.error);
    }
    Made made{std::move(shape.value), {}};
    std::ranges::transform(Evenly(way, pieces, length), std::back_inserter(made.line), [](const Vec3& p) { return core::Point{p.x, p.y, p.z}; });
    return Out::Success(std::move(made));
}

} // namespace

Mesh TubeAlong(const std::vector<Vec3>& line, double diameter) {
    Mesh mesh;
    if (line.size() < 2) {
        return mesh;
    }
    const auto framed = WithFrames(line);
    for (std::size_t i = 0; i < line.size(); ++i) {
        for (std::uint32_t k = 0; k < kSides; ++k) {
            const double angle = 2.0 * std::numbers::pi * k / kSides;
            const Vec3 outward = Turned(framed.frames[i], {0.0, std::cos(angle), std::sin(angle)});
            mesh.points.push_back(line[i] + outward * (diameter / 2.0));
            mesh.normals.push_back(outward);
        }
    }
    const auto lastOutline = static_cast<std::uint32_t>(line.size() - 1) * kSides;
    for (std::uint32_t start = 0; start < lastOutline; start += kSides) {
        for (std::uint32_t k = 0; k < kSides; ++k) {
            const std::uint32_t a = start + k;
            const std::uint32_t b = start + (k + 1) % kSides;
            mesh.triangles.push_back({a, b, b + kSides});
            mesh.triangles.push_back({a, b + kSides, a + kSides});
        }
    }
    AddEnd(mesh, 0, line.front(), Turned(framed.frames.front(), {-1.0, 0.0, 0.0}), false);
    AddEnd(mesh, lastOutline, line.back(), Turned(framed.frames.back(), {1.0, 0.0, 0.0}), true);
    return mesh;
}

std::vector<Vec3> WayOf(const core::DrawnCable& cable) {
    std::vector<Vec3> points;
    for (const auto& p : cable.route) {
        const Vec3 point{p[0], p[1], p[2]};
        if (points.empty() || Length(point - points.back()) > 1e-6) { // The same place twice has no direction.
            points.push_back(point);
        }
    }
    return Smooth(points);
}

std::vector<std::string> DrawnCablesIn(const core::Project& project) {
    std::vector<std::string> ids;
    for (const auto& node : project.model.roots) {
        if (const auto part = project.flexible.find(node.id); part != project.flexible.end() && part->second.drawn) {
            ids.push_back(node.id);
        }
    }
    return ids;
}

core::Result<std::string> AddCable(core::Project& project, const std::string& name, const core::Color& color, const core::DrawnCable& cable) {
    using Out = core::Result<std::string>;
    auto made = Make(cable);
    if (!made) {
        return Out::Failure(made.error);
    }
    const std::string id = "cable-" + core::RandomId();
    project.model.roots.push_back({id, name, std::move(made.value.shape), color, {}});
    auto& part = project.flexible[id];
    part.kind = core::FlexibleKind::Cable;
    part.line = std::move(made.value.line);
    part.drawn = cable;
    return Out::Success(id);
}

std::string ChangeCable(core::Project& project, const std::string& id, const core::DrawnCable& cable) {
    const auto node = std::ranges::find(project.model.roots, id, &core::Node::id);
    const auto part = project.flexible.find(id);
    if (node == project.model.roots.end() || part == project.flexible.end() || !part->second.drawn) {
        return "The cable is not there any more.";
    }
    auto made = Make(cable);
    if (!made) {
        return made.error;
    }
    node->shape = std::move(made.value.shape);
    part->second.line = std::move(made.value.line);
    part->second.drawn = cable;
    return {};
}

void RemoveCable(core::Project& project, const std::string& id) {
    const auto part = project.flexible.find(id);
    if (part == project.flexible.end() || !part->second.drawn) {
        return;
    }
    project.flexible.erase(part);
    std::erase_if(project.model.roots, [&id](const auto& node) { return node.id == id; });
    project.model.fixtures.erase(id);
    for (auto& step : project.steps) {
        std::erase(step.parts, id);
        step.arrivals.erase(id);
        step.shapes.erase(id);
        step.hidden.erase(id);
        step.seeThrough.erase(id);
    }
}

} // namespace instructor::flexible
