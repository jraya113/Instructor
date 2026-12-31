#include "drawing_pages.hpp"
#include "main_window.hpp"
#include "pdf_export.hpp"
#include "step_editor.hpp"

#include <gtest/gtest.h>

#include <QAction>
#include <QCoreApplication>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTemporaryDir>

namespace {

using instructor::core::Project;
using instructor::desktop::MainWindow;
using instructor::desktop::StepEditor;

Project FourSteps() {
    Project project;
    project.model.name = "Pump";
    for (const char* title : {"A", "B", "C", "D"}) {
        project.AddStep(project.steps.size()).title = title;
    }
    return project;
}

/// Author with these four steps, and what a user does with their list
class PhasesInAuthor : public ::testing::Test {
protected:
    void SetUp() override {
        window.ShowProject(FourSteps(), {});
        list = window.findChild<QListWidget*>(QStringLiteral("steps"));
        editor = window.findChild<StepEditor*>();
        QObject::connect(editor, &StepEditor::edited, &window, [this] { ++edits; });
    }
    /// The rows as the user sees them, such as "frame|1. A"
    [[nodiscard]] std::string Rows() const {
        QStringList rows;
        for (int i = 0; i < list->count(); ++i) {
            rows << list->item(i)->text();
        }
        return rows.join(QLatin1Char('|')).toStdString();
    }
    /// The row that is selected
    [[nodiscard]] std::string Selected() const { return list->currentItem()->text().toStdString(); }
    void Select(const char* text) const { list->setCurrentItem(list->findItems(QString::fromLatin1(text), Qt::MatchExactly).value(0)); }
    void Press(const char* button) const { window.findChild<QPushButton*>(QString::fromLatin1(button))->click(); }
    void AddPhase(const char* before, const char* name) const {
        Select(before);
        Press("addPhase");
        list->currentItem()->setText(QString::fromLatin1(name));
    }
    /// What the list does when a dragged row is dropped
    void Drag(int from, int before) const {
        list->model()->moveRow({}, from, {}, before);
        QCoreApplication::processEvents();
    }

    MainWindow window;
    QListWidget* list = nullptr;
    StepEditor* editor = nullptr;
    int edits = 0;
};

TEST_F(PhasesInAuthor, BeginWithTheSelectedStep) {
    AddPhase("2. B", "frame");
    AddPhase("4. D", "motor");
    EXPECT_EQ(Rows(), "1. A|frame|2. B|3. C|motor|4. D");
    EXPECT_EQ(Selected(), "motor");
    EXPECT_EQ(edits, 4) << "Two phases, and a name for each";
    EXPECT_FALSE(editor->CurrentStep());
    EXPECT_FALSE(window.findChild<QLineEdit*>(QStringLiteral("stepTitle"))->isEnabled());
    EXPECT_TRUE(window.findChild<QAction*>(QStringLiteral("exportPdf"))->isEnabled()) << "It has all steps";
    editor->GoTo(3);
    EXPECT_EQ(Selected(), "4. D");
    EXPECT_EQ(editor->CurrentStep(), 3U);
    editor->SetTitle(QStringLiteral("Lid"));
    EXPECT_EQ(Rows(), "1. A|frame|2. B|3. C|motor|4. Lid");
    list->item(1)->setText(QStringLiteral("  "));
    EXPECT_EQ(list->item(1)->text(), QStringLiteral("frame")) << "It needs a name";
}

TEST_F(PhasesInAuthor, CanBeNamedBeforeThereAreSteps) {
    Project empty;
    empty.model.name = "Pump";
    window.ShowProject(empty, {});
    for (const char* name : {"frame", "motor"}) {
        Press("addPhase");
        list->currentItem()->setText(QString::fromLatin1(name));
    }
    EXPECT_EQ(Rows(), "frame|motor");
    editor->AddStep(QStringLiteral("M"));
    EXPECT_EQ(Rows(), "frame|motor|1. M");
    Select("frame");
    editor->AddStep(QStringLiteral("F"));
    editor->AddStep(QStringLiteral("G"));
    EXPECT_EQ(Rows(), "frame|1. F|2. G|motor|3. M");
    Select("frame");
    Press("addPhase");
    EXPECT_EQ(Rows(), "frame|1. F|2. G|Phase 3|motor|3. M") << "Behind the selected one";
}

TEST_F(PhasesInAuthor, StepsMoveIntoThem) {
    AddPhase("2. B", "frame");
    AddPhase("4. D", "motor");
    Select("3. C");
    edits = 0;
    Press("moveDown");
    EXPECT_EQ(Rows(), "1. A|frame|2. B|motor|3. C|4. D") << "Past the name, and not past a step";
    EXPECT_EQ(Selected(), "3. C");
    EXPECT_EQ(edits, 1);
    Press("moveUp");
    Press("moveUp");
    EXPECT_EQ(Rows(), "1. A|frame|2. C|3. B|motor|4. D");
    Press("moveUp");
    EXPECT_EQ(Rows(), "1. A|2. C|frame|3. B|motor|4. D");
    Press("moveDown");
    EXPECT_EQ(Rows(), "1. A|frame|2. C|3. B|motor|4. D");

    Drag(0, 6);
    EXPECT_EQ(Rows(), "frame|1. C|2. B|motor|3. D|4. A");
    Drag(5, 3);
    EXPECT_EQ(Rows(), "frame|1. C|2. B|3. A|motor|4. D") << "Above the name of the next phase";
    Drag(3, 5);
    EXPECT_EQ(Rows(), "frame|1. C|2. B|motor|3. A|4. D") << "Below it";
    EXPECT_EQ(window.Project().PhaseOf(window.Project().steps[2])->name, "motor");
}

TEST_F(PhasesInAuthor, MoveWithTheirSteps) {
    AddPhase("2. B", "frame");
    AddPhase("4. D", "motor");
    Select("4. D");
    editor->SetWaitsFor(window.Project().steps[1].id, true);
    Select("motor");
    edits = 0;
    Press("moveUp");
    EXPECT_EQ(Rows(), "1. A|motor|2. D|frame|3. B|4. C");
    EXPECT_EQ(Selected(), "motor");
    EXPECT_EQ(edits, 1);
    EXPECT_TRUE(window.Project().steps[1].after.empty()) << "A step cannot wait for a later one";
    EXPECT_FALSE(window.findChild<QPushButton*>(QStringLiteral("moveUp"))->isEnabled());
    Drag(1, 6);
    EXPECT_EQ(Rows(), "1. A|frame|2. B|3. C|motor|4. D");
    EXPECT_EQ(Selected(), "motor");
    edits = 0;
    Drag(4, 3);
    EXPECT_EQ(Rows(), "1. A|frame|2. B|3. C|motor|4. D") << "Still the same order of the phases";
    EXPECT_EQ(edits, 0);
}

TEST_F(PhasesInAuthor, LeaveTheirStepsWhenTheyAreRemoved) {
    AddPhase("2. B", "frame");
    AddPhase("4. D", "motor");
    Press("removeStep");
    EXPECT_EQ(Rows(), "1. A|frame|2. B|3. C|4. D");
    Select("frame");
    Press("removeStep");
    EXPECT_EQ(Rows(), "1. A|2. B|3. C|4. D");
    EXPECT_TRUE(window.Project().phases.empty());
}

TEST_F(PhasesInAuthor, AreInWhatAnAiProgramCanTakeBack) {
    AddPhase("2. B", "frame");
    const auto steps = window.Project().steps;
    const auto phases = window.Project().phases;
    ASSERT_TRUE(window.ChangeSteps([](Project& project) {
        project.SetPhases({});
        return instructor::core::Result<std::size_t>::Success(0);
    }));
    EXPECT_EQ(Rows(), "1. A|2. B|3. C|4. D");
    EXPECT_EQ(window.TakeBackAssistant(), QString());
    EXPECT_EQ(Rows(), "1. A|frame|2. B|3. C|4. D");
    EXPECT_EQ(window.Project().steps, steps);
    EXPECT_EQ(window.Project().phases, phases);
}

} // namespace
