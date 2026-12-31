#include "instructor/core/model_changes.hpp"

#include "instructor/core/fixtures.hpp"
#include "instructor/core/project_file.hpp"
#include "spark3d/kernel/shape_placement.hpp"
#include "test_files.hpp"

namespace {

using namespace instructor::core;
using instructor::test::AsMesh;
using instructor::test::Box;
using instructor::test::TestFolder;
using Names = std::vector<std::string>;

Model With(const std::vector<Node>& parts) {
    Model model;
    model.roots = parts;
    AssignIdsFromNames(model);
    return model;
}

Node Part(const std::string& name, const Shape& shape) {
    return {"", name, shape, std::nullopt, {}};
}

Shape Cut(const Shape& from, const Shape& what) {
    const auto cut = spark3d::kernel::KernelAdapter::Boolean(from, what, spark3d::kernel::BooleanOp::Cut);
    EXPECT_TRUE(cut) << cut.error;
    return cut.value;
}

/// A plate with a square hole that begins at `x`
Shape Plate(double x) {
    return Cut(Box(50, 50, 5), Box(5, 5, 5, {x, 10, 0}));
}

ModelChanges Between(const Shape& before, const Shape& now) {
    return CompareModels(With({Part("Plate", before)}), With({Part("Plate", now)}));
}

TEST(ModelChanges, NothingChangesBySavingAndReading) {
    const TestFolder folder;
    Project project;
    project.model = With({Part("Plate", Plate(10)), Part("Net", AsMesh(Box(10, 20, 30)))});
    ASSERT_TRUE(SaveProject(project, folder / "a.winst"));
    const auto loaded = LoadProject(folder / "a.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_FALSE(CompareModels(loaded.value.model, project.model).Any());
}

TEST(ModelChanges, AShapeMadeInAnotherWayIsTheSame) {
    const auto whole = Box(50, 50, 5);
    EXPECT_FALSE(Between(whole, Cut(Box(60, 50, 5), Box(10, 50, 5, {50, 0, 0}))).Any());
}

TEST(ModelChanges, FindsNewRemovedAndChangedParts) {
    const auto before = With({Part("Plate", Box(50, 50, 5)), Part("Post", Box(5, 5, 30)), Part("Lid", Box(9, 9, 1))});
    const auto now = With({Part("Plate", Box(50, 50, 6)), Part("Post", Box(5, 5, 30, {1, 0, 0})), Part("Knob", Box(3, 3, 3))});
    const auto changes = CompareModels(before, now);
    EXPECT_EQ(changes.added, Names{"Knob"});
    EXPECT_EQ(changes.removed, Names{"Lid"});
    EXPECT_EQ(changes.reshaped, Names{"Plate"});
    EXPECT_EQ(changes.moved, Names{"Post"});
}

TEST(ModelChanges, AHoleInAnotherPlaceIsAnotherShape) {
    const auto changes = Between(Plate(10), Plate(12));
    EXPECT_EQ(changes.reshaped, Names{"Plate"}) << "With the same volume and surface";
    EXPECT_TRUE(changes.moved.empty());
}

TEST(ModelChanges, ATurnedPartIsInAnotherPlace) {
    const auto bar = Box(50, 20, 5);
    const auto turned = spark3d::kernel::RotateShape(bar, {{25, 10, 2.5}, {0, 0, 1}}, 30); // Around its own middle
    ASSERT_TRUE(turned) << turned.error;
    const auto changes = Between(bar, turned.value);
    EXPECT_EQ(changes.moved, Names{"Plate"});
    EXPECT_TRUE(changes.reshaped.empty());
}

TEST(ModelChanges, ComparesMeshes) {
    EXPECT_FALSE(Between(AsMesh(Box(10, 20, 30)), AsMesh(Box(10, 20, 30))).Any());
    EXPECT_EQ(Between(AsMesh(Box(10, 20, 30)), AsMesh(Box(10, 20, 30, {0, 0, 4}))).moved, Names{"Plate"});
    EXPECT_EQ(Between(AsMesh(Box(10, 20, 30)), AsMesh(Box(10, 20, 31))).reshaped, Names{"Plate"});
}

TEST(ModelChanges, AnotherNameOrColorIsNone) {
    auto now = With({Part("Plate", Box(50, 50, 5))});
    const auto before = now;
    now.roots[0].name = "Base plate";
    now.roots[0].color = Color{1.0, 0.0, 0.0};
    EXPECT_FALSE(CompareModels(before, now).Any());
}

/// Two parts, a step for each, and a cable that the author drew
Project WithCable() {
    Project project;
    project.model = With({Part("Plate", Box(50, 50, 5)), Part("Jig", Box(5, 5, 30))});
    project.model.roots.push_back({"cable-1", "Cable", Box(1, 1, 90), std::nullopt, {}});
    project.flexible["cable-1"].drawn = DrawnCable{{{0, 0, 0}, {0, 0, 90}}, 1.0};
    project.AddStep(0).parts = {"Plate"};
    project.AddStep(1).parts = {"cable-1"};
    MarkAsFixture(project, "Jig");
    return project;
}

TEST(ModelChanges, DrawnCablesAreNotOfTheFile) {
    const auto project = WithCable();
    const auto copy = CopyForComparing(project);
    ASSERT_TRUE(copy);
    EXPECT_EQ(PartsOf(*copy).size(), 2U);
    EXPECT_FALSE(CompareModels(*copy, With({Part("Plate", Box(50, 50, 5)), Part("Jig", Box(5, 5, 30))})).Any());
}

TEST(ModelChanges, TakingOverKeepsTheWorkOfTheAuthor) {
    auto project = WithCable();
    const auto steps = project.steps.size();
    TakeOverModel(project, With({Part("Jig", Box(5, 5, 40)), Part("Knob", Box(3, 3, 3))}));
    EXPECT_EQ(PartsOf(project.model).size(), 3U);
    EXPECT_NE(FindNode(project.model, "cable-1"), nullptr);
    EXPECT_EQ(FindNode(project.model, "Plate"), nullptr);
    EXPECT_TRUE(IsFixture(project.model, "Jig"));
    ASSERT_EQ(project.steps.size(), steps);
    EXPECT_EQ(project.steps[0].parts, Names{"Plate"}) << "It can come back with another version";

    TakeOverModel(project, With({Part("Plate", Box(50, 50, 5))}));
    EXPECT_TRUE(project.model.fixtures.empty()) << "The jig is gone";
}

TEST(ModelChanges, ANameThatTheAuthorChoseStays) {
    const TestFolder folder;
    Project project;
    project.model = With({Part("Plate", Box(50, 50, 5)), Part("Jig", Box(5, 5, 30))});
    project.AddStep(0).parts = {"Plate"};
    ASSERT_TRUE(Rename(project.model, "Plate", "Base plate"));
    EXPECT_FALSE(Rename(project.model, "Plate", "")) << "A part needs a name";
    EXPECT_FALSE(Rename(project.model, "Gone", "Name"));
    EXPECT_EQ(project.steps[0].parts, Names{"Plate"}) << "The steps know the part by its ID";
    ASSERT_TRUE(SaveProject(project, folder / "a.winst"));
    auto loaded = LoadProject(folder / "a.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    ASSERT_NE(FindNode(loaded.value.model, "Plate"), nullptr);
    EXPECT_EQ(FindNode(loaded.value.model, "Plate")->name, "Base plate");

    TakeOverModel(loaded.value, With({Part("Plate", Box(50, 50, 6)), Part("Jig", Box(5, 5, 30))}));
    EXPECT_EQ(FindNode(loaded.value.model, "Plate")->name, "Base plate") << "Also with a new version of the model";
    EXPECT_EQ(FindNode(loaded.value.model, "Jig")->name, "Jig");
}

TEST(ModelChanges, AMirroredPartHasTheSameShape) {
    const auto plate = Plate(10);
    const auto mirrored = spark3d::kernel::KernelAdapter::MirrorShape(plate, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}});
    ASSERT_TRUE(mirrored) << mirrored.error;
    EXPECT_TRUE(HaveSameShape(plate, mirrored.value));
    EXPECT_FALSE(HaveSameShape(plate, Plate(12)));
}

} // namespace
