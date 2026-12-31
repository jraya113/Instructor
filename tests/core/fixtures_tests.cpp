#include "instructor/core/explode.hpp"
#include "instructor/core/fasteners.hpp"
#include "instructor/core/fixtures.hpp"
#include "instructor/core/project_file.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

namespace {

using namespace instructor::core;
using instructor::test::Box;
using instructor::test::TestFolder;

/// A jig of two parts, and a product of two parts that stands on it
Project OnAJig() {
    Project project;
    project.model.roots = {{"", "Jig", {}, std::nullopt, {{"", "Table", Box(100, 100, 10), std::nullopt, {}},
                                                          {"", "Screw M6 x 20", Box(6, 6, 20, {0, 0, 10}), std::nullopt, {}}}},
                           {"", "Product", {}, std::nullopt, {{"", "Block", Box(40, 40, 20, {30, 30, 10}), std::nullopt, {}},
                                                              {"", "Screw M8 x 20", Box(8, 8, 20, {46, 46, 30}), std::nullopt, {}}}}};
    AssignIdsFromNames(project.model);
    return project;
}

TEST(Fixtures, AnAssemblyIsOneWithAllInIt) {
    auto project = OnAJig();
    EXPECT_EQ(MarkAsFixture(project, "Jig/Table"), 0U);
    EXPECT_FALSE(IsFixture(project.model, "Jig"));
    MarkAsFixture(project, "Jig");
    EXPECT_EQ(project.model.fixtures, (std::set<std::string>{"Jig"})) << "The table is a piece of it now";
    EXPECT_TRUE(IsFixture(project.model, "Jig/Table"));
    EXPECT_FALSE(IsFixture(project.model, "Product/Block"));
    EXPECT_EQ(FixtureNames(project.model), std::vector<std::string>{"Jig"});
    MarkAsFixture(project, "Jig/Table");
    MarkAsFixture(project, "Nothing");
    EXPECT_EQ(project.model.fixtures.size(), 1U);
    UnmarkFixture(project, "Jig/Table");
    EXPECT_TRUE(project.model.fixtures.empty()) << "It is only whole or not at all";
}

TEST(Fixtures, NoStepAddsThem) {
    auto project = OnAJig();
    project.AddStep(0).parts = {"Product/Block"};
    auto& second = project.AddStep(1);
    second.parts = {"Jig/Table", "Jig/Screw M6 x 20", "Product/Screw M8 x 20"};
    second.arrivals = {{"Jig/Table", {0, 0, 1}}};
    EXPECT_TRUE(project.PartsStillMissing(0).contains("Jig/Table"));
    EXPECT_EQ(MarkAsFixture(project, "Jig"), 1U) << "One step had it";
    EXPECT_EQ(project.steps[1].parts, std::vector<std::string>{"Product/Screw M8 x 20"});
    EXPECT_TRUE(project.steps[1].arrivals.empty());
    EXPECT_EQ(project.PartsStillMissing(0), (std::set<std::string>{"Product/Screw M8 x 20"}));
}

TEST(Fixtures, AStepListsItsNewPartsWithoutThem) {
    auto project = OnAJig();
    project.model.roots.push_back({"", "Block", Box(5, 5, 5), std::nullopt, {}});
    AssignIdsFromNames(project.model);
    auto& step = project.AddStep(0);
    step.parts = {"Block", "Product/Block", "Product", "Jig/Table", "Gone"};
    MarkAsFixture(project, "Jig");
    project.steps[0].parts.push_back("Jig/Table"); // As in a damaged file
    EXPECT_EQ(NamesAddedBy(project.model, project.steps[0]), (std::vector<Added>{{"Block", 1}, {"Product", 1}})) << "One block is in the product";
    EXPECT_EQ(PartsAddedBy(project.model, project.steps[0]), (std::set<std::string>{"Block", "Product/Block", "Product/Screw M8 x 20"}));
    project.steps[0].parts = {"Product/Block", "Product/Screw M8 x 20", "Block"};
    EXPECT_EQ(NamesAddedBy(project.model, project.steps[0]), (std::vector<Added>{{"Block", 2}, {"Screw M8 x 20", 1}}));
}

TEST(Fixtures, AreNotAddedWithAnAssemblyAroundThem) {
    auto project = OnAJig();
    auto& product = project.model.roots[1];
    project.AddStep(0);
    auto& step = project.AddStep(1);
    step.parts = {"Product"};
    MarkAsFixture(project, product.children[1].id);
    EXPECT_EQ(step.parts, std::vector<std::string>{"Product"});
    EXPECT_TRUE(AddsPart(project.model, step, "Product/Block"));
    EXPECT_FALSE(AddsPart(project.model, step, "Product/Screw M8 x 20"));
    EXPECT_EQ(project.PartsStillMissing(0), (std::set<std::string>{"Product/Block"}));
    EXPECT_TRUE(FastenersIn(project.model, step).empty()) << "Its screws are not put in";
}

TEST(Fixtures, StayInPlaceWhenThePartsAreApart) {
    auto project = OnAJig();
    EXPECT_NE(FullyExploded(project.model).count("Jig/Screw M6 x 20"), 0U);
    MarkAsFixture(project, "Jig");
    const auto moves = FullyExploded(project.model);
    ASSERT_EQ(moves.size(), 2U) << "Only the product moves";
    EXPECT_GT(moves.at("Product/Block").z, 0.0) << "Out of the jig";
    EXPECT_GT(moves.at("Product/Screw M8 x 20").z, moves.at("Product/Block").z);
    MarkAsFixture(project, "Product");
    EXPECT_TRUE(FullyExploded(project.model).empty());
}

TEST(Fixtures, GetNoStepOfTheirOwn) {
    auto project = OnAJig();
    EXPECT_EQ(PlaceholderSteps(project.model).size(), 2U);
    MarkAsFixture(project, "Jig");
    const auto steps = PlaceholderSteps(project.model);
    ASSERT_EQ(steps.size(), 2U) << "One for each part of the product, because it is the only unit now";
    EXPECT_EQ(steps[0].parts, std::vector<std::string>{"Product/Block"});
}

TEST(Fixtures, AreKeptInTheFile) {
    const TestFolder folder;
    auto project = OnAJig();
    MarkAsFixture(project, "Jig");
    ASSERT_TRUE(SaveProject(project, folder / "jig.winst"));
    const auto loaded = LoadProject(folder / "jig.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.model.fixtures, project.model.fixtures);
}

} // namespace
