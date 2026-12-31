#include "instructor/core/project_file.hpp"
#include "instructor/core/step_sight.hpp"
#include "spark3d/package/package.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

namespace {

using namespace instructor::core;
using instructor::test::Box;
using instructor::test::TestFolder;
using Ids = std::set<std::string>;

/// A gearbox: a housing of two halves, a gear in it that the first step adds, and a cover that the second one adds
Project Gearbox() {
    Project project;
    project.model.roots = {{"", "Housing", {}, std::nullopt, {{"", "Lower half", Box(100, 100, 40), std::nullopt, {}},
                                                              {"", "Upper half", Box(100, 100, 40, {0, 0, 40}), std::nullopt, {}}}},
                           {"", "Gear", Box(30, 30, 10, {35, 35, 35}), std::nullopt, {}},
                           {"", "Cover", Box(100, 100, 5, {0, 0, 80}), std::nullopt, {}},
                           {"", "Screw", Box(5, 5, 20, {5, 5, 70}), std::nullopt, {}},
                           {"", "Screw", Box(5, 5, 20, {90, 90, 70}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    project.AddStep(0).parts = {"Gear"};
    project.AddStep(1).parts = {"Cover"};
    return project;
}

TEST(StepSight, IsOnlyForOneStep) {
    auto project = Gearbox();
    SetSight(project.model, project.steps[0], "Housing", Sight::SeeThrough);
    SetSight(project.model, project.steps[1], "Screw", Sight::Hidden);
    EXPECT_EQ(SightIn(project, 0).seeThrough, (Ids{"Housing/Lower half", "Housing/Upper half"}));
    EXPECT_TRUE(SightIn(project, 0).hidden.empty());
    EXPECT_TRUE(SightIn(project, 1).seeThrough.empty());
    EXPECT_EQ(SightIn(project, 1).hidden, Ids{"Screw"}) << "The other screw is a part of its own";
    EXPECT_TRUE(SightIn(project, 2).hidden.empty()) << "There is no such step";
}

TEST(StepSight, NeverHidesWhatTheStepAdds) {
    auto project = Gearbox();
    project.steps[0].parts = {"Housing/Upper half"};
    SetSight(project.model, project.steps[0], "Housing", Sight::Hidden);
    EXPECT_EQ(SightIn(project, 0).hidden, Ids{"Housing/Lower half"});
    SetSight(project.model, project.steps[0], "Housing", Sight::SeeThrough);
    EXPECT_EQ(SightIn(project, 0).seeThrough.size(), 2U) << "But the operator can look through it";
}

TEST(StepSight, LeavesOutWhatIsNotThereYet) {
    auto project = Gearbox();
    SetSight(project.model, project.steps[0], "Cover", Sight::Hidden);
    EXPECT_TRUE(SightIn(project, 0).hidden.empty());
    EXPECT_EQ(HiddenText(project, 0), "") << "It would say that the cover is in place";
}

TEST(StepSight, APartHasOneChoice) {
    auto project = Gearbox();
    auto& step = project.steps[0];
    SetSight(project.model, step, "Housing/Lower half", Sight::Hidden);
    SetSight(project.model, step, "Housing", Sight::SeeThrough);
    EXPECT_TRUE(step.hidden.empty()) << "The choice for the whole housing replaces that for one half";
    EXPECT_EQ(SightOf(step, "Housing/Lower half"), Sight::SeeThrough);
    SetSight(project.model, step, "Housing/Lower half", Sight::Normal);
    EXPECT_EQ(step.seeThrough, Ids{"Housing/Upper half"}) << "The other half keeps it";
    EXPECT_EQ(SightOf(step, "Housing"), Sight::Normal);
    SetSight(project.model, step, "Housing/Upper half", Sight::Hidden);
    EXPECT_EQ(step.hidden, Ids{"Housing/Upper half"});
    EXPECT_TRUE(step.seeThrough.empty());
    SetSight(project.model, step, "Nothing", Sight::Hidden);
    EXPECT_EQ(step.hidden.size(), 1U);
}

TEST(StepSight, TellsWhatIsStillInPlace) {
    auto project = Gearbox();
    auto& step = project.steps[1];
    EXPECT_EQ(HiddenText(project, 1), "");
    for (const auto* id : {"Housing/Lower half", "Housing/Upper half", "Screw", "Screw#2"}) {
        SetSight(project.model, step, id, Sight::Hidden);
    }
    EXPECT_EQ(HiddenText(project, 1), "In place, but not shown in this step: Housing, 2 x Screw");
    SetSight(project.model, step, "Housing/Lower half", Sight::SeeThrough);
    EXPECT_EQ(HiddenText(project, 1), "In place, but not shown in this step: Upper half, 2 x Screw");
}

TEST(StepSight, IsSavedAndNeededOnlyWhenItIsUsed) {
    const TestFolder folder;
    auto project = Gearbox();
    const auto textOf = [&](const char* name) {
        const auto file = folder / name;
        EXPECT_TRUE(SaveProject(project, file));
        const auto loaded = LoadProject(file);
        EXPECT_TRUE(loaded) << loaded.error;
        EXPECT_EQ(loaded.value.steps, project.steps);
        return nlohmann::json::parse(spark3d::package::Reader::OpenFile(file, nullptr)->Read("project.json").value());
    };
    EXPECT_EQ(textOf("plain.winst")["version"], 1);
    SetSight(project.model, project.steps[0], "Housing", Sight::SeeThrough);
    EXPECT_EQ(textOf("through.winst")["needs"], nlohmann::json({"see-through"}));
    SetSight(project.model, project.steps[0], "Housing", Sight::Hidden);
    EXPECT_EQ(textOf("hidden.winst")["needs"], nlohmann::json({"hidden-in-step"}));
}

} // namespace
