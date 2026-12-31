#include "instructor/motion/arrival.hpp"

#include "instructor/core/explode.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <optional>
#include <set>
#include <vector>

namespace instructor::motion {

namespace {

using core::Vec3;

constexpr double kFineness = 0.004;  // Largest distance of the triangles from a part, as a share of its size
constexpr double kFinest = 0.01;     // In millimeters
constexpr int kCells = 96;           // Of the grid, along the longer side of the part
constexpr double kTouching = 0.005;  // Parts may overlap by this share of the size, because triangles are not exact.
constexpr double kSameShare = 0.05;  // Differences below this say nothing, for example at the wall of a hole.
constexpr double kNothing = -std::numeric_limits<double>::infinity();

using Triangle = std::array<Vec3, 3>;

double Dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 Normalized(const Vec3& v) {
    const double length = std::sqrt(Dot(v, v));
    return length > 0.0 ? Vec3{v.x / length, v.y / length, v.z / length} : Vec3{};
}

void AppendTriangles(const core::Shape& shape, std::vector<Triangle>& out) {
    const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(shape);
    if (!box) {
        return;
    }
    const double size = std::max({box.value.SizeX(), box.value.SizeY(), box.value.SizeZ()});
    const auto mesh = spark3d::io::IoPipeline::TessellateShape(shape, std::max(size * kFineness, kFinest));
    if (!mesh) {
        return;
    }
    const auto at = [&mesh](auto corner) {
        const auto& p = mesh.value.positions[corner];
        return Vec3{p[0], p[1], p[2]};
    };
    for (const auto& t : mesh.value.triangles) {
        out.push_back({at(t[0]), at(t[1]), at(t[2])});
    }
}

/// A grid across a direction. Each cell knows the height, along the direction, of what is seen there.
class HeightMap {
public:
    /// The grid covers these triangles.
    HeightMap(const std::vector<Triangle>& triangles, const Vec3& direction) : up_(direction) {
        right_ = Normalized(Cross(std::abs(direction.z) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, direction));
        back_ = Cross(direction, right_);
        double left = std::numeric_limits<double>::max();
        double front = left;
        double rightmost = -left;
        double backmost = -left;
        for (const auto& triangle : triangles) {
            for (const auto& corner : triangle) {
                left = std::min(left, Dot(corner, right_));
                rightmost = std::max(rightmost, Dot(corner, right_));
                front = std::min(front, Dot(corner, back_));
                backmost = std::max(backmost, Dot(corner, back_));
            }
        }
        left_ = left;
        front_ = front;
        cell_ = std::max({rightmost - left, backmost - front, 1e-6}) / kCells;
        columns_ = std::clamp(static_cast<int>(std::ceil((rightmost - left) / cell_)), 1, kCells);
        rows_ = std::clamp(static_cast<int>(std::ceil((backmost - front) / cell_)), 1, kCells);
    }

    /// The highest triangle in each cell. `sign` -1 gives the lowest, with its height negated.
    [[nodiscard]] std::vector<double> Highest(const std::vector<Triangle>& triangles, double sign) const {
        std::vector<double> heights(static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_), kNothing);
        for (const auto& triangle : triangles) {
            Draw(triangle, sign, heights);
        }
        return heights;
    }

private:
    struct Flat {
        double x;
        double y;
        double height;
    };

    [[nodiscard]] Flat Seen(const Vec3& p) const { return {(Dot(p, right_) - left_) / cell_ - 0.5, (Dot(p, back_) - front_) / cell_ - 0.5, Dot(p, up_)}; }

    void Draw(const Triangle& triangle, double sign, std::vector<double>& heights) const {
        const auto a = Seen(triangle[0]);
        const auto b = Seen(triangle[1]);
        const auto c = Seen(triangle[2]);
        const double area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::abs(area) < 1e-9) {
            return; // Seen from its edge
        }
        const auto first = [](double value) { return std::max(0, static_cast<int>(std::ceil(std::max(value, -1.0)))); };
        const auto last = [](double value, int count) { return static_cast<int>(std::floor(std::min(value, count - 1.0))); };
        for (int y = first(std::min({a.y, b.y, c.y})); y <= last(std::max({a.y, b.y, c.y}), rows_); ++y) {
            for (int x = first(std::min({a.x, b.x, c.x})); x <= last(std::max({a.x, b.x, c.x}), columns_); ++x) {
                const double wb = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / area;
                const double wc = ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / area;
                if (wb >= 0.0 && wc >= 0.0 && wb + wc <= 1.0) {
                    auto& height = heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(columns_) + static_cast<std::size_t>(x)];
                    height = std::max(height, sign * (a.height + wb * (b.height - a.height) + wc * (c.height - a.height)));
                }
            }
        }
    }

    Vec3 up_;
    Vec3 right_;
    Vec3 back_;
    double left_ = 0.0;
    double front_ = 0.0;
    double cell_ = 1.0;
    int columns_ = 1;
    int rows_ = 1;
};

/// How much of the part meets others when it comes from this side, from 0 to 1. A cell is blocked when
/// something is above the lowest place of the part, because all of the way there leads through it.
double BlockedShare(const std::vector<Triangle>& part, const std::vector<Triangle>& others, const Vec3& side) {
    const HeightMap map(part, side);
    const auto bottom = map.Highest(part, -1.0);
    const auto obstacles = map.Highest(others, 1.0);
    double lowest = std::numeric_limits<double>::max();
    double highest = std::numeric_limits<double>::lowest();
    for (const auto& triangle : part) {
        for (const auto& corner : triangle) {
            lowest = std::min(lowest, Dot(corner, side));
            highest = std::max(highest, Dot(corner, side));
        }
    }
    const double touching = std::max(kTouching * (highest - lowest), 2.0 * kFinest);
    int covered = 0;
    int blocked = 0;
    for (std::size_t i = 0; i < bottom.size(); ++i) {
        if (bottom[i] != kNothing) {
            ++covered;
            blocked += obstacles[i] > -bottom[i] + touching ? 1 : 0;
        }
    }
    return covered == 0 ? 0.0 : static_cast<double>(blocked) / covered;
}

/// The side where the exploded view puts the largest part of this group
Vec3 SideInExplodedView(const std::vector<const core::Node*>& group, const std::map<std::string, Vec3>& moves) {
    double largest = -1.0;
    Vec3 side{};
    for (const auto* node : group) {
        const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(node->shape);
        const double size = box ? box.value.SizeX() * box.value.SizeY() * box.value.SizeZ() : 0.0;
        if (const auto move = moves.find(node->id); size > largest && move != moves.end()) {
            largest = size;
            side = Normalized(move->second);
        }
    }
    return Dot(side, side) > 0.0 ? side : Vec3{0, 0, 1};
}

Vec3 FreeSide(const std::vector<const core::Node*>& group, const std::vector<Triangle>& others, const Vec3& preferred) {
    std::vector<Triangle> part;
    for (const auto* node : group) {
        AppendTriangles(node->shape, part);
    }
    if (part.empty() || others.empty()) {
        return preferred;
    }
    Vec3 best = preferred;
    double least = BlockedShare(part, others, preferred);
    // Above comes first: most parts are put on from there.
    for (const Vec3& side : {Vec3{0, 0, 1}, Vec3{0, -1, 0}, Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, -1}}) {
        if (least <= kSameShare) {
            break;
        }
        if (const double share = BlockedShare(part, others, side); share < least - kSameShare) {
            least = share;
            best = side;
        }
    }
    return best;
}

/// The side from which a plug goes through its hole with its narrow end first. Nothing for other parts
std::optional<Vec3> SideOfPlug(const core::Project& project, const std::string& id) {
    const auto part = project.flexible.find(id);
    if (part == project.flexible.end() || part->second.kind != core::FlexibleKind::Plug || part->second.line.size() < 2) {
        return std::nullopt;
    }
    const auto& narrow = part->second.line.front();
    const auto& wide = part->second.line.back();
    return Normalized({wide[0] - narrow[0], wide[1] - narrow[1], wide[2] - narrow[2]});
}

/// The same for parts that come together. Nothing unless all of them are plugs that go the same way
std::optional<Vec3> SideOfPlugs(const core::Project& project, const std::vector<const core::Node*>& group) {
    constexpr double kSameWay = 0.999;
    std::optional<Vec3> side;
    for (const auto* part : group) {
        const auto own = SideOfPlug(project, part->id);
        if (!own || (side && Dot(*side, *own) < kSameWay)) {
            return std::nullopt;
        }
        side = own;
    }
    return side;
}

/// Connectors that come in the same step as their cable come from its side, unless the author chose another one.
void BringAlong(const core::Project& project, const core::Step& step, std::map<std::string, Vec3>& sides) {
    for (const auto& [cable, part] : project.flexible) {
        const auto from = sides.find(cable);
        if (from == sides.end()) {
            continue;
        }
        const Vec3 side = from->second;
        for (const auto& [carried, place] : part.carries) {
            for (auto& [id, own] : sides) {
                const auto isChosen = [&id = id](const auto& arrival) { return core::IsInNode(id, arrival.first); };
                if (core::IsInNode(id, carried) && std::ranges::none_of(step.arrivals, isChosen)) {
                    own = side;
                }
            }
        }
    }
}

} // namespace

std::map<std::string, Vec3> SidesOfArrival(const core::Project& project, std::size_t position) {
    std::map<std::string, Vec3> sides;
    if (position >= project.steps.size()) {
        return sides;
    }
    const auto& step = project.steps[position];
    const auto all = PartsOf(project.model);
    std::map<std::string, std::vector<const core::Node*>> groups; // By the ID in the step
    const auto missing = project.PartsStillMissing(position);
    std::vector<const core::Node*> present;
    for (const auto* part : all) {
        const auto id = std::ranges::find_if(step.parts, [part](const auto& each) { return core::IsInNode(part->id, each); });
        if (id != step.parts.end()) {
            groups[*id].push_back(part);
        } else if (!missing.contains(part->id)) {
            present.push_back(part);
        }
    }
    const bool isAllChosen = std::ranges::all_of(groups, [&step](const auto& group) { return step.arrivals.contains(group.first); });
    std::vector<Triangle> others;
    std::map<std::string, Vec3> moves;
    if (!isAllChosen) {
        moves = core::FullyExploded(project.model);
        for (const auto* part : present) {
            AppendTriangles(part->shape, others);
        }
    }
    for (const auto& [id, group] : groups) {
        const auto chosen = step.arrivals.find(id);
        Vec3 side;
        if (chosen != step.arrivals.end()) {
            side = Normalized({chosen->second.x, chosen->second.y, chosen->second.z});
        } else if (const auto along = SideOfPlugs(project, group)) {
            side = *along;
        } else {
            side = FreeSide(group, others, SideInExplodedView(group, moves));
        }
        for (const auto* part : group) {
            sides[part->id] = side;
        }
    }
    BringAlong(project, step, sides);
    return sides;
}

bool GoesThroughItsHole(const core::Project& project, std::size_t position, const std::string& plug) {
    if (position >= project.steps.size()) {
        return false;
    }
    const auto& added = project.steps[position].parts;
    const auto id = std::ranges::find_if(added, [&plug](const auto& each) { return core::IsInNode(plug, each); });
    if (id == added.end()) {
        return false;
    }
    std::vector<const core::Node*> group;
    std::ranges::copy_if(PartsOf(project.model), std::back_inserter(group), [&id](const auto* part) { return core::IsInNode(part->id, *id); });
    return SideOfPlugs(project, group).has_value();
}

} // namespace instructor::motion
