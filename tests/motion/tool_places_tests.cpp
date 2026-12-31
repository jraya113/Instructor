#include "instructor/motion/tool_places.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/shape_placement.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace {

using instructor::core::Project;
using instructor::core::Shape;
using instructor::core::Vec3;
using instructor::motion::HexagonsIn;
using instructor::motion::ToolsAtWork;
using spark3d::kernel::BooleanOp;
using spark3d::kernel::KernelAdapter;
using spark3d::kernel::Vec2;

Shape HexPrism(double flats, double bottom, double height) {
    std::vector<Vec2> corners;
    for (int i = 0; i < 6; ++i) {
        const double angle = i * std::numbers::pi / 3.0;
        corners.push_back({flats / std::numbers::sqrt3 * std::cos(angle), flats / std::numbers::sqrt3 * std::sin(angle)});
    }
    const auto face = KernelAdapter::MakePolygonFace(corners, {{0, 0, bottom}, {0, 0, 1}, {1, 0, 0}});
    return KernelAdapter::Extrude(face.value, {0, 0, 1}, height).value;
}

Shape Cylinder(double diameter, double bottom, double height) {
    return KernelAdapter::MakeCylinder(diameter / 2.0, height, {{0, 0, bottom}, {0, 0, 1}}).value;
}

Shape Combined(const Shape& a, const Shape& b, BooleanOp how) {
    return KernelAdapter::Boolean(a, b, how).value;
}

/// M6 x 20 with its head from 0 to 6 and a recess for a 5 mm key
Shape SocketScrew() {
    return Combined(Combined(Cylinder(10, 0, 6), Cylinder(6, -20, 20), BooleanOp::Fuse), HexPrism(5, 3, 4), BooleanOp::Cut);
}

/// M6 x 20 with a head for a 10 mm wrench from 0 to 4
Shape HexScrew() {
    return Combined(HexPrism(10, 0, 4), Cylinder(6, -20, 20), BooleanOp::Fuse);
}

Shape Nut() {
    return Combined(HexPrism(10, 0, 5), Cylinder(6, -1, 7), BooleanOp::Cut);
}

Project WithTool(const Shape& part, const std::string& tool, const std::string& size) {
    Project project;
    project.model.roots = {{"", "Fastener", part, std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    auto& step = project.AddStep(0);
    step.parts = {"Fastener"};
    step.tools = {{tool, size, 1, {}}};
    return project;
}

/// How much of the space is taken by both the tool and the part
double Shared(const instructor::core::Model& tool, const Shape& part) {
    double volume = 0.0;
    for (const auto* piece : PartsOf(tool)) {
        const auto both = KernelAdapter::Boolean(piece->shape, part, BooleanOp::Common);
        const auto found = both ? KernelAdapter::ComputeVolume(both.value) : spark3d::kernel::Result<double>{};
        volume += found ? found.value : 0.0;
    }
    return volume;
}

TEST(ToolPlaces, FindsTheRecessOfAScrew) {
    const auto found = HexagonsIn(SocketScrew());
    ASSERT_EQ(found.size(), 1U);
    EXPECT_TRUE(found[0].isRecess);
    EXPECT_NEAR(found[0].flats, 5.0, 1e-6);
    EXPECT_NEAR(found[0].start.z, 3.0, 1e-6);
    EXPECT_NEAR(found[0].out.z, 1.0, 1e-9);
}

TEST(ToolPlaces, FindsTheHeadOfAScrewThatPointsAnywhere) {
    const auto turned = spark3d::kernel::RotateShape(HexScrew(), {{3, 4, 5}, {0, 1, 0}}, 90.0);
    ASSERT_TRUE(turned) << turned.error;
    const auto found = HexagonsIn(turned.value);
    ASSERT_EQ(found.size(), 1U);
    EXPECT_FALSE(found[0].isRecess);
    EXPECT_FALSE(found[0].isOpenOnBothSides);
    EXPECT_NEAR(found[0].flats, 10.0, 1e-6);
    EXPECT_NEAR(found[0].out.x, 1.0, 1e-6);
}

TEST(ToolPlaces, ABoxAndARoundPartHaveNoHexagon) {
    EXPECT_TRUE(HexagonsIn(KernelAdapter::MakeBox(10, 10, 10, {0, 0, 0}).value).empty());
    EXPECT_TRUE(HexagonsIn(Cylinder(10, 0, 10)).empty());
}

TEST(ToolPlaces, ToolsHoldThePartWithoutCuttingIntoIt) {
    struct Case {
        Shape part;
        const char* tool;
        const char* size;
    };
    for (const auto& [part, tool, size] : {Case{SocketScrew(), "Hex key", "5 mm"}, {SocketScrew(), "Hex bit", "5 mm"}, {HexScrew(), "Socket, 1/4 inch drive", "10 mm"},
                                           {HexScrew(), "Combination wrench", "10 mm"}, {Nut(), "Deep socket", "10 mm"}}) {
        const auto found = ToolsAtWork(WithTool(part, tool, size), 0);
        ASSERT_EQ(found.size(), 1U) << tool;
        EXPECT_EQ(found[0].part, "Fastener");
        EXPECT_NEAR(found[0].side.z, 1.0, 1e-9) << tool;
        EXPECT_LT(Shared(found[0].model, part), 0.05) << tool;
    }
}

TEST(ToolPlaces, ANutIsTurnedFromWhereItComes) {
    auto project = WithTool(Nut(), "Socket", "10 mm");
    project.steps[0].arrivals["Fastener"] = {0, 0, -1};
    const auto found = ToolsAtWork(project, 0);
    ASSERT_EQ(found.size(), 1U);
    EXPECT_NEAR(found[0].side.z, -1.0, 1e-9);
    EXPECT_LT(Shared(found[0].model, project.model.roots[0].shape), 0.05);
}

TEST(ToolPlaces, OnlyToolsThatFit) {
    EXPECT_TRUE(ToolsAtWork(WithTool(SocketScrew(), "Hex key", "6 mm"), 0).empty());
    EXPECT_TRUE(ToolsAtWork(WithTool(SocketScrew(), "Socket", "5 mm"), 0).empty()) << "Its head is round";
    EXPECT_TRUE(ToolsAtWork(WithTool(SocketScrew(), "Hammer", "300 g"), 0).empty());
    EXPECT_TRUE(ToolsAtWork(WithTool(SocketScrew(), "Hex key", "5 mm"), 7).empty());
}

} // namespace
