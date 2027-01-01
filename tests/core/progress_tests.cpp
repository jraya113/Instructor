#include "instructor/core/progress.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <fstream>
#include <memory>

namespace {

using namespace instructor::core;
using Json = nlohmann::json;
using Positions = std::vector<std::size_t>;

Json Examples() {
    std::ifstream file(INSTRUCTOR_PROGRESS);
    return Json::parse(file);
}

std::shared_ptr<const Project> ProjectFrom(const Json& steps) {
    Project project;
    for (const auto& each : steps) {
        Step step;
        step.id = each.at("id");
        step.station = each.value("station", "");
        step.place = each.value("place", "");
        step.after = each.value("after", std::vector<std::string>());
        for (const auto& note : each.at("notes")) {
            auto& added = step.notes.emplace_back();
            added.kind = note.at("kind") == "check" ? NoteKind::Check : NoteKind::Info;
            if (note.contains("question")) {
                added.question = Question{};
            }
        }
        project.steps.push_back(std::move(step));
    }
    return std::make_shared<const Project>(std::move(project));
}

void Do(Progress& progress, const Json& action) {
    const auto name = action.at(0).get<std::string>();
    if (name == "goTo") {
        progress.GoTo(action.at(1));
    } else if (name == "toggle") {
        progress.Toggle(action.at(1));
    } else if (name == "setAnswered") {
        progress.SetAnswered(action.at(1), action.at(2));
    } else if (name == "choosePlace") {
        progress.ChoosePlace(action.at(1).get<std::string>(), action.at(2).get<std::string>());
    } else if (name == "confirmOthers") {
        progress.ConfirmOthers();
    } else if (name == "finishStep") {
        progress.FinishStep();
    } else if (name == "startNextUnit") {
        progress.StartNextUnit();
    } else {
        ADD_FAILURE() << "No such action: " << name;
    }
}

Json StateOf(const Progress& progress, std::size_t count) {
    Positions done;
    for (std::size_t i = 0; i < count; ++i) {
        if (progress.IsDone(i)) {
            done.push_back(i);
        }
    }
    return {{"position", progress.Position()}, {"number", progress.Number()},         {"own", progress.Own()},
            {"doneSteps", done},               {"doneChecks", progress.DoneChecks()}, {"openChecks", progress.OpenChecks()},
            {"waitsFor", progress.WaitsFor()}, {"isHeld", progress.IsHeld()}};
}

TEST(Progress, HasTheSameRulesAsInTheBrowser) {
    const auto file = Examples();
    const auto project = ProjectFrom(file.at("steps"));
    ASSERT_FALSE(file.at("examples").empty());
    for (const auto& example : file.at("examples")) {
        Progress progress(project);
        for (const auto& action : example.at("do")) {
            Do(progress, action);
        }
        const auto state = StateOf(progress, project->steps.size());
        for (const auto& [key, wanted] : example.at("expect").items()) {
            EXPECT_EQ(state.at(key), wanted) << example.at("name") << ": " << key;
        }
    }
}

TEST(Progress, StartsInTheMiddleAsIfTheStepsBeforeWereDone) {
    const auto project = ProjectFrom(Examples().at("steps"));
    Progress progress(project);
    progress.StartAt(3);
    EXPECT_EQ(progress.Number(), 4U);
    EXPECT_TRUE(progress.WaitsFor().empty());
    EXPECT_EQ(progress.NotDone(), (Positions{3, 4}));
    progress.StartAt(5);
    EXPECT_EQ(progress.Position(), 3U) << "There is no such step";
}

TEST(Progress, TicksTheNextCheckThatNeedsOnlyATick) {
    const auto project = ProjectFrom(Examples().at("steps"));
    Progress progress(project);
    progress.TickNext();
    EXPECT_EQ(progress.DoneChecks(), std::set<std::size_t>{1});
    progress.GoTo(1);
    EXPECT_TRUE(progress.TickNext());
    EXPECT_FALSE(progress.TickNext());
    EXPECT_EQ(progress.DoneChecks(), std::set<std::size_t>{1}) << "The first check asks for a value";
}

TEST(Progress, CanBeWithoutSteps) {
    Progress none;
    none.GoTo(0);
    none.ChoosePlace("s1", "");
    none.ConfirmOthers();
    none.StartNextUnit();
    EXPECT_EQ(none.Current(), nullptr);
    EXPECT_FALSE(none.IsHeld());

    Project project;
    project.AddStep(0).station = "s1";
    Progress progress(std::make_shared<const Project>(project));
    progress.ChoosePlace("s2", "");
    EXPECT_EQ(progress.Current(), nullptr) << "There is no step for this place";
    EXPECT_EQ(progress.Number(), 0U);
    progress.TickNext();
    progress.FinishStep();
    EXPECT_FALSE(progress.IsDone(0));
    progress.ChoosePlace("s1", "");
    EXPECT_EQ(progress.Number(), 1U);
}

} // namespace
