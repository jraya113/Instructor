#include "instructor/flexible/suggestion.hpp"
#include "pulled_mesh.hpp"

#include <gtest/gtest.h>

#include <utility>
#include <vector>

namespace {

using namespace instructor::test;
using instructor::core::FlexibleKind;
using instructor::core::FlexiblePart;
using instructor::core::Point;

double LengthOfLine(const FlexiblePart& part) {
    std::vector<Vec3> points;
    for (const auto& p : part.line) {
        points.push_back({p[0], p[1], p[2]});
    }
    return LengthOf(points);
}

Mesh Sheet(const std::vector<Vec3>& way) {
    return Pulled(WithFrames(way, {.across = Vec3{0, 1, 0}}), {{-90, -4}, {90, -4}, {90, 4}, {-90, 4}});
}

TEST(SuggestFlexibleTest, TakesALongPartForACable) {
    const auto mesh = Pulled(WithFrames(CableWay()), Round(4));
    const auto part = SuggestFlexible(mesh);
    ASSERT_TRUE(part) << part.error;
    EXPECT_EQ(part.value.kind, FlexibleKind::Cable);
    EXPECT_FALSE(part.value.closed);
    EXPECT_NEAR(LengthOfLine(part.value), LengthOf(CableWay()), 3.0);
    EXPECT_NEAR(ThicknessOf(mesh, part.value), 8.0, 0.3);
}

TEST(SuggestFlexibleTest, FindsTheLineInTheHoleOfAHose) {
    for (const auto& [outer, inner] : {std::pair{8.0, 6.0}, std::pair{30.0, 26.0}, std::pair{20.0, 10.0}}) {
        const auto mesh = Hose(WithFrames(CableWay()), outer, inner);
        const double wall = kPi * (outer * outer - inner * inner) / 4 * LengthOf(CableWay());
        EXPECT_NEAR(VolumeOf(mesh), wall, 0.05 * wall) << "The mesh of the test is closed";
        const auto part = SuggestFlexible(mesh);
        ASSERT_TRUE(part) << part.error;
        EXPECT_EQ(part.value.kind, FlexibleKind::Cable) << "And not a sheet, though its wall is thin";
        EXPECT_FALSE(part.value.closed);
        EXPECT_NEAR(LengthOfLine(part.value), LengthOf(CableWay()), 1.0);
        EXPECT_NEAR(ThicknessOf(mesh, part.value), outer, 0.03 * outer);
        std::vector<Vec3> line;
        for (const auto& p : part.value.line) {
            line.push_back({p[0], p[1], p[2]});
        }
        EXPECT_LT(FarthestFrom(line, CableWay()), 0.1);
    }
}

TEST(SuggestFlexibleTest, TakesARingForASeal) {
    const auto mesh = Pulled(WithFrames(RingWay(), {.closed = true}), {{-2.5, -2}, {2.5, -2}, {2.5, 2}, {-2.5, 2}}, true);
    const auto part = SuggestFlexible(mesh);
    ASSERT_TRUE(part) << part.error;
    EXPECT_EQ(part.value.kind, FlexibleKind::Seal);
    EXPECT_TRUE(part.value.closed);
    ASSERT_TRUE(part.value.up);
    EXPECT_NEAR((*part.value.up)[2], 1.0, 1e-3);
}

TEST(SuggestFlexibleTest, FindsHowAWrappedSheetWasBent) {
    const auto mesh = Sheet(WrappedWay(24));
    const auto part = SuggestFlexible(mesh);
    ASSERT_TRUE(part) << part.error;
    EXPECT_EQ(part.value.kind, FlexibleKind::Sheet);
    EXPECT_EQ(part.value.across, (Point{0, 1, 0}));
    EXPECT_NEAR(LengthOfLine(part.value), LengthOf(WrappedWay(24)), 3.0);
    EXPECT_NEAR(ThicknessOf(mesh, part.value), 8.0, 1.0);
}

TEST(SuggestFlexibleTest, BendsAFlatSheetAlongItsLongerSide) {
    const auto part = SuggestFlexible(Sheet({{0, 0, 0}, {300, 0, 0}}));
    ASSERT_TRUE(part) << part.error;
    EXPECT_EQ(part.value.kind, FlexibleKind::Sheet);
    EXPECT_EQ(part.value.across, (Point{0, 1, 0}));
    EXPECT_NEAR(LengthOfLine(part.value), 300, 2.0);
    const auto other = SuggestFlexible(Sheet({{0, 0, 0}, {300, 0, 0}}), FlexibleKind::Sheet, Vec3{1, 0, 0});
    ASSERT_TRUE(other) << other.error;
    EXPECT_NEAR(LengthOfLine(other.value), 180, 2.0) << "The author chose the other direction";
}

TEST(SuggestFlexibleTest, SaysWhyAPartCannotBend) {
    EXPECT_FALSE(SuggestFlexible({}));
    const auto block = SuggestFlexible(Pulled(WithFrames({{0, 0, 0}, {20, 0, 0}}), {{-10, -10}, {10, -10}, {10, 10}, {-10, 10}}));
    EXPECT_FALSE(block);
    EXPECT_FALSE(block.error.empty());
}

} // namespace
