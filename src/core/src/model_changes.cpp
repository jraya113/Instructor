#include "instructor/core/model_changes.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/measure.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <string_view>
#include <utility>

namespace instructor::core {

namespace {

using spark3d::kernel::BodyMass;
using spark3d::kernel::KernelAdapter;
namespace kernel = spark3d::kernel;

// A shape that is computed again differs by less. A real change of a part is larger.
constexpr double kNearlySame = 1.0e-6; // Of the value
constexpr double kNearlyThere = 1.0e-3; // Millimeters

enum class Difference { None, Place, Shape };

bool IsNear(double a, double b, double share = kNearlySame) {
    return std::abs(a - b) <= share * std::max(std::abs(a), std::abs(b)) + 1.0e-9;
}

double Distance(const Vec3& a, const Vec3& b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

using Matrix = std::array<std::array<double, 3>, 3>;

/// Three numbers of the moments of inertia that stay the same when the body is turned
std::array<double, 3> WhenTurned(const Matrix& m) {
    const double sum = m[0][0] + m[1][1] + m[2][2];
    double squares = 0.0;
    for (const auto& row : m) {
        for (const double value : row) {
            squares += value * value;
        }
    }
    const double volume = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                          m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    return {sum, std::sqrt(squares), std::cbrt(volume)};
}

Difference Compare(const BodyMass& a, const BodyMass& b) {
    if (!IsNear(a.volume, b.volume) || !IsNear(a.area, b.area)) {
        return Difference::Shape;
    }
    const auto one = WhenTurned(a.inertia);
    const auto other = WhenTurned(b.inertia);
    constexpr double kMoments = 1.0e-5; // They add up more rounding.
    for (std::size_t i = 0; i < one.size(); ++i) {
        if (!IsNear(one[i], other[i], kMoments)) {
            return Difference::Shape;
        }
    }
    if (Distance(a.center, b.center) > kNearlyThere) {
        return Difference::Place;
    }
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < 3; ++j) {
            if (std::abs(a.inertia[i][j] - b.inertia[i][j]) > kMoments * one[0]) {
                return Difference::Place;
            }
        }
    }
    return Difference::None;
}

/// For bodies that are not closed, such as many meshes
Difference CompareSurfaces(const Shape& a, const Shape& b) {
    const auto area = KernelAdapter::ComputeSurfaceArea(a);
    const auto otherArea = KernelAdapter::ComputeSurfaceArea(b);
    const auto box = KernelAdapter::ComputeBoundingBox(a);
    const auto otherBox = KernelAdapter::ComputeBoundingBox(b);
    if (!area || !otherArea || !box || !otherBox || !IsNear(area.value, otherArea.value)) {
        return Difference::Shape;
    }
    const auto isThere = [](const Vec3& from, const Vec3& to) { return Distance(from, to) <= kNearlyThere; };
    if (isThere(box.value.min, otherBox.value.min) && isThere(box.value.max, otherBox.value.max)) {
        return Difference::None;
    }
    const auto size = [](const kernel::BoundingBox& each) { return Vec3{each.SizeX(), each.SizeY(), each.SizeZ()}; };
    return isThere(size(box.value), size(otherBox.value)) ? Difference::Place : Difference::Shape;
}

Difference Compare(const Shape& a, const Shape& b) {
    const auto text = KernelAdapter::SerializeBrepWithoutDisplay(a);
    if (const auto other = KernelAdapter::SerializeBrepWithoutDisplay(b); text && other && text.value == other.value) {
        return Difference::None; // So it nearly always is.
    }
    const auto mass = kernel::MeasureMass(a);
    const auto otherMass = kernel::MeasureMass(b);
    return mass && otherMass ? Compare(mass.value, otherMass.value) : CompareSurfaces(a, b);
}

void AddOnce(std::vector<std::string>& names, const std::string& name) {
    if (std::ranges::find(names, name) == names.end()) {
        names.push_back(name);
    }
}

bool CopyShapes(std::vector<Node>& nodes) {
    return std::ranges::all_of(nodes, [](Node& node) {
        if (!node.shape.IsNull()) {
            auto copy = kernel::CopyForMeasuring({node.shape, kernel::MeasuredItem::Kind::Body, -1});
            if (!copy) {
                return false;
            }
            node.shape = std::move(copy.value.body);
        }
        return CopyShapes(node.children);
    });
}

bool IsDrawn(const Project& project, const Node& node) {
    const auto part = project.flexible.find(node.id);
    return part != project.flexible.end() && part->second.drawn.has_value();
}

} // namespace

bool HaveSameShape(const Shape& a, const Shape& b) { return Compare(a, b) != Difference::Shape; }

bool IsSameInPlace(const Shape& a, const Shape& b) { return Compare(a, b) == Difference::None; }

std::optional<Model> CopyForComparing(const Project& project) {
    Model copy = project.model;
    std::erase_if(copy.roots, [&project](const Node& node) { return IsDrawn(project, node); });
    return CopyShapes(copy.roots) ? std::optional(std::move(copy)) : std::nullopt;
}

ModelChanges CompareModels(const Model& before, const Model& now) {
    std::map<std::string_view, const Node*> old;
    for (const auto* part : PartsOf(before)) {
        old.emplace(part->id, part);
    }
    ModelChanges changes;
    for (const auto* part : PartsOf(now)) {
        const auto known = old.find(part->id);
        if (known == old.end()) {
            AddOnce(changes.added, part->name);
            continue;
        }
        const auto difference = Compare(known->second->shape, part->shape);
        if (difference != Difference::None) {
            AddOnce(difference == Difference::Shape ? changes.reshaped : changes.moved, part->name);
        }
        old.erase(known);
    }
    for (const auto* part : PartsOf(before)) {
        if (old.contains(part->id)) {
            AddOnce(changes.removed, part->name);
        }
    }
    return changes;
}

void TakeOverModel(Project& project, Model now) {
    std::ranges::copy_if(project.model.roots, std::back_inserter(now.roots), [&project](const Node& node) { return IsDrawn(project, node); });
    now.fixtures = std::move(project.model.fixtures);
    std::erase_if(now.fixtures, [&now](const std::string& id) { return !FindNode(now, id); });
    if (project.title == project.model.name) { // Nobody chose another one. See NameOf.
        project.title = now.name;
    }
    for (const auto& [id, name] : project.model.chosenNames) {
        Rename(now, id, name);
    }
    project.model = std::move(now);
}

} // namespace instructor::core
