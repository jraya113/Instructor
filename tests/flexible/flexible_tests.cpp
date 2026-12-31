#include "instructor/flexible/bending.hpp"
#include "instructor/flexible/line.hpp"
#include "instructor/flexible/middle_line.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace instructor::flexible;
using instructor::core::Vec3;
using Outline = std::vector<std::pair<double, double>>;

constexpr double kPi = std::numbers::pi;

double Distance(const Vec3& a, const Vec3& b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

Outline Round(double radius) {
    Outline out;
    for (int i = 0; i < 16; ++i) {
        out.emplace_back(radius * std::cos(i * kPi / 8.0), radius * std::sin(i * kPi / 8.0));
    }
    return out;
}

/// An outline that is pulled along a line. The triangles are long where the line is straight, like those of CAD files.
Mesh Pulled(const Line& line, const Outline& outline, bool closed = false) {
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

/// Inside of the surface. Negative when it is inside out.
double VolumeOf(const Mesh& mesh) {
    double volume = 0.0;
    for (const auto& t : mesh.triangles) {
        const auto& a = mesh.points[t[0]];
        const auto& b = mesh.points[t[1]];
        const auto& c = mesh.points[t[2]];
        volume += (a.x * (b.y * c.z - b.z * c.y) + a.y * (b.z * c.x - b.x * c.z) + a.z * (b.x * c.y - b.y * c.x)) / 6.0;
    }
    return volume;
}

double FarthestFrom(const std::vector<Vec3>& points, const std::vector<Vec3>& line) {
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

void AppendArc(std::vector<Vec3>& out, double x, double y, double radius, double from, double to) {
    for (int i = 0; i <= 12; ++i) {
        const double angle = from + (to - from) * i / 12;
        out.push_back({x + radius * std::cos(angle), y + radius * std::sin(angle), 0});
    }
}

/// Straight, a bend to the left, one to the right, and straight again
std::vector<Vec3> CableWay() {
    std::vector<Vec3> way{{0, 0, 0}};
    AppendArc(way, 100, 30, 30, -kPi / 2, 0);
    AppendArc(way, 160, 80, 30, kPi, kPi / 2);
    way.push_back({260, 110, 0});
    return way;
}

/// Around the y axis, open at the bottom
std::vector<Vec3> WrappedWay(double radius) {
    constexpr double kGap = 0.04;
    std::vector<Vec3> way;
    for (int i = 0; i <= 48; ++i) {
        const double angle = -kPi / 2 + kGap + (2 * kPi - 2 * kGap) * i / 48;
        way.push_back({radius * std::cos(angle), 0, radius * std::sin(angle)});
    }
    return way;
}

std::vector<Vec3> RingWay() { // A rectangle of 160 x 100 with round corners
    std::vector<Vec3> way;
    AppendArc(way, 60, 30, 20, 0, kPi / 2);
    AppendArc(way, -60, 30, 20, kPi / 2, kPi);
    AppendArc(way, -60, -30, 20, kPi, 1.5 * kPi);
    AppendArc(way, 60, -30, 20, 1.5 * kPi, 2 * kPi);
    way.push_back(way.front());
    return way;
}

std::vector<Vec3> CoilWay() {
    std::vector<Vec3> way;
    for (int i = 0; i < 300; ++i) {
        way.push_back({40 * std::cos(i / 20.0), 40 * std::sin(i / 20.0), i / 4.0});
    }
    return way;
}

class CableTest : public testing::TestWithParam<Outline> {};

TEST_P(CableTest, FindsTheLineAndBendsWithoutStretching) {
    const auto way = CableWay();
    const auto mesh = Refined(Pulled(WithFrames(way), GetParam()), 4.0);
    const auto found = FindMiddleLine(mesh, 80);
    ASSERT_TRUE(found) << found.error;
    EXPECT_FALSE(found.value.closed);
    EXPECT_EQ(found.value.points.size(), 81U);
    EXPECT_LT(FarthestFrom(found.value.points, way), 0.1);
    const double length = LengthOf(found.value.points);
    EXPECT_NEAR(length, LengthOf(way), 0.005 * length);

    const BendingMesh cable(mesh, {WithFrames(found.value.points)});
    const auto coil = WithFrames(Evenly(CoilWay(), 80, length));
    for (const double progress : {0.25, 0.5, 0.75, 1.0}) {
        const auto shape = Between(cable.AtRest(), coil, progress);
        EXPECT_NEAR(LengthOf(shape.points), length, 0.001 * length) << progress;
        EXPECT_NEAR(VolumeOf(cable.In({shape})), VolumeOf(mesh), 0.01 * VolumeOf(mesh)) << progress;
    }
    const auto end = Between(cable.AtRest(), coil, 1.0);
    for (std::size_t i = 0; i < end.points.size(); ++i) {
        EXPECT_LT(Distance(end.points[i], coil.points[i]), 1e-6);
    }
}

INSTANTIATE_TEST_SUITE_P(RoundAndFlat, CableTest, testing::Values(Round(4), Outline{{-8, -1.5}, {8, -1.5}, {8, 1.5}, {-8, 1.5}}));

TEST(BendingMeshTest, DoesNotChangeAtRest) {
    const auto rest = WithFrames(Evenly(CableWay(), 60, LengthOf(CableWay())));
    const auto mesh = Refined(Pulled(WithFrames(CableWay()), Round(4)), 6.0);
    const auto same = BendingMesh(mesh, {rest}).In({rest});
    ASSERT_EQ(same.points.size(), mesh.points.size());
    EXPECT_EQ(same.triangles, mesh.triangles);
    for (std::size_t i = 0; i < mesh.points.size(); ++i) {
        ASSERT_LT(Distance(same.points[i], mesh.points[i]), 1e-9);
        ASSERT_LT(Distance(same.normals[i], mesh.normals[i]), 1e-9);
    }
}

TEST(BendingMeshTest, OpensAWrappedSheetToAFlatOne) {
    const Vec3 across{0, 1, 0};
    const auto way = WrappedWay(24);
    const auto mesh = Refined(Pulled(WithFrames(way, {.across = across}), {{-90, -4}, {90, -4}, {90, 4}, {-90, 4}}), 4.0, across);
    const auto found = FindMiddleLine(mesh, 60, across);
    ASSERT_TRUE(found) << found.error;
    EXPECT_FALSE(found.value.closed);
    EXPECT_LT(FarthestFrom(found.value.points, way), 0.3);
    const double length = LengthOf(found.value.points);
    EXPECT_NEAR(length, LengthOf(way), 0.01 * length);

    const BendingMesh sheet(mesh, {WithFrames(found.value.points, {.across = across}), across});
    const auto flat = sheet.In({WithFrames(Evenly({{-length / 2, 0, 60}, {length / 2, 0, 60}}, 60, length), {.across = across})});
    for (const auto& point : flat.points) {
        ASSERT_NEAR(point.z, 60, 4.3); // 8 thick
        ASSERT_LT(std::abs(point.y), 90.001);
    }
}

TEST(BendingMeshTest, SqueezesARingAndKeepsItsVolume) {
    const auto way = RingWay();
    const auto mesh = Refined(Pulled(WithFrames(way, {.closed = true}), {{-2.5, -2}, {2.5, -2}, {2.5, 2}, {-2.5, 2}}, true), 5.0);
    const auto found = FindMiddleLine(mesh, 120);
    ASSERT_TRUE(found) << found.error;
    EXPECT_TRUE(found.value.closed);
    EXPECT_LT(Distance(found.value.points.front(), found.value.points.back()), 1e-9);
    EXPECT_LT(FarthestFrom(found.value.points, way), 0.2);
    EXPECT_NEAR(LengthOf(found.value.points), LengthOf(way), 0.01 * LengthOf(way));

    const BendingMesh ring(mesh, {WithFrames(found.value.points, {.closed = true})});
    const auto higher = ring.In({ring.AtRest(), 1.35});
    double top = -100;
    double bottom = 100;
    for (const auto& point : higher.points) {
        top = std::max(top, point.z);
        bottom = std::min(bottom, point.z);
    }
    EXPECT_NEAR(bottom, -2, 0.01); // It still lies in its groove.
    EXPECT_NEAR(top, -2 + 1.35 * 4, 0.01);
    EXPECT_NEAR(std::abs(VolumeOf(higher)), 1.35 / std::sqrt(1.35) * std::abs(VolumeOf(mesh)), 0.02 * std::abs(VolumeOf(mesh)));
}

TEST(BetweenTest, HoldsTheMiddleOfASheet) {
    const FrameOptions options{.across = Vec3{0, 1, 0}};
    const auto flat = WithFrames(Evenly({{-50, 0, 30}, {50, 0, 30}}, 50, 100), options);
    std::vector<Vec3> arc;
    for (int i = 0; i <= 100; ++i) {
        const double angle = -1.0 + i / 50.0;
        arc.push_back({50 * std::sin(angle), 0, 50 * std::cos(angle) - 40});
    }
    const auto bent = WithFrames(Evenly(arc, 50, 100), options);
    const auto half = Between(flat, bent, 0.5, {.at = 0.5});
    EXPECT_NEAR(half.points[25].x, 0, 0.1);
    EXPECT_NEAR(half.points[25].z, 20, 0.1);
    EXPECT_NEAR(half.points.front().z, half.points.back().z, 0.1); // Both sides go down alike.
    EXPECT_LT(half.points.front().z, 19);
}

TEST(EvenlyTest, GoesOnStraightOrEndsEarlyToKeepTheLength) {
    const std::vector<Vec3> line{{0, 0, 0}, {10, 0, 0}, {10, 0, 0}, {10, 10, 0}};
    const auto longer = Evenly(line, 10, 30);
    ASSERT_EQ(longer.size(), 11U);
    EXPECT_LT(Distance(longer.back(), {10, 20, 0}), 1e-9);
    const auto shorter = Evenly(line, 5, 5);
    ASSERT_EQ(shorter.size(), 6U);
    EXPECT_LT(Distance(shorter.back(), {5, 0, 0}), 1e-9);
    EXPECT_TRUE(Evenly({{1, 1, 1}, {1, 1, 1}}, 10, 30).empty());
    EXPECT_TRUE(Evenly(line, 0, 30).empty());
}

TEST(SmoothTest, GoesThroughThePoints) {
    const std::vector<Vec3> points{{0, 0, 0}, {10, 5, 0}, {20, -5, 3}, {40, 0, 0}};
    EXPECT_LT(FarthestFrom(points, Smooth(points)), 0.02);
    const auto ring = Smooth(points, true);
    EXPECT_LT(FarthestFrom(points, ring), 0.03);
    EXPECT_LT(Distance(ring.front(), ring.back()), 1e-9);
}

TEST(TightestBendTest, GivesTheRadius) {
    EXPECT_NEAR(TightestBend(Evenly(WrappedWay(24), 60, LengthOf(WrappedWay(24)))), 24, 3);
    EXPECT_NEAR(TightestBend(Evenly(CableWay(), 80, LengthOf(CableWay()))), 30, 3);
    EXPECT_TRUE(std::isinf(TightestBend(Evenly({{0, 0, 0}, {9, 0, 0}}, 9, 9))));
}

TEST(FindMiddleLineTest, SaysWhyThereIsNone) {
    const auto rod = [](double x, double length) { return Refined(Pulled(WithFrames({{x, 0, 0}, {x, length, 0}}), Round(5)), 3.0); };
    EXPECT_FALSE(FindMiddleLine({}, 80));
    EXPECT_FALSE(FindMiddleLine(rod(0, 8), 80)); // As long as it is thick
    auto two = rod(0, 100);
    const auto other = rod(50, 100);
    const auto first = static_cast<std::uint32_t>(two.points.size());
    two.points.insert(two.points.end(), other.points.begin(), other.points.end());
    for (const auto& t : other.triangles) {
        two.triangles.push_back({t[0] + first, t[1] + first, t[2] + first});
    }
    const auto found = FindMiddleLine(two, 80);
    ASSERT_FALSE(found);
    EXPECT_NE(found.error.find("several bodies"), std::string::npos) << found.error;
}

} // namespace
