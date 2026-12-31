#include "building.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"

#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace instructor::tools {

namespace {

using spark3d::kernel::BooleanOp;
using spark3d::kernel::KernelAdapter;

template <typename Result>
Shape Need(Result result) {
    if (!result) {
        throw std::runtime_error(result.error);
    }
    return std::move(result.value);
}

Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 Along(const Vec3& start, const Vec3& direction, double way) {
    return {start.x + direction.x * way, start.y + direction.y * way, start.z + direction.z * way};
}

} // namespace

std::vector<Vec2> Hexagon(double acrossFlats) {
    std::vector<Vec2> corners;
    const double radius = acrossFlats / std::numbers::sqrt3;
    for (int i = 0; i < 6; ++i) {
        const double angle = i * std::numbers::pi / 3.0;
        corners.push_back({radius * std::cos(angle), radius * std::sin(angle)});
    }
    return corners;
}

Shape Prism(const std::vector<Vec2>& section, const Vec3& start, const Vec3& direction, const Vec3& x, double length) {
    return Need(KernelAdapter::Extrude(Need(KernelAdapter::MakePolygonFace(section, {start, direction, x})), direction, length));
}

Shape Turned(const std::vector<Vec2>& profile, const Vec3& start, const Vec3& axis, const Vec3& outward) {
    const auto face = Need(KernelAdapter::MakePolygonFace(profile, {start, Cross(axis, outward), axis}));
    return Need(KernelAdapter::Revolve(face, {start, axis}, 2.0 * std::numbers::pi));
}

Shape Cylinder(double diameter, const Vec3& start, const Vec3& direction, double length) {
    return Need(KernelAdapter::MakeCylinder(diameter / 2.0, length, {start, direction}));
}

Shape Box(const Vec3& corner, const Vec3& size) {
    return Need(KernelAdapter::MakeBox(size.x, size.y, size.z, corner));
}

Shape Join(const std::vector<Shape>& shapes) {
    Shape all = shapes.at(0);
    for (std::size_t i = 1; i < shapes.size(); ++i) {
        all = Need(KernelAdapter::Boolean(all, shapes[i], BooleanOp::Fuse));
    }
    return all;
}

Shape Cut(Shape from, const std::vector<Shape>& tools) {
    for (const auto& tool : tools) {
        from = Need(KernelAdapter::Boolean(from, tool, BooleanOp::Cut));
    }
    return from;
}

Shape Common(const Shape& a, const Shape& b) {
    return Need(KernelAdapter::Boolean(a, b, BooleanOp::Common));
}

Shape Grip(const Vec3& start, const Vec3& axis, const Vec3& outward, double diameter, double length) {
    constexpr int kGrooves = 6;
    const double r = diameter / 2.0;
    auto grip = Turned({{0.0, 0.0},
                        {0.0, 0.60 * r},
                        {0.04 * length, 0.80 * r},
                        {0.16 * length, 0.78 * r},
                        {0.30 * length, r},
                        {0.88 * length, r},
                        {0.96 * length, 0.86 * r},
                        {length, 0.55 * r},
                        {length, 0.0}},
                       start, axis, outward);
    const Vec3 side = Cross(axis, outward);
    std::vector<Shape> grooves;
    for (int i = 0; i < kGrooves; ++i) {
        const double angle = i * 2.0 * std::numbers::pi / kGrooves;
        Vec3 at = Along(start, axis, 0.26 * length);
        at = Along(Along(at, outward, 1.18 * r * std::cos(angle)), side, 1.18 * r * std::sin(angle));
        grooves.push_back(Cylinder(0.62 * r, at, axis, 0.80 * length));
    }
    return Cut(std::move(grip), grooves);
}

core::Node Part(const std::string& name, Shape shape, const core::Color& color) {
    return {"", name, std::move(shape), color, {}};
}

} // namespace instructor::tools
