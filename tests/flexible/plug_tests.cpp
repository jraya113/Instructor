#include "instructor/flexible/bending.hpp"
#include "instructor/flexible/plug.hpp"
#include "instructor/flexible/suggestion.hpp"
#include "pulled_mesh.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace {

using namespace instructor::test;
using instructor::core::FlexibleKind;
using instructor::core::FlexiblePart;

/// Round, with this radius at each height. Two at the same height make a step.
Mesh Turned(const std::vector<std::pair<double, double>>& heightsAndRadii) {
    std::vector<Vec3> middles;
    for (const auto& [height, radius] : heightsAndRadii) {
        middles.push_back({5, 7, height});
    }
    Line line{middles, std::vector<Rotation>(middles.size(), WithFrames({{0, 0, 0}, {0, 0, 1}}).frames[0])};
    Mesh mesh = Pulled(line, Round(1));
    for (std::size_t i = 0; i < mesh.points.size() - 2; ++i) { // Without the middles of the two ends
        const double radius = heightsAndRadii[i / Round(1).size()].second;
        mesh.points[i].x = 5 + (mesh.points[i].x - 5) * radius;
        mesh.points[i].y = 7 + (mesh.points[i].y - 7) * radius;
    }
    return mesh;
}

/// A wide head from 0 to -4, the neck from 0 to 3, and a tip that gets narrow, up to 13
const Mesh kPlug = Turned({{-4, 10}, {0, 10}, {0, 6}, {3, 6}, {3, 8}, {13, 3}});

double WidestAt(const Mesh& mesh, double from, double to) {
    double most = 0.0;
    for (const auto& p : mesh.points) {
        if (p.z >= from && p.z <= to) {
            most = std::max(most, std::hypot(p.x - 5, p.y - 7));
        }
    }
    return most;
}

struct PlugTest : testing::Test {
    PlugTest() {
        const auto found = SuggestFlexible(kPlug, FlexibleKind::Plug);
        EXPECT_TRUE(found) << found.error;
        part = found.value;
        std::vector<Vec3> points;
        for (const auto& p : part.line) {
            points.push_back({p[0], p[1], p[2]});
        }
        line = WithFrames(points);
        fine = Refined(kPlug, LongestEdgeFor(line));
        radii = RadiiAlong(fine, line);
    }

    /// The plug when it still has this way to go, at the place where it is then
    Mesh At(double ahead) const {
        auto mesh = BendingMesh(fine, {line, {}, part.neck}).In({line, 1.0, WidthsOnTheWay(line, *part.neck, radii, ahead)});
        const Vec3 way = line.points[1];
        const double step = Distance(way, line.points[0]);
        for (auto& p : mesh.points) {
            p.z += (way.z - line.points[0].z) / step * ahead;
        }
        return mesh;
    }

    FlexiblePart part;
    Line line;
    Mesh fine;
    std::vector<double> radii;
};

TEST_F(PlugTest, FindsItsAxisAndItsNeck) {
    ASSERT_TRUE(part.neck);
    EXPECT_NEAR(part.neck->diameter, 12.0, 0.1);
    EXPECT_NEAR(line.points.front().x, 5.0, 1e-6);
    EXPECT_NEAR(line.points.front().y, 7.0, 1e-6);
    EXPECT_NEAR(line.points.front().z, 13.0, 1e-6) << "The tip goes through the hole first";
    EXPECT_NEAR(line.points.back().z, -4.0, 1e-6);
    EXPECT_NEAR(part.neck->from * 17, 10.0, 0.6);
    EXPECT_NEAR(part.neck->to * 17, 13.0, 0.6);
}

TEST_F(PlugTest, IsAsNarrowAsItsNeckInTheHoleAndWideBesideIt) {
    for (const double ahead : {2.0, 4.0, 6.0, 9.0}) {
        EXPECT_LT(WidestAt(At(ahead), 0.5, 2.2), 6.3) << "The hole is from 0 to 3, and the plug is " << ahead << " away";
    }
    EXPECT_NEAR(WidestAt(At(6.0), -20, -6), 10.0, 1e-6) << "The head is still outside";
    EXPECT_NEAR(WidestAt(At(30.0), -100, 100), 10.0, 1e-6);
    const auto half = At(4.0);
    EXPECT_GT(WidestAt(half, 5.0, 20), 4.7) << "Behind the hole, the tip is nearly as wide as before, which is 5 there";
}

TEST_F(PlugTest, HasTheShapeOfTheModelWhenItIsInItsPlace) {
    const auto there = At(0.0);
    for (std::size_t i = 0; i < fine.points.size(); ++i) {
        ASSERT_LT(Distance(there.points[i], fine.points[i]), 1e-6);
    }
    const auto almost = At(0.01);
    for (std::size_t i = 0; i < fine.points.size(); ++i) {
        ASSERT_LT(Distance(almost.points[i], fine.points[i]), 2.6) << "Only what is at the edges of the hole";
    }
}

TEST(SuggestPlugTest, TakesTheAxisThatTheAuthorChose) {
    const auto found = SuggestPlug(kPlug, Vec3{1, 0, 0});
    EXPECT_FALSE(found && found.value.neck->diameter < 13.0) << "Along x, there is no such neck";
    ASSERT_TRUE(SuggestPlug(kPlug, Vec3{0, 0, 1}));
}

TEST(SuggestPlugTest, SaysWhenThereIsNoNeck) {
    const auto cone = SuggestPlug(Turned({{0, 10}, {20, 6}}));
    ASSERT_FALSE(cone);
    EXPECT_NE(cone.error.find("no neck"), std::string::npos);
    EXPECT_FALSE(SuggestPlug({}));
}

} // namespace
