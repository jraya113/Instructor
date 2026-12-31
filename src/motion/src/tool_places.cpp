#include "instructor/motion/tool_places.hpp"

#include "instructor/core/fasteners.hpp"
#include "instructor/motion/arrival.hpp"
#include "instructor/tools/tool_library.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/shape_placement.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <utility>

namespace instructor::motion {

namespace {

using core::Vec3;
using spark3d::kernel::FaceInfo;
using spark3d::kernel::FaceSurfaceType;
using spark3d::kernel::KernelAdapter;

constexpr double kStraight = 1e-3;      // Largest error of a dot product of directions
constexpr double kSameLength = 0.02;    // In millimeters
constexpr double kFits = 0.03;          // A tool may differ from the hexagon by this share of its size.
constexpr std::size_t kMostFaces = 200; // A part with more is no screw, unless its name says so.
constexpr int kSides = 6;

double Dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 Along(const Vec3& from, const Vec3& direction, double way) {
    return {from.x + direction.x * way, from.y + direction.y * way, from.z + direction.z * way};
}

Vec3 Difference(const Vec3& a, const Vec3& b) {
    return Along(a, b, -1.0);
}

/// `v` turned around an axis of length 1 that is at a right angle to it
Vec3 Turned(const Vec3& v, const Vec3& axis, double angle) {
    return Along({v.x * std::cos(angle), v.y * std::cos(angle), v.z * std::cos(angle)}, Cross(axis, v), std::sin(angle));
}

/// The way from the lowest to the highest corner of the box along this direction
std::pair<double, double> Range(const spark3d::kernel::BoundingBox& box, const Vec3& direction) {
    const Vec3 middle{(box.min.x + box.max.x) / 2.0, (box.min.y + box.max.y) / 2.0, (box.min.z + box.max.z) / 2.0};
    const double half = (std::abs(direction.x) * box.SizeX() + std::abs(direction.y) * box.SizeY() + std::abs(direction.z) * box.SizeZ()) / 2.0;
    return {Dot(middle, direction) - half, Dot(middle, direction) + half};
}

/// The six faces around this axis that start with `first`, each turned by 60 degrees from the one before.
std::vector<const FaceInfo*> Ring(const std::vector<FaceInfo>& flat, const FaceInfo& first, const Vec3& axis) {
    std::vector<const FaceInfo*> ring{&first};
    for (int i = 1; i < kSides; ++i) {
        const Vec3 wanted = Turned(first.normal, axis, i * std::numbers::pi / 3.0);
        const auto next = std::ranges::find_if(flat, [&](const FaceInfo& face) {
            return Dot(face.normal, wanted) > 1.0 - kStraight && std::abs(Dot(Difference(face.centroid, first.centroid), axis)) < kSameLength &&
                   std::abs(face.area - first.area) < 0.02 * first.area;
        });
        if (next == flat.end()) {
            return {};
        }
        ring.push_back(&*next);
    }
    return ring;
}

std::optional<Hexagon> HexagonOf(const std::vector<const FaceInfo*>& ring, const Vec3& axis, const spark3d::kernel::BoundingBox& box) {
    Vec3 middle{};
    for (const auto* face : ring) {
        middle = Along(middle, face->centroid, 1.0 / kSides);
    }
    const double distance = Dot(Difference(ring[0]->centroid, middle), ring[0]->normal); // Negative when the faces look at the axis
    for (const auto* face : ring) {
        if (std::abs(Dot(Difference(face->centroid, middle), face->normal) - distance) > kSameLength) {
            return std::nullopt;
        }
    }
    if (std::abs(distance) < kSameLength) {
        return std::nullopt;
    }
    Hexagon found;
    found.flats = 2.0 * std::abs(distance);
    found.isRecess = distance < 0.0;
    found.height = ring[0]->area * std::numbers::sqrt3 / found.flats;
    const auto [low, high] = Range(box, axis);
    const double below = Dot(middle, axis) - found.height / 2.0 - low;
    const double above = high - Dot(middle, axis) - found.height / 2.0;
    found.isOpenOnBothSides = std::abs(above - below) < 0.1 * found.height;
    found.out = above <= below ? axis : Vec3{-axis.x, -axis.y, -axis.z}; // The head is at the end of a screw.
    found.start = Along(middle, found.out, -found.height / 2.0);
    found.corner = Turned(ring[0]->normal, axis, std::numbers::pi / kSides);
    return found;
}

/// Turns the tool over, so that it comes from the other end of a nut.
Hexagon FromTheOtherSide(Hexagon hexagon) {
    hexagon.start = Along(hexagon.start, hexagon.out, hexagon.height);
    hexagon.out = {-hexagon.out.x, -hexagon.out.y, -hexagon.out.z};
    return hexagon;
}

struct Place {
    std::string part;
    Hexagon hexagon;
};

std::vector<Place> PlacesIn(const core::Project& project, std::size_t position) {
    std::vector<Place> places;
    const auto& step = project.steps[position];
    std::optional<std::map<std::string, Vec3>> sides; // Takes time, and only nuts need it
    for (const auto* part : PartsOf(project.model)) {
        if (std::ranges::none_of(step.parts, [part](const auto& id) { return core::IsInNode(part->id, id); })) {
            continue;
        }
        if (!core::IsFastenerName(part->id) && KernelAdapter::EnumerateFaces(part->shape).size() > kMostFaces) {
            continue;
        }
        for (auto& hexagon : HexagonsIn(part->shape)) {
            if (hexagon.isOpenOnBothSides) {
                if (!sides) {
                    sides = SidesOfArrival(project, position);
                }
                if (const auto side = sides->find(part->id); side != sides->end() && Dot(side->second, hexagon.out) < 0.0) {
                    hexagon = FromTheOtherSide(hexagon);
                }
            }
            places.push_back({part->id, hexagon});
        }
    }
    return places;
}

Vec3 MiddleOf(const core::Model& model) {
    Vec3 low{};
    Vec3 high{};
    bool isFirst = true;
    for (const auto* part : PartsOf(model)) {
        if (const auto box = KernelAdapter::ComputeBoundingBox(part->shape)) {
            const auto& [min, max] = std::pair{box.value.min, box.value.max};
            low = isFirst ? min : Vec3{std::min(low.x, min.x), std::min(low.y, min.y), std::min(low.z, min.z)};
            high = isFirst ? max : Vec3{std::max(high.x, max.x), std::max(high.y, max.y), std::max(high.z, max.z)};
            isFirst = false;
        }
    }
    return {(low.x + high.x) / 2.0, (low.y + high.y) / 2.0, (low.z + high.z) / 2.0};
}

/// The tool on the hexagon, with its handle pointing away from `middle` as far as the six corners allow.
bool Put(core::Model& tool, const Hexagon& hexagon, const tools::HexGrip& grip, const Vec3& middle) {
    const Vec3 start = grip.isAtMiddle ? Along(hexagon.start, hexagon.out, hexagon.height / 2.0) : hexagon.start;
    const Vec3 away = Difference(start, middle);
    Vec3 handle = hexagon.corner;
    // The jaw of a wrench stands at 15 degrees to its shaft.
    const double first = grip.isAtMiddle ? -std::numbers::pi / 12.0 : 0.0;
    double best = -std::numeric_limits<double>::infinity();
    for (int i = 0; i < kSides; ++i) {
        const Vec3 way = Turned(hexagon.corner, hexagon.out, first + i * std::numbers::pi / 3.0);
        if (const double share = Dot(way, away); share > best + kSameLength) {
            best = share;
            handle = way;
        }
    }
    for (auto& part : tool.roots) {
        auto placed = spark3d::kernel::PlaceOnFrame(part.shape, {start, hexagon.out, handle});
        if (!placed) {
            return false;
        }
        part.shape = std::move(placed.value);
    }
    return true;
}

} // namespace

std::vector<Hexagon> HexagonsIn(const core::Shape& shape) {
    std::vector<Hexagon> all;
    const auto box = KernelAdapter::ComputeBoundingBox(shape);
    if (!box) {
        return all;
    }
    auto flat = KernelAdapter::EnumerateFaces(shape);
    std::erase_if(flat, [](const FaceInfo& face) { return face.surfaceType != FaceSurfaceType::Plane; });
    std::vector<int> used;
    for (const auto& first : flat) {
        for (const auto& second : flat) {
            if (std::ranges::find(used, first.index) != used.end()) {
                break;
            }
            if (std::abs(Dot(first.normal, second.normal) - 0.5) > kStraight) {
                continue; // Not the next side of a hexagon
            }
            const Vec3 across = Cross(first.normal, second.normal);
            const double length = std::sqrt(Dot(across, across));
            const Vec3 axis{across.x / length, across.y / length, across.z / length};
            const auto ring = Ring(flat, first, axis);
            if (ring.empty()) {
                continue;
            }
            if (const auto hexagon = HexagonOf(ring, axis, box.value)) {
                all.push_back(*hexagon);
                for (const auto* face : ring) {
                    used.push_back(face->index);
                }
            }
        }
    }
    return all;
}

std::vector<ToolAtWork> ToolsAtWork(const core::Project& project, std::size_t position) {
    std::vector<ToolAtWork> all;
    if (position >= project.steps.size()) {
        return all;
    }
    std::optional<std::vector<Place>> places; // Only when there is a tool to place
    for (const auto& tool : project.steps[position].tools) {
        const auto choice = tools::FindTool(tool.name, tool.setting);
        const auto grip = choice ? tools::HexGripOf(*choice) : std::nullopt;
        if (!grip) {
            continue;
        }
        if (!places) {
            places = PlacesIn(project, position);
        }
        const auto place = std::ranges::find_if(*places, [&grip](const Place& each) {
            return each.hexagon.isRecess == grip->goesInside && std::abs(each.hexagon.flats - grip->flats) < kFits * grip->flats;
        });
        if (place == places->end()) {
            continue;
        }
        auto model = tools::MakeTool(choice->kind, choice->size);
        if (model && Put(model.value, place->hexagon, *grip, MiddleOf(project.model))) {
            all.push_back({std::move(model.value), place->part, place->hexagon.out});
        }
    }
    return all;
}

} // namespace instructor::motion
