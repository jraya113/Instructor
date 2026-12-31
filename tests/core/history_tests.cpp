#include "instructor/core/history.hpp"
#include "test_files.hpp"

#include <chrono>

namespace {

using namespace instructor::core;
using instructor::test::Box;
using namespace std::chrono_literals;

/// A project with two steps, and its history
struct HistoryTest : testing::Test {
    HistoryTest() {
        project.title = "Stand";
        project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}}, {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
        AssignIdsFromNames(project.model);
        project.AddStep(0).title = "A";
        project.AddStep(1).title = "B";
        history.Start(project);
    }

    void Type(const std::string& text, History::Clock::duration at) {
        project.steps[0].text = text;
        history.Record(project, false, start + at);
    }

    Project project;
    History history;
    History::Clock::time_point start = History::Clock::now();
};

TEST_F(HistoryTest, GoesBackAndForward) {
    EXPECT_FALSE(history.Undo(project));
    EXPECT_FALSE(history.Record(project)) << "Nothing has changed";
    const Project before = project;
    project.RemoveStep(0);
    EXPECT_TRUE(history.Record(project));
    const auto change = history.NextUndo();
    ASSERT_TRUE(change);
    EXPECT_EQ(change->kind, ChangeKind::StepRemoved);
    EXPECT_EQ(change->step, "step-1");
    EXPECT_FALSE(history.IsSaved());

    ASSERT_TRUE(history.Undo(project));
    EXPECT_EQ(project, before);
    EXPECT_TRUE(history.IsSaved()) << "It is as in the file again";
    ASSERT_TRUE(history.Redo(project));
    EXPECT_EQ(project.steps.size(), 1U);
    EXPECT_FALSE(history.Redo(project));

    history.Undo(project);
    project.title = "Other";
    history.Record(project);
    EXPECT_FALSE(history.NextRedo()) << "A new change ends what could be redone";
}

TEST_F(HistoryTest, NeverUsesTheIdOfAStepAgain) {
    const std::string first = project.AddStep(2).id;
    history.Record(project);
    history.Undo(project);
    EXPECT_NE(project.AddStep(2).id, first);
}

TEST_F(HistoryTest, TypingCountsAsOneChangeUntilAPause) {
    Type("L", 0ms);
    Type("La", 200ms);
    Type("Lay", 900ms);
    Type("Lay it", 3000ms);
    ASSERT_TRUE(history.Undo(project));
    EXPECT_EQ(project.steps[0].text, "Lay");
    ASSERT_TRUE(history.Undo(project));
    EXPECT_EQ(project.steps[0].text, "");
    EXPECT_FALSE(history.NextUndo());

    Type("x", 4000ms);
    Type("", 4100ms);
    EXPECT_FALSE(history.NextUndo()) << "It was deleted again";
    Type("y", 4200ms);
    project.steps[1].text = "z";
    history.Record(project, false, start + 4300ms);
    history.Undo(project);
    EXPECT_EQ(project.steps[0].text, "y") << "Another field is another change";
}

TEST_F(HistoryTest, KnowsWhichStateIsSaved) {
    Type("a", 0ms);
    history.MarkSaved();
    Type("ab", 100ms);
    EXPECT_FALSE(history.IsSaved());
    history.Undo(project);
    EXPECT_EQ(project.steps[0].text, "a") << "Saving ends the run of typing";
    EXPECT_TRUE(history.IsSaved());
    history.Undo(project);
    EXPECT_FALSE(history.IsSaved());
    Type("c", 5000ms);
    history.Undo(project);
    history.Redo(project);
    EXPECT_FALSE(history.IsSaved()) << "Nothing leads back to the saved state";
}

TEST_F(HistoryTest, BringsRemovedFilesBack) {
    project.steps[0].attachments = {{MediaKind::Picture, project.AddMedia("photo.jpg", "first"), ""}};
    history.Record(project);
    project.steps[0].attachments.clear();
    project.RemoveUnusedMedia();
    history.Record(project);
    EXPECT_TRUE(project.media.empty()) << "A saved file must not have it";
    project.steps[1].attachments = {{MediaKind::Picture, project.AddMedia("photo.jpg", "second"), ""}};
    history.Record(project);
    EXPECT_EQ(project.steps[1].attachments[0].media, "photo-2.jpg") << "The name still belongs to the first one";

    history.Undo(project);
    EXPECT_TRUE(project.media.empty());
    history.Undo(project);
    EXPECT_EQ(project.media, (std::map<std::string, std::string>{{"photo.jpg", "first"}}));
    history.Redo(project);
    history.Redo(project);
    EXPECT_EQ(project.media, (std::map<std::string, std::string>{{"photo-2.jpg", "second"}}));

    history.Undo(project);
    project.title = "Other";
    history.Record(project);
    EXPECT_FALSE(project.removedMedia.contains("photo-2.jpg")) << "Nothing can bring it back";
    EXPECT_TRUE(project.removedMedia.contains("photo.jpg"));
}

TEST_F(HistoryTest, ForgetsTheOldestChanges) {
    for (int i = 0; i < 300; ++i) {
        project.look.textPercent = 100 + i;
        history.Record(project);
    }
    int steps = 0;
    while (history.Undo(project)) {
        ++steps;
    }
    EXPECT_EQ(steps, 200);
    EXPECT_EQ(project.look.textPercent, 199);
    EXPECT_FALSE(history.IsSaved()) << "The saved state is among those that it forgot";
}

TEST_F(HistoryTest, UndoesWhatNobodyHasRecordedYet) {
    project.title = "Being dragged";
    ASSERT_TRUE(history.Undo(project));
    EXPECT_EQ(project.title, "Stand");
}

TEST_F(HistoryTest, KnowsTheChangesOfAnAssistant) {
    EXPECT_FALSE(history.HasChangeOfAssistant());
    project.steps[0].title = "By the program";
    history.Record(project, true, start);
    project.steps[0].title = "By the program and me";
    history.Record(project, false, start + 100ms);
    EXPECT_FALSE(history.NextUndo()->byAssistant);
    EXPECT_TRUE(history.HasChangeOfAssistant());
    history.Undo(project);
    EXPECT_EQ(project.steps[0].title, "By the program") << "Typing never joins its change";
    EXPECT_TRUE(history.NextUndo()->byAssistant);
}

TEST_F(HistoryTest, ANewPathToTheModelIsNoChange) {
    project.model.source = ModelSource{"C:/a/stand.step", "1"};
    history.Start(project);
    project.model.source->sha256 = "2"; // As after another version was taken over
    project.title = "Other";
    history.Record(project);
    const auto before = *project.model.source;
    project.model.source->file = "C:/b/stand.step";
    history.UpdateSource(before, *project.model.source);
    EXPECT_FALSE(history.Record(project));
    history.Undo(project);
    EXPECT_EQ(project.model.source, (ModelSource{"C:/b/stand.step", "1"}));
}

TEST_F(HistoryTest, SaysWhatHasChanged) {
    const auto kindOf = [this](auto&& change) {
        Project changed = project;
        change(changed);
        return DescribeChange(project, changed).kind;
    };
    using P = Project;
    EXPECT_EQ(kindOf([](P& p) { p.AddStep(1); }), ChangeKind::StepAdded);
    EXPECT_EQ(kindOf([](P& p) { p.MoveStep(0, 1); }), ChangeKind::StepMoved);
    EXPECT_EQ(kindOf([](P& p) { p.steps[1].title = "x"; }), ChangeKind::StepTitle);
    EXPECT_EQ(kindOf([](P& p) { p.steps[1].tools = {{"Clamp", "", 1, {}}}; }), ChangeKind::StepTools);
    EXPECT_EQ(kindOf([](P& p) { p.steps[1].notes = {{NoteKind::Info, "x"}}; }), ChangeKind::StepNotes);
    EXPECT_EQ(kindOf([](P& p) { p.steps[1].title = p.steps[1].text = "x"; }), ChangeKind::Step);
    EXPECT_EQ(kindOf([](P& p) { p.steps[0].title = p.steps[1].title = "x"; }), ChangeKind::Steps);
    EXPECT_EQ(kindOf([](P& p) { p.SetStations({{"s", "Station", {}}}); }), ChangeKind::Stations);
    EXPECT_EQ(kindOf([](P& p) { p.look.textPercent = 120; }), ChangeKind::Look);
    EXPECT_EQ(kindOf([](P& p) { p.shiftChecklists.atEnd = false; }), ChangeKind::Checklists);
    EXPECT_EQ(kindOf([](P& p) { p.flexible["Post"].closed = true; }), ChangeKind::Bending);
    EXPECT_EQ(kindOf([](P& p) { p.model.fixtures = {"Post"}; }), ChangeKind::Fixtures);
    EXPECT_EQ(kindOf([](P& p) { Rename(p.model, "Post", "Pin"); }), ChangeKind::PartName);
    EXPECT_EQ(kindOf([](P& p) { p.model.source = ModelSource{"a.step"}; }), ChangeKind::ModelLink);
    EXPECT_EQ(kindOf([](P& p) { p.model.roots.pop_back(); }), ChangeKind::Model);
    EXPECT_EQ(kindOf([](P& p) {
                  p.model.roots.push_back({"cable-1", "Cable", Box(1, 1, 1), std::nullopt, {}});
                  p.flexible["cable-1"].drawn = DrawnCable{};
              }),
              ChangeKind::Cable);
}

TEST_F(HistoryTest, SaysWhichStepWasMoved) {
    project.AddStep(2);
    for (const auto& [from, to] : {std::pair<std::size_t, std::size_t>{0, 2}, {2, 0}}) {
        Project moved = project;
        moved.MoveStep(from, to);
        const auto change = DescribeChange(project, moved);
        EXPECT_EQ(change.step, project.steps[from].id);
        EXPECT_EQ(change.position, to);
    }
}

TEST_F(HistoryTest, APartThatMovesToAnotherStepIsAboutThatStep) {
    project.steps[0].parts = {"Post"};
    Project moved = project;
    std::swap(moved.steps[0].parts, moved.steps[1].parts);
    const auto change = DescribeChange(project, moved);
    EXPECT_EQ(change.kind, ChangeKind::StepParts);
    EXPECT_EQ(change.position, 1U);
}

TEST_F(HistoryTest, TellsWhatHappenedToPhases) {
    project.steps[1].hidden = {"Plate"};
    const auto frame = project.StartPhase(0, "frame");
    const auto motor = project.StartPhase(1, "motor");
    const auto changeOf = [this](const auto& change) {
        Project changed = project;
        change(changed);
        return DescribeChange(project, changed);
    };
    using P = Project;
    const auto added = changeOf([](P& p) { p.StartPhase(2, "lid"); });
    EXPECT_EQ(added.kind, ChangeKind::PhaseAdded);
    EXPECT_TRUE(added.step.empty()) << "It has no steps yet";
    const auto removed = changeOf([](P& p) { p.SetPhases({p.phases[0]}); });
    EXPECT_EQ(removed.kind, ChangeKind::PhaseRemoved);
    EXPECT_EQ(removed.phase, motor);
    EXPECT_EQ(removed.step, project.steps[1].id);
    EXPECT_EQ(changeOf([](P& p) { p.SetPhases({p.phases[1], p.phases[0]}); }).kind, ChangeKind::PhaseMoved);
    const auto renamed = changeOf([](P& p) { p.phases[0].name = "stand"; });
    EXPECT_EQ(renamed.kind, ChangeKind::PhaseName);
    EXPECT_EQ(renamed.phase, frame);
    EXPECT_EQ(changeOf([](P& p) { p.SetPhases({}); }).kind, ChangeKind::Phases);
    EXPECT_EQ(changeOf([](P& p) { p.phases[0].name = p.phases[1].name = "x"; }).kind, ChangeKind::Phases);
    EXPECT_EQ(changeOf([&](P& p) { p.MoveStep(0, 0, motor); }).kind, ChangeKind::StepMoved);
    EXPECT_EQ(changeOf([](P& p) { p.steps[0].seeThrough = {"Post"}; }).kind, ChangeKind::StepSight);
}

} // namespace
