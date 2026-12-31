// Undo and Redo in the window of Author. core/history_tests.cpp has what they remember.
#include "cable_page.hpp"
#include "feedback_page.hpp"
#include "main_window.hpp"
#include "media_list.hpp"
#include "model_tree.hpp"
#include "step_editor.hpp"
#include "test_files.hpp"
#include "view_widget.hpp"

#include <QAction>
#include <QDockWidget>
#include <QImage>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QTableWidget>
#include <QTest>

#include <gtest/gtest.h>

namespace {

using instructor::core::Project;
using instructor::desktop::CablePage;
using instructor::desktop::MainWindow;
using instructor::desktop::ModelTree;
using instructor::desktop::StepEditor;
using instructor::desktop::ViewWidget;
using instructor::test::Box;
using instructor::test::TestFolder;

/// Author with two parts and two steps
struct UndoTest : testing::Test {
    UndoTest() {
        Project project;
        project.model.name = "Stand";
        project.title = "Stand";
        project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}}, {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
        AssignIdsFromNames(project.model);
        project.AddStep(0).title = "A";
        project.AddStep(1).title = "B";
        project.steps[0].parts = {"Plate"};
        window.ShowProject(std::move(project), {});
        window.show();
        window.activateWindow();
        EXPECT_TRUE(QTest::qWaitForWindowActive(&window));
    }

    template <typename Widget>
    Widget& Find(const char* name) {
        auto* found = window.findChild<Widget*>(QString::fromLatin1(name));
        EXPECT_NE(found, nullptr) << name;
        return *found;
    }
    void Click(const char* name) { Find<QPushButton>(name).click(); }
    [[nodiscard]] const std::vector<instructor::core::Step>& Steps() const { return window.Project().steps; }
    /// Presses the keys where the user would be typing.
    static void Press(Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::ControlModifier) { QTest::keyClick(QApplication::focusWidget(), key, modifiers); }

    MainWindow window;
    StepEditor& editor = *window.findChild<StepEditor*>();
};

TEST_F(UndoTest, BringsARemovedStepBack) {
    auto& undo = Find<QAction>("undo");
    auto& redo = Find<QAction>("redo");
    EXPECT_FALSE(undo.isEnabled());
    editor.AddStep(QStringLiteral("C"));
    window.Undo();
    ASSERT_EQ(Steps().size(), 2U);
    EXPECT_EQ(editor.CurrentStep(), 0U) << "The one before it";
    EXPECT_FALSE(window.isWindowModified());

    editor.GoTo(0);
    for (auto* button : editor.findChildren<QPushButton*>()) {
        if (button->text() == QStringLiteral("Remove")) { // The first one is for steps.
            button->click();
            break;
        }
    }
    ASSERT_EQ(Steps().size(), 1U);
    EXPECT_EQ(undo.text(), QStringLiteral("&Undo: removed step 1"));
    undo.trigger();
    ASSERT_EQ(Steps().size(), 2U);
    EXPECT_EQ(Steps()[0].title, "A");
    EXPECT_EQ(editor.CurrentStep(), 0U);
    EXPECT_EQ(Find<QListWidget>("steps").count(), 2);
    EXPECT_EQ(Find<QLineEdit>("stepTitle").text(), QStringLiteral("A"));
    EXPECT_EQ(Find<QListWidget>("stepParts").count(), 1);
    EXPECT_FALSE(undo.isEnabled());
    EXPECT_TRUE(redo.isEnabled());
    EXPECT_TRUE(window.statusBar()->currentMessage().contains(QStringLiteral("removed step 1")));
    redo.trigger();
    EXPECT_EQ(Steps().size(), 1U);
    EXPECT_TRUE(window.isWindowModified());
}

TEST_F(UndoTest, TheKeysGoToTheInstructionAndNotToTheField) {
    auto& text = Find<QPlainTextEdit>("stepText");
    text.setFocus();
    QTest::keyClicks(&text, QStringLiteral("Lay down"));
    EXPECT_EQ(Steps()[0].text, "Lay down");
    editor.GoTo(1); // The field stays, but it is about another step.
    Press(Qt::Key_Z);
    EXPECT_EQ(editor.CurrentStep(), 0U) << "Where the change was";
    EXPECT_EQ(Steps()[0].text, "");
    EXPECT_EQ(text.toPlainText(), QString());
    Press(Qt::Key_Y);
    EXPECT_EQ(Steps()[0].text, "Lay down");
    EXPECT_EQ(text.toPlainText(), QStringLiteral("Lay down"));
    Press(Qt::Key_Z);
    Press(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    EXPECT_EQ(Steps()[0].text, "Lay down");

    auto& title = Find<QLineEdit>("instructionTitle");
    title.setFocus();
    QTest::keyClicks(&title, QStringLiteral("Lamp"));
    EXPECT_EQ(window.Project().title, "Lamp");
    Press(Qt::Key_Z);
    EXPECT_EQ(window.Project().title, "Stand");
    EXPECT_EQ(title.text(), QString());
}

TEST_F(UndoTest, TheCursorGoesToTheChange) {
    auto& text = Find<QPlainTextEdit>("stepText");
    text.setPlainText(QStringLiteral("Lay the plate down"));
    QTest::qWait(1100); // Ends the run of typing
    auto cursor = text.textCursor();
    cursor.setPosition(8);
    text.setTextCursor(cursor);
    text.setFocus();
    QTest::keyClicks(&text, QStringLiteral("big "));
    ASSERT_EQ(Steps()[0].text, "Lay the big plate down");
    window.Undo();
    EXPECT_EQ(Steps()[0].text, "Lay the plate down");
    EXPECT_EQ(text.textCursor().position(), 8);
    window.Redo();
    EXPECT_EQ(text.textCursor().position(), 12);
}

TEST_F(UndoTest, TableCellsAndCounts) {
    Click("addTool");
    auto& tools = Find<QTableWidget>("tools");
    auto* cell = qobject_cast<QLineEdit*>(QApplication::focusWidget());
    ASSERT_NE(cell, nullptr) << "The name is being edited";
    QTest::keyClicks(cell, QStringLiteral("Clamp"));
    Press(Qt::Key_Z);
    EXPECT_NE(cell->text(), QStringLiteral("Clamp")) << "What is being typed goes back first";
    EXPECT_EQ(Steps()[0].tools.size(), 1U);
    cell->setText(QStringLiteral("Clamp"));
    QTest::keyClick(cell, Qt::Key_Return);
    QCoreApplication::processEvents(); // Qt takes the text over a moment later.
    ASSERT_EQ(Steps()[0].tools[0].name, "Clamp");

    auto* count = qobject_cast<QSpinBox*>(tools.cellWidget(0, 2));
    ASSERT_NE(count, nullptr);
    count->setFocus();
    QTest::keyClick(count, Qt::Key_Up);
    ASSERT_EQ(Steps()[0].tools[0].count, 2);
    Press(Qt::Key_Z);
    EXPECT_EQ(Steps()[0].tools[0].count, 1);
    window.Undo();
    EXPECT_EQ(Steps()[0].tools[0].name, "New tool");
    window.Undo();
    EXPECT_TRUE(Steps()[0].tools.empty());
    EXPECT_EQ(tools.rowCount(), 0);
}

TEST_F(UndoTest, AnAnswerToAnOperatorHasItsOwn) {
    editor.SetTitle(QStringLiteral("Changed"));
    auto* page = window.findChild<instructor::desktop::FeedbackPage*>();
    QPlainTextEdit answer(page); // As the field for the answer
    page->parentWidget()->show();
    qobject_cast<QDockWidget*>(page->parentWidget())->raise();
    answer.show();
    answer.setFocus();
    QTest::keyClicks(&answer, QStringLiteral("Yes"));
    QTest::keyClick(&answer, Qt::Key_Z, Qt::ControlModifier);
    EXPECT_EQ(answer.toPlainText(), QString());
    EXPECT_EQ(Steps()[0].title, "Changed");
}

TEST_F(UndoTest, BringsAPictureBack) {
    const TestFolder folder;
    QImage picture(8, 8, QImage::Format_RGB32);
    picture.fill(Qt::red);
    const auto file = QString::fromStdU16String((folder / "seal.png").u16string());
    ASSERT_TRUE(picture.save(file));
    ASSERT_EQ(editor.Media().AddFile(file), QString());
    const auto media = window.Project().media;
    ASSERT_EQ(media.size(), 1U);
    auto& list = Find<QListWidget>("media");
    list.setCurrentRow(0);
    Click("removeMedia");
    EXPECT_TRUE(window.Project().media.empty());
    window.Undo();
    EXPECT_EQ(window.Project().media, media);
    EXPECT_EQ(list.count(), 1);
    window.Undo();
    EXPECT_EQ(list.count(), 0);
    EXPECT_TRUE(window.Project().media.empty());
}

TEST_F(UndoTest, NamesAndFixtures) {
    auto& tree = *window.findChild<ModelTree*>();
    window.RenamePart("Post", QStringLiteral("Pin"));
    window.SetFixtures({"Plate"}, true);
    EXPECT_TRUE(Steps()[0].parts.empty());
    ASSERT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate (fixture)"));
    window.Undo();
    EXPECT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate"));
    EXPECT_EQ(Steps()[0].parts, std::vector<std::string>{"Plate"}) << "It is in its step again";
    EXPECT_EQ(tree.topLevelItem(1)->text(0), QStringLiteral("Pin"));
    window.Undo();
    EXPECT_EQ(tree.topLevelItem(1)->text(0), QStringLiteral("Post"));
    EXPECT_FALSE(window.isWindowModified());
}

TEST_F(UndoTest, HiddenAndSeeThroughParts) {
    auto& view = window.findChild<ViewWidget*>()->View();
    window.findChild<ModelTree*>()->SelectId(QStringLiteral("Plate"));
    editor.GoTo(1);
    Find<QAction>("sightHidden").trigger();
    ASSERT_EQ(Steps()[1].hidden, std::set<std::string>{"Plate"});
    EXPECT_TRUE(view.IsHidden("Plate"));
    Find<QAction>("sightSeeThrough").trigger();
    ASSERT_EQ(Steps()[1].seeThrough, std::set<std::string>{"Plate"});
    EXPECT_EQ(Find<QAction>("undo").text(), QStringLiteral("&Undo: hidden and see-through parts in step 2"));
    editor.GoTo(0);
    window.Undo();
    EXPECT_EQ(editor.CurrentStep(), 1U);
    EXPECT_EQ(Steps()[1].hidden, std::set<std::string>{"Plate"});
    EXPECT_TRUE(Steps()[1].seeThrough.empty());
    EXPECT_TRUE(Find<QAction>("sightHidden").isChecked());
    EXPECT_TRUE(view.IsHidden("Plate"));
    window.Undo();
    EXPECT_TRUE(Steps()[1].hidden.empty());
    EXPECT_TRUE(Find<QAction>("sightNormal").isChecked());
    EXPECT_FALSE(view.IsHidden("Plate"));
    window.Redo();
    EXPECT_TRUE(view.IsHidden("Plate"));
}

TEST_F(UndoTest, AddsAndNamesAPhase) {
    auto& list = Find<QListWidget>("steps");
    const auto& phases = window.Project().phases;
    editor.GoTo(1);
    Click("addPhase");
    ASSERT_EQ(phases.size(), 1U);
    Press(Qt::Key_Z); // Its name is being edited, but nothing was typed.
    EXPECT_TRUE(phases.empty());
    EXPECT_EQ(list.count(), 2);
    EXPECT_EQ(editor.CurrentStep(), 1U) << "The step that it began with";
    window.Redo();
    ASSERT_EQ(phases.size(), 1U);
    EXPECT_EQ(list.currentRow(), 1) << "The phase is selected";
    list.currentItem()->setText(QStringLiteral("frame"));
    EXPECT_EQ(Find<QAction>("undo").text(), QStringLiteral("&Undo: name of a phase"));
    editor.GoTo(0);
    window.Undo();
    EXPECT_NE(phases[0].name, "frame");
    EXPECT_EQ(list.item(1)->text().toStdString(), phases[0].name);
    EXPECT_EQ(list.currentRow(), 1);
    window.Redo();
    EXPECT_EQ(list.item(1)->text(), QStringLiteral("frame"));
}

TEST_F(UndoTest, MovesAndRemovesPhases) {
    auto& list = Find<QListWidget>("steps");
    for (const std::size_t step : {0U, 1U}) {
        editor.GoTo(step);
        Click("addPhase");
        list.currentItem()->setText(step == 0 ? QStringLiteral("frame") : QStringLiteral("motor"));
    }
    editor.GoTo(0);
    window.findChild<ModelTree*>()->SelectId(QStringLiteral("Post"));
    Find<QAction>("sightSeeThrough").trigger();
    const auto steps = Steps();
    const auto phases = window.Project().phases;

    list.setCurrentRow(2);
    Click("moveUp");
    ASSERT_EQ(Steps()[1].id, steps[0].id);
    EXPECT_EQ(Steps()[1].seeThrough, std::set<std::string>{"Post"}) << "It goes with its step";
    EXPECT_EQ(Find<QAction>("undo").text(), QStringLiteral("&Undo: moved phase"));
    window.Undo();
    EXPECT_EQ(Steps(), steps);
    EXPECT_EQ(window.Project().phases, phases);

    list.setCurrentRow(2);
    Click("removeStep");
    ASSERT_EQ(window.Project().phases.size(), 1U);
    window.Undo();
    EXPECT_EQ(Steps(), steps) << "The steps are in the phase again";
    EXPECT_EQ(window.Project().phases, phases);
    EXPECT_EQ(list.currentRow(), 2);
    EXPECT_EQ(list.count(), 4);

    editor.GoTo(0);
    Click("moveDown"); // Only into the other phase
    EXPECT_EQ(Steps()[0].phase, phases[1].id);
    EXPECT_EQ(Steps()[0].seeThrough, std::set<std::string>{"Post"});
    EXPECT_EQ(Find<QAction>("undo").text(), QStringLiteral("&Undo: moved step 1"));
    window.Undo();
    EXPECT_EQ(Steps(), steps);
    EXPECT_EQ(editor.CurrentStep(), 0U);
}

TEST_F(UndoTest, WorksWhileAPhaseIsSelected) {
    auto& list = Find<QListWidget>("steps");
    editor.GoTo(1);
    Click("addPhase");
    list.currentItem()->setText(QStringLiteral("frame"));
    auto& title = Find<QLineEdit>("instructionTitle");
    title.setFocus();
    QTest::keyClicks(&title, QStringLiteral("Lamp"));
    window.Undo();
    EXPECT_EQ(window.Project().title, "Stand");
    EXPECT_EQ(list.currentRow(), 1) << "The phase stays selected";
    EXPECT_FALSE(editor.CurrentStep());
}

TEST_F(UndoTest, SavingIsWhereTheWindowIsNotModified) {
    const TestFolder folder;
    editor.SetTitle(QStringLiteral("One"));
    ASSERT_EQ(window.SaveTo(QString::fromStdU16String((folder / "stand.winst").u16string())), QString());
    editor.SetTitle(QStringLiteral("Two"));
    window.Undo();
    EXPECT_EQ(Steps()[0].title, "One");
    EXPECT_FALSE(window.isWindowModified());
    window.Undo();
    EXPECT_EQ(Steps()[0].title, "A");
    EXPECT_TRUE(window.isWindowModified()) << "The file has another title";
}

/// The same with the panel for cables in front
struct UndoCables : UndoTest {
    UndoCables() {
        Find<QDockWidget>("cablePanel").raise();
        QTest::qWait(50);
        pages.NewCable();
        pages.AddPlace({0, 0, 50}, {});
        pages.AddPlace({100, 0, 50}, {});
        pages.AddPlace({200, 0, 50}, {});
    }
    [[nodiscard]] std::size_t Roots() const { return window.Project().model.roots.size(); }

    CablePage& pages = *window.findChild<CablePage*>();
    ModelTree& tree = *window.findChild<ModelTree*>();
};

TEST_F(UndoCables, TakesTheLastPointBackWhileDrawing) {
    const std::string id = pages.Cable();
    ASSERT_EQ(pages.Points().size(), 3U);
    window.Undo();
    EXPECT_EQ(pages.Points().size(), 2U);
    EXPECT_TRUE(pages.IsDrawing());
    EXPECT_EQ(pages.Cable(), id);
    window.Undo();
    EXPECT_EQ(Roots(), 2U) << "One point is no cable";
    EXPECT_EQ(tree.topLevelItemCount(), 2);
    EXPECT_TRUE(pages.IsDrawing());
    EXPECT_EQ(pages.Points().size(), 1U);
    window.Redo();
    EXPECT_EQ(Roots(), 3U);
    EXPECT_EQ(pages.Cable(), id);
    EXPECT_EQ(pages.Points().size(), 2U);
    pages.AddPlace({100, 100, 50}, {});
    EXPECT_EQ(Roots(), 3U) << "The same cable goes on";
    EXPECT_EQ(window.Project().flexible.at(id).drawn->route.size(), 3U);

    window.Undo();
    window.Undo();
    window.Undo();
    EXPECT_TRUE(pages.Points().empty()) << "The first point is not in the instruction yet";
    EXPECT_TRUE(pages.IsDrawing());
    EXPECT_FALSE(window.isWindowModified());
}

TEST_F(UndoCables, BringsARemovedCableBack) {
    const std::string id = pages.Cable();
    pages.StopDrawing();
    editor.SetSelectedParts({id});
    Click("addParts");
    ASSERT_EQ(Steps()[0].parts.size(), 2U);
    pages.RemoveCable();
    ASSERT_EQ(Roots(), 2U);
    EXPECT_EQ(Steps()[0].parts.size(), 1U);
    window.Undo();
    EXPECT_EQ(Roots(), 3U);
    EXPECT_EQ(tree.topLevelItemCount(), 3);
    EXPECT_EQ(Steps()[0].parts.size(), 2U) << "It is in its step again";
    EXPECT_EQ(pages.Cable(), id) << "And it is chosen";
    EXPECT_FALSE(pages.IsDrawing());
    EXPECT_FALSE(window.findChild<ViewWidget*>()->View().MeshOf(id).points.empty()) << "The 3D view has it too";
    window.Undo();
    pages.MovePoint(1, {100, 40, 50}, false);
    pages.EndMove();
    window.Undo();
    EXPECT_DOUBLE_EQ(pages.Points()[1].y, 0.0);
}

} // namespace
