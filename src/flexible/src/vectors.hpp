#pragma once

#include "instructor/flexible/line.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

// Small calculations with points and rotations, only for this library
namespace instructor::flexible {

using core::Vec3;

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, double by) { return {a.x * by, a.y * by, a.z * by}; }

inline double Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Length(const Vec3& a) { return std::sqrt(Dot(a, a)); }
inline Vec3 Mix(const Vec3& a, const Vec3& b, double share) { return a * (1.0 - share) + b * share; }

/// Length 1. A vector without a direction stays as it is.
inline Vec3 Unit(const Vec3& a) {
    const double length = Length(a);
    return length > 0.0 ? a * (1.0 / length) : a;
}

/// The part of `a` that is at right angles to `direction`, which has length 1. All of it without a direction.
inline Vec3 Beside(const Vec3& a, const std::optional<Vec3>& direction) {
    return direction ? a - *direction * Dot(a, *direction) : a;
}

/// `b` first, and then `a`
inline Rotation operator*(const Rotation& a, const Rotation& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

inline Rotation Back(const Rotation& r) { return {-r.x, -r.y, -r.z, r.w}; }

inline Vec3 Turned(const Rotation& r, const Vec3& v) {
    const Vec3 axis{r.x, r.y, r.z};
    const Vec3 t = Cross(axis, v) * 2.0;
    return v + t * r.w + Cross(axis, t);
}

/// The axis, with the angle as its length. The shorter way round.
inline Vec3 AxisOf(const Rotation& r) {
    const double sign = r.w < 0.0 ? -1.0 : 1.0;
    const Vec3 axis{r.x * sign, r.y * sign, r.z * sign};
    const double sine = Length(axis);
    return sine < 1e-12 ? Vec3{} : axis * (2.0 * std::atan2(sine, sign * r.w) / sine);
}

inline Rotation RotationAbout(const Vec3& axis) {
    const double angle = Length(axis);
    if (angle < 1e-12) {
        return {};
    }
    const Vec3 a = axis * (std::sin(angle / 2.0) / angle);
    return {a.x, a.y, a.z, std::cos(angle / 2.0)};
}

/// Where a point is along a line
struct Place {
    std::size_t piece = 0;
    double share = 0.0; // From 0 at the start of the piece to 1 at its end
};

inline Place NearestPlace(const std::vector<Vec3>& line, const Vec3& point, const std::optional<Vec3>& across) {
    Place best;
    double least = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i + 1 < line.size(); ++i) {
        const Vec3 way = line[i + 1] - line[i];
        const double size = Dot(way, way);
        const double share = size > 0.0 ? std::clamp(Dot(point - line[i], way) / size, 0.0, 1.0) : 0.0;
        const Vec3 off = Beside(point - (line[i] + way * share), across);
        if (const double distance = Dot(off, off); distance < least) {
            least = distance;
            best = {i, share};
        }
    }
    return best;
}

} // namespace instructor::flexible
