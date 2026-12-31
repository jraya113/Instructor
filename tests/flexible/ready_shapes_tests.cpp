#include "instructor/flexible/ready_shapes.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

using namespace instructor::flexible;
using instructor::core::Vec3;

double Distance(const Vec3& a, const Vec3& b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

constexpr double kLength = 600.0;
constexpr int kPieces = 300;

/// The line of a cable that goes around a corner
Line Bent() {
    return WithFrames(Evenly(Smooth({{10, 0, 0}, {200, 0, 0}, {300, 100, 0}, {300, 400, 0}}), kPieces, kLength));
}

/// The way that the part takes when it gets the shape
std::vector<Vec3> WayOf(const std::vector<Vec3>& shape) {
    return Evenly(Smooth(shape), kPieces, kLength);
}

TEST(ReadyShapesTest, StraightRunsOnFromTheStart) {
    const auto way = WayOf(Straight(Bent()));
    ASSERT_EQ(way.size(), static_cast<std::size_t>(kPieces) + 1);
    EXPECT_NEAR(Distance(way.front(), {10, 0, 0}), 0.0, 1e-6);
    EXPECT_NEAR(Distance(way.front(), way.back()), kLength, 1e-6);
    EXPECT_GT(way.back().x, 0.99 * kLength) << "It keeps the direction of the plug";
}

TEST(ReadyShapesTest, TheFirstEndStaysInPlace) {
    const auto line = Bent();
    const auto way = WayOf(InPlaceUpTo(line, 0.5));
    for (std::size_t i = 0; i <= kPieces / 2; ++i) {
        EXPECT_LT(Distance(way[i], line.points[i]), 2.0) << i;
    }
    const auto onward = Distance(way[kPieces / 2 + 5], way.back());
    EXPECT_NEAR(onward, kLength / 2 - 10, 1.0) << "The rest is straight";
    EXPECT_NEAR(Distance(WayOf(InPlaceUpTo(line, 1.0)).back(), line.points.back()), 0.0, 5.0);
}

/// The least distance between places that are at least half a turn apart along the way
double LeastDistance(const std::vector<Vec3>& way, double halfTurn) {
    const auto apart = static_cast<std::size_t>(halfTurn / kLength * kPieces);
    double least = kLength;
    for (std::size_t i = 0; i < way.size(); ++i) {
        for (std::size_t k = i + apart; k < way.size(); ++k) {
            least = std::min(least, Distance(way[i], way[k]));
        }
    }
    return least;
}

double TightestBendInside(const std::vector<Vec3>& way) {
    return TightestBend({way.begin() + 30, way.end() - 30}); // The curve is less even near its ends.
}

TEST(ReadyShapesTest, RingsLieOnEachOther) {
    const auto way = WayOf(Coiled(Bent(), 30, 6));
    EXPECT_NEAR(TightestBendInside(way), 30.0, 2.5);
    EXPECT_GT(TightestBend(way), 30.0 / 1.5);
    EXPECT_GT(LeastDistance(way, 90), 5.7);
    EXPECT_LT(LeastDistance(way, 90), 6.3);
    EXPECT_NEAR(way.back().z, 6 * kLength / (2 * 3.14159 * 30), 0.5) << "It goes up by one space for each turn";
}

TEST(ReadyShapesTest, LayersOfARollDoNotTouch) {
    const auto line = WithFrames(Bent().points, {.across = Vec3{0, 0, 1}});
    const auto way = WayOf(Rolled(line, 15, 4));
    EXPECT_GT(TightestBendInside(way), 15.0);
    EXPECT_GT(TightestBend(way), 15.0 / 1.5);
    EXPECT_GT(LeastDistance(way, 47), 3.7);
    for (const auto& point : way) {
        EXPECT_NEAR(point.z, 0.0, 1e-6) << "It rolls across the direction that stays straight";
    }
}

TEST(ReadyShapesTest, GivesNothingForSizesThatMakeNoSense) {
    EXPECT_TRUE(Straight({}).empty());
    EXPECT_TRUE(Coiled(Bent(), 0, 5).empty());
    EXPECT_TRUE(Rolled(Bent(), 10, -1).empty());
}

} // namespace
