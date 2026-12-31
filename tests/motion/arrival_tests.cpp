#include "instructor/motion/arrival.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace {

using instructor::core::Node;
using instructor::core::Project;
using instructor::core::Shape;
using instructor::core::Vec3;
using instructor::motion::SidesOfArrival;
using instructor::test::Box;
using spark3d::kernel::BooleanOp;
using spark3d::kernel::KernelAdapter;

Shape Without(const Shape& from, const Shape& tool) {
    return KernelAdapter::Boolean(from, tool, BooleanOp::Cut).value;
}

/// One step with the first part, and a second one with all others
Project TwoSteps(std::vector<Node> parts) {
    Project project;
    project.model.roots = std::move(parts);
    AssignIdsFromNames(project.model);
    project.AddStep(0).parts = {project.model.roots[0].id};
    auto& second = project.AddStep(1);
    for (std::size_t i = 1; i < project.model.roots.size(); ++i) {
        second.parts.push_back(project.model.roots[i].id);
    }
    return project;
}

void ExpectSide(const Vec3& side, const Vec3& wanted) {
    EXPECT_NEAR(side.x, wanted.x, 1e-9);
    EXPECT_NEAR(side.y, wanted.y, 1e-9);
    EXPECT_NEAR(side.z, wanted.z, 1e-9);
}

/// A block of 100 mm with a pocket that is open on one side only. A slider is in it.
Project Pocket(const Shape& pocket, const Shape& slider) {
    return TwoSteps({{"", "Block", Without(Box(100, 100, 100), pocket), std::nullopt, {}}, {"", "Slider", slider, std::nullopt, {}}});
}

TEST(Arrival, ComesThroughTheOpenSide) {
    ExpectSide(SidesOfArrival(Pocket(Box(80, 40, 40, {20, 30, 30}), Box(70, 40, 40, {20, 30, 30})), 1).at("Slider"), {1, 0, 0});
    ExpectSide(SidesOfArrival(Pocket(Box(80, 40, 40, {0, 30, 30}), Box(70, 40, 40, {10, 30, 30})), 1).at("Slider"), {-1, 0, 0});
    ExpectSide(SidesOfArrival(Pocket(Box(40, 40, 80, {30, 30, 0}), Box(40, 40, 70, {30, 30, 10})), 1).at("Slider"), {0, 0, -1});
}

TEST(Arrival, AShaftGoesAlongItsHole) {
    const auto hole = KernelAdapter::MakeCylinder(10.0, 100.0, {{50, 0, 50}, {0, 1, 0}}).value;
    const auto shaft = KernelAdapter::MakeCylinder(10.0, 140.0, {{50, -20, 50}, {0, 1, 0}}).value;
    const auto side = SidesOfArrival(Pocket(hole, shaft), 1).at("Slider");
    EXPECT_NEAR(std::abs(side.y), 1.0, 1e-9) << side.x << ' ' << side.y << ' ' << side.z;
}

TEST(Arrival, TheAuthorDecides) {
    auto project = Pocket(Box(80, 40, 40, {20, 30, 30}), Box(70, 40, 40, {20, 30, 30}));
    project.steps[1].arrivals["Slider"] = {0, 0, 5};
    ExpectSide(SidesOfArrival(project, 1).at("Slider"), {0, 0, 1});
    project.steps[1].arrivals["Slider"] = {};
    ExpectSide(SidesOfArrival(project, 1).at("Slider"), {0, 0, 0});
}

TEST(Arrival, APlugComesWithItsNarrowEndFirst) {
    auto project = Pocket(Box(80, 40, 40, {20, 30, 30}), Box(70, 40, 40, {20, 30, 30}));
    auto& plug = project.flexible["Slider"];
    plug.kind = instructor::core::FlexibleKind::Plug;
    plug.line = {{50, 50, 90}, {50, 50, 60}};
    ExpectSide(SidesOfArrival(project, 1).at("Slider"), {0, 0, -1});
    project.steps[1].arrivals["Slider"] = {1, 0, 0};
    ExpectSide(SidesOfArrival(project, 1).at("Slider"), {1, 0, 0});
}

TEST(Arrival, AnAssemblyStaysTogetherAndLaterPartsAreNotInTheWay) {
    auto project = TwoSteps({{"", "Plate", Box(100, 100, 10), std::nullopt, {}},
                             {"", "Unit", {}, std::nullopt, {{"", "Left", Box(10, 10, 40, {10, 45, 10}), std::nullopt, {}},
                                                             {"", "Right", Box(10, 10, 40, {80, 45, 10}), std::nullopt, {}}}},
                             {"", "Lid", Box(100, 100, 5, {0, 0, 50}), std::nullopt, {}}});
    project.steps[1].parts = {"Unit"};
    project.AddStep(2).parts = {"Lid"};
    const auto sides = SidesOfArrival(project, 1);
    ASSERT_EQ(sides.size(), 2U);
    ExpectSide(sides.at("Unit/Left"), {0, 0, 1});
    ExpectSide(sides.at("Unit/Right"), {0, 0, 1});
    EXPECT_TRUE(SidesOfArrival(project, 9).empty());
}

TEST(Arrival, AFixtureIsInTheWayAndDoesNotArrive) {
    auto project = TwoSteps({{"", "Plate", Box(100, 100, 10), std::nullopt, {}},
                             {"", "Unit", {}, std::nullopt, {{"", "Post", Box(10, 10, 40, {45, 45, 10}), std::nullopt, {}},
                                                             {"", "Cover", Box(100, 100, 5, {0, 0, 50}), std::nullopt, {}}}}});
    project.model.fixtures = {"Unit/Cover"};
    const auto sides = SidesOfArrival(project, 1);
    ASSERT_EQ(sides.size(), 1U) << "The step adds the assembly, but not the fixture in it";
    EXPECT_NEAR(sides.at("Unit/Post").z, 0.0, 1e-9) << "The plate is below, and the fixture above";
}

/// A plate, and an assembly with a plug and other parts
Project WithPlugIn(std::vector<Node> others) {
    others.push_back({"", "Plug", Box(10, 10, 30, {45, 45, 60}), std::nullopt, {}});
    auto project = TwoSteps({{"", "Block", Box(100, 100, 60), std::nullopt, {}}, {"", "Unit", {}, std::nullopt, std::move(others)}});
    auto& plug = project.flexible["Unit/Plug"];
    plug.kind = instructor::core::FlexibleKind::Plug;
    plug.line = {{50, 50, 90}, {50, 50, 60}};
    return project;
}

TEST(Arrival, APlugInAnAssemblyOfItsOwnGoesThroughItsHole) {
    const auto project = WithPlugIn({});
    ExpectSide(SidesOfArrival(project, 1).at("Unit/Plug"), {0, 0, -1});
    EXPECT_TRUE(instructor::motion::GoesThroughItsHole(project, 1, "Unit/Plug"));
    EXPECT_FALSE(instructor::motion::GoesThroughItsHole(project, 0, "Unit/Plug")) << "Another step adds it";
}

TEST(Arrival, APlugThatIsMountedAlreadyComesWithItsAssembly) {
    const auto project = WithPlugIn({{"", "Cover", Box(80, 80, 5, {10, 10, 65}), std::nullopt, {}}});
    const auto sides = SidesOfArrival(project, 1);
    ExpectSide(sides.at("Unit/Plug"), {0, 0, 1});
    ExpectSide(sides.at("Unit/Cover"), {0, 0, 1});
    EXPECT_FALSE(instructor::motion::GoesThroughItsHole(project, 1, "Unit/Plug"));
}

TEST(Arrival, ConnectorsComeWithTheirCable) {
    auto project = TwoSteps({{"", "Block", Box(100, 100, 60), std::nullopt, {}},
                             {"", "Cable", Box(80, 5, 5, {10, 10, 60}), std::nullopt, {}},
                             {"", "Connector", Box(10, 10, 10, {90, 5, 60}), std::nullopt, {}}});
    auto& cable = project.flexible["Cable"];
    cable.line = {{10, 12, 62}, {90, 12, 62}};
    cable.carries = {{"Connector", 1.0}};
    project.steps[1].arrivals["Cable"] = {0, -1, 0};
    ExpectSide(SidesOfArrival(project, 1).at("Connector"), {0, -1, 0});
    project.steps[1].arrivals["Connector"] = {1, 0, 0};
    ExpectSide(SidesOfArrival(project, 1).at("Connector"), {1, 0, 0});
}

} // namespace
