#include "instructor/flexible/bending.hpp"
#include "instructor/flexible/line.hpp"
#include "instructor/flexible/middle_line.hpp"
#include "instructor/flexible/ready_shapes.hpp"
#include "pulled_mesh.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace instructor::test;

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

TEST(Flexible, AConnectorFollowsTheEndOfItsCable) {
    const Line rest = WithFrames({{0, 0, 0}, {10, 0, 0}, {20, 0, 0}});
    const Line now = WithFrames({{5, 5, 0}, {5, 15, 0}, {5, 25, 0}});
    const auto [turn, shift] = CarriedBy(rest, now, 1.0);
    // A point 3 mm behind the end, and 1 mm beside it. Moved by hand: turn, then shift.
    const auto moved = [&, r = turn, s = shift](const Vec3& p) {
        return Vec3{(1 - 2 * (r.y * r.y + r.z * r.z)) * p.x + 2 * (r.x * r.y - r.z * r.w) * p.y + s.x, 2 * (r.x * r.y + r.z * r.w) * p.x + (1 - 2 * (r.x * r.x + r.z * r.z)) * p.y + s.y, p.z + s.z};
    };
    EXPECT_LT(Distance(moved({23, 1, 0}), {4, 28, 0}), 1e-9);
    const auto same = CarriedBy(rest, rest, 0.3);
    EXPECT_NEAR(same.turn.w, 1.0, 1e-12);
    EXPECT_LT(Distance(same.shift, {}), 1e-9);
}

TEST(Flexible, ARingCanBeWidened) {
    const Line ring = WithFrames(RingWay(), {.closed = true});
    const auto wider = Widened(ring, 1.2);
    EXPECT_EQ(wider.size(), 16U);
    EXPECT_NEAR(LengthOf(Smooth(wider, true)), 1.2 * LengthOf(ring.points), 0.03 * LengthOf(ring.points));
}

} // namespace
