#pragma once

// Small helpers for the designs. They throw std::runtime_error, which MakeTool turns into a Result.

#include "instructor/core/model.hpp"

#include "spark3d/kernel/kernel_types.hpp"

#include <initializer_list>
#include <string>
#include <vector>

namespace instructor::tools {

using core::Shape;
using core::Vec3;
using spark3d::kernel::Vec2;

inline constexpr Vec3 kX{1.0, 0.0, 0.0};
inline constexpr Vec3 kY{0.0, 1.0, 0.0};
inline constexpr Vec3 kZ{0.0, 0.0, 1.0};

inline constexpr core::Color kSteel{0.72, 0.74, 0.77};
inline constexpr core::Color kDarkSteel{0.33, 0.35, 0.38};
inline constexpr core::Color kGrip{0.16, 0.18, 0.21};
inline constexpr core::Color kAccent{0.12, 0.44, 0.90}; // The blue of our apps
inline constexpr core::Color kWood{0.80, 0.62, 0.40};

/// The corners of a hexagon with this distance between opposite flats. One corner points along the first axis.
[[nodiscard]] std::vector<Vec2> Hexagon(double acrossFlats);
/// A solid with this cross-section. `x` is where the first axis of the section points.
[[nodiscard]] Shape Prism(const std::vector<Vec2>& section, const Vec3& start, const Vec3& direction, const Vec3& x, double length);
/// A solid around an axis. The first value of each point is the way along the axis, and the second the radius.
[[nodiscard]] Shape Turned(const std::vector<Vec2>& profile, const Vec3& start, const Vec3& axis, const Vec3& outward);
[[nodiscard]] Shape Cylinder(double diameter, const Vec3& start, const Vec3& direction, double length);
[[nodiscard]] Shape Box(const Vec3& corner, const Vec3& size);
[[nodiscard]] Shape Join(const std::vector<Shape>& shapes);
[[nodiscard]] Shape Cut(Shape from, const std::vector<Shape>& tools);
[[nodiscard]] Shape Common(const Shape& a, const Shape& b);
/// A round grip with grooves along it, which begins at `start`.
[[nodiscard]] Shape Grip(const Vec3& start, const Vec3& axis, const Vec3& outward, double diameter, double length);

[[nodiscard]] core::Node Part(const std::string& name, Shape shape, const core::Color& color);

} // namespace instructor::tools
