#include "instructor/core/project_file.hpp"
#include "spark3d/package/package.hpp"
#include "test_files.hpp"

#include <gtest/gtest.h>

namespace {

using instructor::core::Phase;
using instructor::core::Project;
using instructor::test::TestFolder;

Project FourSteps() {
    Project project;
    for (const char* title : {"A", "B", "C", "D"}) {
        project.AddStep(project.steps.size()).title = title;
    }
    return project;
}

/// The titles, with the names of the phases before their steps, such as "A frame:BC motor:D"
std::string Plan(const Project& project) {
    std::string plan;
    std::string last;
    for (const auto& step : project.steps) {
        const auto* phase = project.PhaseOf(step);
        if (step.phase != last) {
            plan += (plan.empty() ? "" : " ") + (phase ? phase->name : std::string("none")) + ":";
        }
        last = step.phase;
        plan += step.title;
    }
    return plan;
}

TEST(Phases, GoOnUntilTheNextOne) {
    auto project = FourSteps();
    const auto frame = project.StartPhase(1, "frame");
    EXPECT_EQ(Plan(project), "A frame:BCD");
    const auto motor = project.StartPhase(3, "motor");
    EXPECT_EQ(Plan(project), "A frame:BC motor:D");
    project.StartPhase(2, "wheels");
    EXPECT_EQ(Plan(project), "A frame:B wheels:C motor:D");
    EXPECT_NE(frame, motor);
    project.StartPhase(9, "later");
    EXPECT_EQ(project.phases.back().name, "later") << "It has no steps yet";
    EXPECT_EQ(project.phases.size(), 4U);
}

TEST(Phases, AStepJoinsThePhaseItIsMovedInto) {
    auto project = FourSteps();
    const auto frame = project.StartPhase(1, "frame");
    const auto motor = project.StartPhase(3, "motor");
    project.MoveStep(1, 2);
    EXPECT_EQ(Plan(project), "A frame:CB motor:D");
    project.MoveStep(0, 3);
    EXPECT_EQ(Plan(project), "frame:CB motor:DA");
    project.MoveStep(3, 0);
    EXPECT_EQ(Plan(project), "frame:ACB motor:D");
    EXPECT_EQ(project.MoveStep(2, 2, motor), 2U) << "Between two phases, the caller says which one";
    EXPECT_EQ(Plan(project), "frame:AC motor:BD");
    EXPECT_EQ(project.MoveStep(0, 0, {}), 0U);
    EXPECT_EQ(Plan(project), "A frame:C motor:BD");
    EXPECT_EQ(project.MoveStep(3, 3, frame), 2U) << "A step stays with its phase, whatever the place";
    EXPECT_EQ(Plan(project), "A frame:CD motor:B");
    project.AddStep(3).title = "N";
    EXPECT_EQ(Plan(project), "A frame:CDN motor:B") << "A new step joins the one before it";
}

TEST(Phases, MoveWithTheirSteps) {
    auto project = FourSteps();
    project.StartPhase(1, "frame");
    project.StartPhase(3, "motor");
    project.SetPhases({project.phases[1], project.phases[0]});
    EXPECT_EQ(Plan(project), "A motor:D frame:BC");
    auto phases = project.phases;
    phases.pop_back();
    project.SetPhases(phases);
    EXPECT_EQ(Plan(project), "A motor:DBC") << "Steps of a phase that is gone join the one before it";
    project.SetPhases({});
    EXPECT_EQ(Plan(project), "ADBC");
    EXPECT_TRUE(project.steps[1].phase.empty());
}

TEST(Phases, BeginInTheListOfEachPlace) {
    auto project = FourSteps();
    project.stations = {{"a", "Station A", {}}, {"b", "Station B", {}}};
    project.StartPhase(0, "frame");
    project.StartPhase(2, "motor");
    project.steps[0].station = "a";
    project.steps[1].station = "b";
    project.steps[2].station = "a";
    project.steps[3].station = "a";
    const auto own = project.StepsAt("b", {});
    ASSERT_EQ(own, (std::vector<std::size_t>{1}));
    EXPECT_EQ(project.PhaseStartingAt(own, 1), "frame") << "Its first step is at another station";
    EXPECT_EQ(project.PhaseStartingAt(own, 2), "");
    const auto all = project.StepsAt({}, {});
    EXPECT_EQ(project.PhaseStartingAt(all, 1), "") << "It goes on";
    EXPECT_EQ(project.PhaseStartingAt(all, 2), "motor");
}

std::string JsonOf(const std::filesystem::path& file) {
    return spark3d::package::Reader::OpenFile(file, nullptr)->Read("project.json").value();
}

TEST(Phases, AreInTheProjectFileOnlyWhenThereAreSome) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    auto project = FourSteps();
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"version\": 1"), std::string::npos);
    EXPECT_EQ(JsonOf(file).find("phase"), std::string::npos);

    project.StartPhase(1, "frame");
    project.StartPhase(9, "later");
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"version\": 2"), std::string::npos) << "Older programs would lose the phases";
    const auto loaded = instructor::core::LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.phases, project.phases);
    EXPECT_EQ(loaded.value.steps, project.steps);
}

TEST(Phases, AFileWithAWrongOrderIsPutRight) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    auto project = FourSteps();
    project.phases = {{"1", "frame"}, {"2", "motor"}};
    project.steps[0].phase = "2";
    project.steps[1].phase = "1";
    project.steps[2].phase = "gone";
    ASSERT_TRUE(SaveProject(project, file));
    const auto loaded = instructor::core::LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(Plan(loaded.value), "CD frame:B motor:A");
}

} // namespace
