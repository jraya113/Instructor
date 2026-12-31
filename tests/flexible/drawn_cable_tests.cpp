#include "instructor/flexible/bending.hpp"
#include "instructor/flexible/drawn_cable.hpp"
#include "pulled_mesh.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace {

using namespace instructor::test;
using instructor::core::DrawnCable;
using instructor::core::Project;

const DrawnCable kCable{{{0, 0, 0}, {60, 0, 0}, {100, 40, 0}, {100, 40, 80}}, 6.0};

TEST(DrawnCableTest, TheTubeIsClosedAndAsThickAsItShouldBe) {
    const auto way = Evenly(WayOf(kCable), 200, LengthOf(WayOf(kCable)));
    const auto tube = TubeAlong(way, 6.0);
    ASSERT_EQ(tube.normals.size(), tube.points.size());
    const double round = kPi * 9.0 * LengthOf(way);
    EXPECT_GT(VolumeOf(tube), 0.95 * round) << "Also not inside out";
    EXPECT_LT(VolumeOf(tube), round);
    EXPECT_LT(FarthestFrom(tube.points, way), 3.02);
    for (const auto& t : tube.triangles) { // The normals point to the same side as the triangles.
        const auto& a = tube.points[t[0]];
        const auto& b = tube.points[t[1]];
        const auto& c = tube.points[t[2]];
        const Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z};
        const Vec3 v{c.x - a.x, c.y - a.y, c.z - a.z};
        const auto& n = tube.normals[t[0]];
        EXPECT_GT((u.y * v.z - u.z * v.y) * n.x + (u.z * v.x - u.x * v.z) * n.y + (u.x * v.y - u.y * v.x) * n.z, 0.0);
    }
    EXPECT_TRUE(TubeAlong({{1, 2, 3}}, 6.0).points.empty());
}

TEST(DrawnCableTest, BecomesAPartThatCanBend) {
    Project project;
    project.AddStep(0);
    const auto added = AddCable(project, "Cable 1", {0.1, 0.2, 0.3}, kCable);
    ASSERT_TRUE(added) << added.error;
    const auto& id = added.value;
    const auto* node = FindNode(project.model, id);
    ASSERT_NE(node, nullptr);
    EXPECT_FALSE(node->shape.IsNull());
    EXPECT_EQ(node->name, "Cable 1");
    EXPECT_EQ(DrawnCablesIn(project), std::vector{id});
    auto& part = project.flexible.at(id);
    EXPECT_EQ(part.line.size(), 41U);
    EXPECT_EQ(part.line.front(), kCable.route.front());
    EXPECT_NEAR(part.line.back()[2], 80.0, 1e-6);
    part.smallestRadius = 20.0;

    auto longer = kCable;
    longer.route.push_back({100, 40, 500});
    EXPECT_EQ(ChangeCable(project, id, longer), "");
    EXPECT_EQ(project.flexible.at(id).drawn, longer);
    EXPECT_GT(project.flexible.at(id).line.size(), 41U) << "A long cable needs more pieces";
    EXPECT_DOUBLE_EQ(project.flexible.at(id).smallestRadius, 20.0) << "It is still the same cable";
}

TEST(DrawnCableTest, NeedsTwoDifferentPoints) {
    Project project;
    EXPECT_FALSE(AddCable(project, "Cable", {}, {{{1, 1, 1}, {1, 1, 1}}, 6.0}));
    EXPECT_FALSE(AddCable(project, "Cable", {}, {{{1, 1, 1}, {9, 1, 1}}, 0.0}));
    EXPECT_TRUE(project.model.roots.empty());
    const auto id = AddCable(project, "Cable", {}, kCable).value;
    EXPECT_NE(ChangeCable(project, id, {{{1, 1, 1}, {1, 1, 1}, {1, 1, 1}}, 6.0}), "");
    EXPECT_EQ(project.flexible.at(id).drawn, kCable) << "As before";
    auto twice = kCable;
    twice.route.insert(twice.route.begin(), twice.route.front());
    EXPECT_EQ(ChangeCable(project, id, twice), "") << "A double click does no harm";
}

TEST(DrawnCableTest, LeavesNothingBehind) {
    Project project;
    project.model.roots = {{"Plate", "Plate", {}, std::nullopt, {}}};
    project.flexible["Plate"].line = {{0, 0, 0}, {1, 0, 0}};
    const auto id = AddCable(project, "Cable", {}, kCable).value;
    auto& step = project.AddStep(0);
    step.parts = {"Plate", id};
    step.arrivals[id] = {0, 0, 1};
    step.shapes[id] = {{.installed = true}};
    RemoveCable(project, "Plate");
    EXPECT_EQ(project.model.roots.size(), 2U) << "Only cables that were drawn";
    RemoveCable(project, id);
    EXPECT_EQ(project.model.roots.size(), 1U);
    EXPECT_EQ(step.parts, std::vector<std::string>{"Plate"});
    EXPECT_TRUE(step.arrivals.empty());
    EXPECT_TRUE(step.shapes.empty());
    EXPECT_EQ(project.flexible.size(), 1U);
}

} // namespace
