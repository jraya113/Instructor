#include "bends.hpp"

#include "bytes.hpp"
#include "instructor/flexible/plug.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace instructor::publish {

namespace {

using nlohmann::json;
using spark3d::io::TriangleMesh;

constexpr int kShapesPerLeg = 30; // The viewer goes straight from one to the next.

flexible::Mesh ToFlexible(const TriangleMesh& mesh) {
    flexible::Mesh out;
    out.triangles = mesh.triangles;
    for (const auto& p : mesh.positions) {
        out.points.push_back({p[0], p[1], p[2]});
    }
    for (const auto& n : mesh.normals) {
        out.normals.push_back({n[0], n[1], n[2]});
    }
    return out;
}

/// Seven numbers for each point: its place, and its frame as a quaternion
void AppendLine(std::string& bytes, const flexible::Line& line) {
    for (std::size_t i = 0; i < line.points.size(); ++i) {
        const auto& p = line.points[i];
        const auto& r = line.frames[i];
        for (const double number : {p.x, p.y, p.z, r.x, r.y, r.z, r.w}) {
            Append(bytes, static_cast<float>(number));
        }
    }
}

} // namespace

Bends::Bends(const core::Project& project) {
    auto all = motion::BendableParts(project);
    for (const auto& [id, part] : all) {
        const auto adds = [&id = id](const core::Step& step) { return std::ranges::any_of(step.parts, [&id](const auto& each) { return core::IsInNode(id, each); }); };
        if (part.neck && std::ranges::any_of(project.steps, adds)) {
            parts_.emplace(id, part);
        }
    }
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        steps_.emplace_back(project, i);
        for (const auto& [id, shape] : steps_.back().ShapesAt(1.0)) {
            if (auto part = all.extract(id)) {
                parts_.insert(std::move(part));
            }
        }
    }
}

bool Bends::Has(const std::string& part) const {
    return parts_.contains(part);
}

TriangleMesh Bends::Refined(const std::string& part, const TriangleMesh& mesh) const {
    const auto& bendable = parts_.at(part);
    const auto fine = flexible::Refined(ToFlexible(mesh), flexible::LongestEdgeFor(bendable.line), bendable.across);
    const auto toFloats = [](const core::Vec3& v) { return std::array{static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; };
    TriangleMesh out;
    out.triangles = fine.triangles;
    std::ranges::transform(fine.points, std::back_inserter(out.positions), toFloats);
    std::ranges::transform(fine.normals, std::back_inserter(out.normals), toFloats);
    return out;
}

json Bends::Write(const std::string& part, const TriangleMesh& mesh, const std::map<std::string, std::size_t>& places, std::string& bytes) const {
    const auto& bendable = parts_.at(part);
    const auto count = bendable.line.points.size();
    const flexible::BendingMesh bending(ToFlexible(mesh), bendable);
    json out{{"line", count}, {"floor", bending.Floor()}, {"rest", bytes.size()}};
    AppendLine(bytes, bendable.line);
    out["along"] = bytes.size();
    for (const double place : bending.PlacesAlong()) {
        const double share = place / static_cast<double>(count - 1);
        Append(bytes, static_cast<std::uint16_t>(std::lround(share * std::numeric_limits<std::uint16_t>::max())));
    }
    bytes.resize((bytes.size() + 3) / 4 * 4);

    if (bendable.neck) {
        out["neck"] = {bendable.neck->from, bendable.neck->to, bendable.neck->diameter};
        out["radii"] = flexible::RadiiAlong(ToFlexible(mesh), bendable.line);
    }

    for (const auto& [carried, place] : bendable.carries) {
        if (const auto found = places.find(carried); found != places.end()) {
            out["carries"].push_back({found->second, std::lround(std::clamp(place, 0.0, 1.0) * static_cast<double>(count - 1))});
        }
    }

    json steps = json::array();
    for (const auto& step : steps_) {
        if (!step.ShapesAt(1.0).contains(part)) {
            steps.push_back(nullptr); // As in the model
            continue;
        }
        const int last = step.Changes(part) ? kShapesPerLeg * step.Legs() : 0;
        json heights = json::array();
        json widths = json::array();
        const auto start = bytes.size();
        for (int i = 0; i <= last; ++i) {
            const auto shape = step.ShapesAt(last == 0 ? 1.0 : static_cast<double>(i) / last).at(part);
            AppendLine(bytes, shape.line);
            heights.push_back(shape.squeeze);
            widths.push_back(shape.width);
        }
        steps.push_back({{"start", start}, {"heights", heights}});
        if (std::ranges::any_of(widths, [](const json& width) { return width != 1.0; })) {
            steps.back()["widths"] = std::move(widths);
        }
    }
    out["steps"] = std::move(steps);
    return out;
}

std::vector<int> Bends::Legs() const {
    std::vector<int> legs;
    std::ranges::transform(steps_, std::back_inserter(legs), &motion::ShapeChanges::Legs);
    return legs;
}

} // namespace instructor::publish
