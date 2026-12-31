#include "meshes.hpp"

#include "bends.hpp"
#include "bytes.hpp"
#include "instructor/core/fixtures.hpp"
#include "instructor/core/sharp_edges.hpp"
#include "instructor/core/step_sight.hpp"
#include "instructor/motion/arrival.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/mesh_shape.hpp"

#include <nlohmann/json.hpp>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace instructor::publish {

namespace {

using nlohmann::json;
using spark3d::io::IoPipeline;
using spark3d::io::TriangleMesh;
namespace kernel = spark3d::kernel;

constexpr double kFineness = 0.002; // Largest distance of the triangles from the shape, as a share of its size. Half as fine as in Author
constexpr double kFinest = 0.01;    // In millimeters
constexpr core::Color kPlain{0.72, 0.76, 0.81}; // As in ModelView

struct Part {
    const core::Node* node;
    TriangleMesh mesh;
};

std::optional<TriangleMesh> WebMeshOf(const core::Shape& shape) {
    const auto box = kernel::KernelAdapter::ComputeBoundingBox(shape);
    if (!box) {
        return std::nullopt;
    }
    const double size = std::max({box.value.SizeX(), box.value.SizeY(), box.value.SizeZ()});
    auto mesh = IoPipeline::TessellateShape(shape, std::max(size * kFineness, kFinest));
    if (!mesh || mesh.value.Empty() || mesh.value.normals.size() != mesh.value.positions.size()) {
        return std::nullopt;
    }
    if (kernel::IsMesh(shape)) { // As in ModelView
        core::SplitAtSharpEdges(mesh.value.positions, mesh.value.normals, mesh.value.triangles);
    }
    return std::move(mesh.value);
}

/// The same part with about `wanted` triangles. As it was when that does not work.
TriangleMesh Simplified(TriangleMesh mesh, std::size_t wanted) {
    kernel::Triangles all;
    all.points.reserve(mesh.positions.size());
    for (const auto& p : mesh.positions) {
        all.points.push_back({p[0], p[1], p[2]});
    }
    all.corners.assign(mesh.triangles.begin(), mesh.triangles.end());
    const auto fewer = kernel::SimplifyMesh(kernel::JoinCorners(all), wanted);
    if (const auto shape = kernel::MakeMeshShape(fewer)) {
        if (auto simple = WebMeshOf(shape.value); simple && simple->triangles.size() < mesh.triangles.size()) {
            return std::move(*simple);
        }
    }
    return mesh;
}

/// The mesh and its edges in a box of 65535 units, with the place and size of that box.
struct Packed {
    std::string bytes;
    std::size_t edges = 0;
    bool isClosed = true;
    std::array<double, 3> place{};
    double unit = 1.0;
};

Packed Pack(const TriangleMesh& mesh) {
    constexpr double kUnits = std::numeric_limits<std::uint16_t>::max();
    constexpr double kNormal = std::numeric_limits<std::int8_t>::max();
    Packed packed;
    packed.place.fill(std::numeric_limits<double>::max());
    std::array<double, 3> end;
    end.fill(std::numeric_limits<double>::lowest());
    for (const auto& p : mesh.positions) {
        for (std::size_t i = 0; i < 3; ++i) {
            packed.place[i] = std::min(packed.place[i], static_cast<double>(p[i]));
            end[i] = std::max(end[i], static_cast<double>(p[i]));
        }
    }
    // One unit for all directions. Otherwise the normals would have to be bent too.
    packed.unit = std::max({end[0] - packed.place[0], end[1] - packed.place[1], end[2] - packed.place[2], 1e-6}) / kUnits;
    for (const auto& p : mesh.positions) {
        for (std::size_t i = 0; i < 3; ++i) {
            Append(packed.bytes, static_cast<std::uint16_t>(std::lround((p[i] - packed.place[i]) / packed.unit)));
        }
        Append(packed.bytes, std::uint16_t{0}); // Graphics cards want steps of 4 bytes.
    }
    for (const auto& n : mesh.normals) {
        for (std::size_t i = 0; i < 3; ++i) {
            Append(packed.bytes, static_cast<std::int8_t>(std::lround(std::clamp(static_cast<double>(n[i]), -1.0, 1.0) * kNormal)));
        }
        Append(packed.bytes, std::int8_t{0});
    }
    const bool isSmall = mesh.positions.size() <= std::numeric_limits<std::uint16_t>::max();
    const auto appendPoint = [&packed, isSmall](std::uint32_t point) {
        if (isSmall) {
            Append(packed.bytes, static_cast<std::uint16_t>(point));
        } else {
            Append(packed.bytes, point);
        }
    };
    for (const auto& triangle : mesh.triangles) {
        std::ranges::for_each(triangle, appendPoint);
    }
    const auto edges = core::SharpEdgesOf(mesh.positions, mesh.normals, mesh.triangles);
    for (const auto& [from, to] : edges.lines) {
        appendPoint(from);
        appendPoint(to);
    }
    packed.edges = edges.lines.size();
    packed.isClosed = edges.isClosed;
    packed.bytes.resize((packed.bytes.size() + 3) / 4 * 4); // The next mesh starts at a multiple of 4.
    return packed;
}

std::string Compressed(const std::string& bytes) {
    auto size = compressBound(static_cast<uLong>(bytes.size()));
    std::string out(size, '\0');
    if (compress2(reinterpret_cast<Bytef*>(out.data()), &size, reinterpret_cast<const Bytef*>(bytes.data()), static_cast<uLong>(bytes.size()),
                  Z_BEST_COMPRESSION) != Z_OK) {
        throw std::runtime_error("The model cannot be compressed.");
    }
    out.resize(size);
    return out;
}

/// The first step in which the part is there. The first of all when no step adds it.
std::size_t FirstStepWith(const std::string& part, const core::Project& project) {
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        if (core::AddsPart(project.model, project.steps[i], part)) {
            return i;
        }
    }
    return 0;
}

/// From which side each part arrives. Parts that no step adds are not in here.
std::map<std::string, core::Vec3> SidesOf(const core::Project& project) {
    std::map<std::string, core::Vec3> all;
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        all.merge(motion::SidesOfArrival(project, i));
    }
    return all;
}

} // namespace

std::string Base64(std::string_view bytes) {
    constexpr std::string_view kDigits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const auto byte = [&](std::size_t at) { return at < bytes.size() ? static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at])) : 0U; };
        const std::uint32_t three = byte(i) << 16U | byte(i + 1) << 8U | byte(i + 2);
        out += kDigits[three >> 18U];
        out += kDigits[three >> 12U & 63U];
        out += i + 1 < bytes.size() ? kDigits[three >> 6U & 63U] : '=';
        out += i + 2 < bytes.size() ? kDigits[three & 63U] : '=';
    }
    return out;
}

WebModel MeshesOf(const core::Project& project, std::size_t mostTriangles) {
    WebModel out;
    std::vector<Part> parts;
    for (const auto* node : PartsOf(project.model)) {
        if (auto mesh = WebMeshOf(node->shape)) {
            out.triangles += mesh->triangles.size();
            parts.push_back({node, std::move(*mesh)});
        }
    }
    if (out.triangles > mostTriangles) {
        const double share = static_cast<double>(mostTriangles) / static_cast<double>(out.triangles);
        out.isSimplified = true;
        out.triangles = 0;
        for (auto& part : parts) {
            const auto wanted = static_cast<double>(part.mesh.triangles.size()) * share;
            part.mesh = Simplified(std::move(part.mesh), static_cast<std::size_t>(wanted));
            out.triangles += part.mesh.triangles.size();
        }
    }
    const Bends bends(project);
    bool hasBends = false;
    for (auto& part : parts) {
        if (bends.Has(part.node->id)) {
            const auto before = part.mesh.triangles.size();
            part.mesh = bends.Refined(part.node->id, part.mesh);
            out.triangles += part.mesh.triangles.size() - before;
            hasBends = true;
        }
    }
    out.isEmpty = parts.empty();
    std::map<std::string, std::size_t> places; // In the list for the viewer
    for (const auto& part : parts) {
        places.emplace(part.node->id, places.size());
    }

    const auto sides = SidesOf(project);
    std::string bytes;
    std::map<std::string, std::size_t> known; // Parts that only stand elsewhere, such as screws, share one mesh.
    json meshes = json::array();
    json list = json::array();
    for (const auto& part : parts) {
        auto packed = Pack(part.mesh);
        const auto [mesh, isNew] = known.try_emplace(std::move(packed.bytes), meshes.size());
        if (isNew) {
            meshes.push_back({{"start", bytes.size()}, {"points", part.mesh.positions.size()}, {"triangles", part.mesh.triangles.size()}, {"edges", packed.edges}});
            if (!packed.isClosed) {
                meshes.back()["isOpen"] = true;
            }
            bytes += mesh->first;
        }
        const auto side = sides.contains(part.node->id) ? sides.at(part.node->id) : core::Vec3{};
        const auto color = part.node->color.value_or(kPlain);
        list.push_back({{"name", part.node->name},
                        {"mesh", mesh->second},
                        {"color", {color.r, color.g, color.b}},
                        {"place", packed.place},
                        {"unit", packed.unit},
                        {"side", {side.x, side.y, side.z}},
                        {"from", FirstStepWith(part.node->id, project)}});
        if (bends.Has(part.node->id)) {
            list.back()["bend"] = bends.Write(part.node->id, part.mesh, places, bytes);
        }
    }
    json arrivals = json::array(); // For each step, the parts that it adds
    for (const auto& step : project.steps) {
        json added = json::array();
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (core::AddsPart(project.model, step, parts[i].node->id)) {
                added.push_back(i);
            }
        }
        arrivals.push_back(std::move(added));
    }
    // For each step, the parts that it hides, and those that it makes see-through
    json hidden = json::array();
    json seeThrough = json::array();
    bool hasSight = false;
    for (std::size_t step = 0; step < project.steps.size(); ++step) {
        const auto sight = core::SightIn(project, step);
        const auto numbers = [&places](const std::set<std::string>& ids) {
            json list = json::array();
            for (const auto& id : ids) {
                if (const auto place = places.find(id); place != places.end()) {
                    list.push_back(place->second);
                }
            }
            return list;
        };
        hidden.push_back(numbers(sight.hidden));
        seeThrough.push_back(numbers(sight.seeThrough));
        hasSight = hasSight || !hidden.back().empty() || !seeThrough.back().empty();
    }
    // An older viewer would show the flexible parts in their last shape all the time, and hidden parts in every step.
    json model{{"version", hasSight ? 3 : hasBends ? 2 : 1}, {"meshes", meshes}, {"parts", list}, {"arrivals", arrivals}, {"data", Base64(Compressed(bytes))}};
    if (hasBends) {
        model["legs"] = bends.Legs();
    }
    if (hasSight) {
        model["hidden"] = std::move(hidden);
        model["seeThrough"] = std::move(seeThrough);
    }
    out.json = model.dump();
    return out;
}

} // namespace instructor::publish
