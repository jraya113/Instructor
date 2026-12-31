#pragma once

#include "instructor/flexible/line.hpp"
#include "instructor/flexible/mesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

// Cables, sheets and rings for the tests of flexible parts
namespace instructor::test {

using namespace instructor::flexible;
using core::Vec3;
using Outline = std::vector<std::pair<double, double>>;

inline constexpr double kPi = std::numbers::pi;

inline double Distance(const Vec3& a, const Vec3& b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

inline Outline Round(double radius) {
    Outline out;
    for (int i = 0; i < 16; ++i) {
        out.emplace_back(radius * std::cos(i * kPi / 8.0), radius * std::sin(i * kPi / 8.0));
    }
    return out;
}

/// An outline that is pulled along a line. The triangles are long where the line is straight, like those of CAD files.
inline Mesh Pulled(const Line& line, const Outline& outline, bool closed = false) {
    Mesh mesh;
    const auto count = static_cast<std::uint32_t>(outline.size());
    const auto add = [&mesh](const Vec3& point) {
        mesh.points.push_back(point);
        mesh.normals.push_back({0, 0, 1});
        return static_cast<std::uint32_t>(mesh.points.size() - 1);
    };
    const auto turned = [](const Rotation& r, double y, double z) { // Of (0, y, z)
        return Vec3{2 * (r.x * r.y - r.z * r.w) * y + 2 * (r.x * r.z + r.y * r.w) * z, (1 - 2 * (r.x * r.x + r.z * r.z)) * y + 2 * (r.y * r.z - r.x * r.w) * z,
                    2 * (r.y * r.z + r.x * r.w) * y + (1 - 2 * (r.x * r.x + r.y * r.y)) * z};
    };
    for (std::size_t i = 0; i < line.points.size(); ++i) {
        for (const auto& [y, z] : outline) {
            const auto off = turned(line.frames[i], y, z);
            add({line.points[i].x + off.x, line.points[i].y + off.y, line.points[i].z + off.z});
        }
    }
    const auto rings = static_cast<std::uint32_t>(line.points.size());
    for (std::uint32_t i = 0; i + 1 < rings; ++i) {
        for (std::uint32_t k = 0; k < count; ++k) {
            const std::uint32_t a = i * count + k;
            const std::uint32_t b = i * count + (k + 1) % count;
            mesh.triangles.push_back({a, b + count, a + count});
            mesh.triangles.push_back({a, b, b + count});
        }
    }
    if (!closed) {
        const auto first = add(line.points.front());
        const auto last = add(line.points.back());
        for (std::uint32_t k = 0; k < count; ++k) {
            const std::uint32_t next = (k + 1) % count;
            const std::uint32_t end = (rings - 1) * count;
            mesh.triangles.push_back({first, next, k});
            mesh.triangles.push_back({last, end + k, end + next});
        }
    }
    return mesh;
}

/// A hose along a line, with flat ends
inline Mesh Hose(const Line& line, double outer, double inner) {
    const auto outline = static_cast<std::uint32_t>(Round(1).size());
    Mesh mesh = Pulled(line, Round(outer / 2), true);
    const Mesh hole = Pulled(line, Round(inner / 2), true);
    const auto first = static_cast<std::uint32_t>(mesh.points.size()); // Of the points of the hole
    mesh.points.insert(mesh.points.end(), hole.points.begin(), hole.points.end());
    mesh.normals.insert(mesh.normals.end(), hole.normals.begin(), hole.normals.end());
    for (const auto& t : hole.triangles) {
        mesh.triangles.push_back({first + t[0], first + t[2], first + t[1]});
    }
    const std::uint32_t end = first - outline;
    for (std::uint32_t k = 0; k < outline; ++k) {
        const std::uint32_t next = (k + 1) % outline;
        mesh.triangles.push_back({k, first + k, first + next});
        mesh.triangles.push_back({k, first + next, next});
        mesh.triangles.push_back({end + k, first + end + next, first + end + k});
        mesh.triangles.push_back({end + k, end + next, first + end + next});
    }
    return mesh;
}

/// Inside of the surface. Negative when it is inside out.
inline double VolumeOf(const Mesh& mesh) {
    double volume = 0.0;
    for (const auto& t : mesh.triangles) {
        const auto& a = mesh.points[t[0]];
        const auto& b = mesh.points[t[1]];
        const auto& c = mesh.points[t[2]];
        volume += (a.x * (b.y * c.z - b.z * c.y) + a.y * (b.z * c.x - b.x * c.z) + a.z * (b.x * c.y - b.y * c.x)) / 6.0;
    }
    return volume;
}

inline double FarthestFrom(const std::vector<Vec3>& points, const std::vector<Vec3>& line) {
    const auto fine = Evenly(line, 4000, LengthOf(line));
    double most = 0.0;
    for (const auto& point : points) {
        double least = 1e9;
        for (const auto& other : fine) {
            least = std::min(least, Distance(point, other));
        }
        most = std::max(most, least);
    }
    return most;
}

inline void AppendArc(std::vector<Vec3>& out, double x, double y, double radius, double from, double to) {
    for (int i = 0; i <= 12; ++i) {
        const double angle = from + (to - from) * i / 12;
        out.push_back({x + radius * std::cos(angle), y + radius * std::sin(angle), 0});
    }
}

/// Straight, a bend to the left, one to the right, and straight again
inline std::vector<Vec3> CableWay() {
    std::vector<Vec3> way{{0, 0, 0}};
    AppendArc(way, 100, 30, 30, -kPi / 2, 0);
    AppendArc(way, 160, 80, 30, kPi, kPi / 2);
    way.push_back({260, 110, 0});
    return way;
}

/// Around the y axis, open at the bottom
inline std::vector<Vec3> WrappedWay(double radius) {
    constexpr double kGap = 0.04;
    std::vector<Vec3> way;
    for (int i = 0; i <= 48; ++i) {
        const double angle = -kPi / 2 + kGap + (2 * kPi - 2 * kGap) * i / 48;
        way.push_back({radius * std::cos(angle), 0, radius * std::sin(angle)});
    }
    return way;
}

inline std::vector<Vec3> RingWay() { // A rectangle of 160 x 100 with round corners
    std::vector<Vec3> way;
    AppendArc(way, 60, 30, 20, 0, kPi / 2);
    AppendArc(way, -60, 30, 20, kPi / 2, kPi);
    AppendArc(way, -60, -30, 20, kPi, 1.5 * kPi);
    AppendArc(way, 60, -30, 20, 1.5 * kPi, 2 * kPi);
    way.push_back(way.front());
    return way;
}

inline std::vector<Vec3> CoilWay() {
    std::vector<Vec3> way;
    for (int i = 0; i < 300; ++i) {
        way.push_back({40 * std::cos(i / 20.0), 40 * std::sin(i / 20.0), i / 4.0});
    }
    return way;
}

} // namespace instructor::test
