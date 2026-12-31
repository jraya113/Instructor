// The title of the instruction, the names of parts and the menu Edit
#include "main_window.hpp"

#include "instructor/core/project_file.hpp"
#include "model_tree.hpp"
#include "step_editor.hpp"
#include "test_files.hpp"
#include "view_widget.hpp"

#include <QAction>
#include <QInputDialog>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTest>
#include <QTreeWidget>

namespace {

using instructor::core::Project;
using instructor::desktop::MainWindow;
using instructor::test::Box;
using instructor::test::TestFolder;

/// As it is after opening a model
Project FromAModel() {
    Project project;
    project.model.name = "Assembly1";
    project.title = "Assembly1";
    project.model.roots = {{"", "Mirror1", Box(50, 50, 5), std::nullopt, {}}, {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    project.AddStep(0).parts = {"Mirror1"};
    return project;
}

template <typename Widget>
Widget& Find(QWidget& window, const char* name) {
    auto* found = window.findChild<Widget*>(QString::fromLatin1(name));
    EXPECT_NE(found, nullptr) << name;
    return *found;
}

TEST(Title, TheAuthorGivesTheInstructionOne) {
    const TestFolder folder;
    const QString file = QString::fromStdU16String((folder / "Motor guide.winst").u16string());
    MainWindow window;
    auto& field = Find<QLineEdit>(window, "instructionTitle");
    EXPECT_FALSE(field.isEnabled()) << "Nothing is open";
    window.ShowProject(FromAModel(), {});
    EXPECT_TRUE(field.isEnabled());
    EXPECT_EQ(field.text(), QString()) << "Nobody has chosen one";
    EXPECT_EQ(field.placeholderText(), QStringLiteral("Assembly1"));
    EXPECT_FALSE(window.isWindowModified());
    ASSERT_EQ(window.SaveTo(file), QString());
    EXPECT_EQ(field.placeholderText(), QStringLiteral("Motor guide")) << "Better than the name of the model";
    EXPECT_TRUE(window.windowTitle().contains(QStringLiteral("Motor guide"))) << window.windowTitle().toStdString();

    QTest::keyClicks(&field, QStringLiteral("Mount the motor"));
    EXPECT_EQ(window.Project().title, "Mount the motor");
    EXPECT_TRUE(window.isWindowModified());
    EXPECT_TRUE(window.windowTitle().contains(QStringLiteral("Mount the motor"))) << window.windowTitle().toStdString();
    ASSERT_EQ(window.SaveTo(file), QString());
    const auto loaded = instructor::core::LoadProject(folder / "Motor guide.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.title, "Mount the motor");
    MainWindow again;
    again.ShowProject(loaded.value, file);
    EXPECT_EQ(Find<QLineEdit>(again, "instructionTitle").text(), QStringLiteral("Mount the motor"));

    field.clear();
    emit field.textEdited({});
    EXPECT_EQ(window.Project().title, "Assembly1") << "As in a file where nobody chose a title";
    EXPECT_TRUE(window.windowTitle().contains(QStringLiteral("Motor guide")));
}

TEST(Title, ATitleMayBeginLikeTheModel) {
    MainWindow window;
    window.ShowProject(FromAModel(), {});
    auto& field = Find<QLineEdit>(window, "instructionTitle");
    QTest::keyClicks(&field, QStringLiteral("Assembly1 of the pump"));
    EXPECT_EQ(field.text(), QStringLiteral("Assembly1 of the pump"));
    EXPECT_EQ(window.Project().title, "Assembly1 of the pump");
}

TEST(PartNames, AreChangedInTheTreeAndKeepTheirSteps) {
    MainWindow window;
    window.ShowProject(FromAModel(), {});
    auto& rename = Find<QAction>(window, "renamePart");
    EXPECT_FALSE(rename.isEnabled()) << "Nothing is selected";
    auto* tree = window.findChild<instructor::desktop::ModelTree*>();
    tree->topLevelItem(0)->setSelected(true);
    ASSERT_TRUE(rename.isEnabled());
    rename.trigger();
    auto& dialog = Find<QInputDialog>(window, "partName");
    EXPECT_EQ(dialog.textValue(), QStringLiteral("Mirror1"));
    dialog.setTextValue(QStringLiteral(" Left plate "));
    dialog.accept();
    EXPECT_EQ(tree->topLevelItem(0)->text(0), QStringLiteral("Left plate"));
    EXPECT_EQ(FindNode(window.Project().model, "Mirror1")->name, "Left plate");
    EXPECT_EQ(window.Project().steps[0].parts, std::vector<std::string>{"Mirror1"});
    EXPECT_TRUE(window.isWindowModified());
    tree->topLevelItem(1)->setSelected(true);
    EXPECT_FALSE(rename.isEnabled()) << "Two parts cannot get one name";
}

TEST(EditMenu, SelectsTheWholeInstruction) {
    MainWindow window;
    auto project = FromAModel();
    project.steps[0].text = "First line\nSecond line\n\nLast line";
    window.ShowProject(project, {});
    window.show();
    auto& text = Find<QPlainTextEdit>(window, "stepText");
    text.setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&text] { return text.hasFocus(); }));
    Find<QAction>(window, "selectAll").trigger();
    EXPECT_EQ(text.textCursor().selectionEnd() - text.textCursor().selectionStart(), text.toPlainText().size());

    text.moveCursor(QTextCursor::Start);
    const QPoint place = text.cursorRect().center() + QPoint(4, 0);
    QTest::mouseDClick(text.viewport(), Qt::LeftButton, {}, place);
    EXPECT_EQ(text.textCursor().selectedText(), QStringLiteral("First")) << "Twice takes a word";
    QTest::mouseClick(text.viewport(), Qt::LeftButton, {}, place);
    EXPECT_EQ(text.textCursor().selectedText().size(), text.toPlainText().size()) << "Three times takes all";
}

TEST(HomeView, IsInTheMenu) {
    MainWindow window;
    window.ShowProject(FromAModel(), {});
    auto& view = window.findChild<instructor::desktop::ViewWidget*>()->View();
    const auto first = view.CameraNow();
    view.Turn(0.7, 0.4);
    ASSERT_NE(view.CameraNow().position, first.position);
    Find<QAction>(window, "homeView").trigger();
    EXPECT_EQ(view.CameraNow().position, first.position);
}

} // namespace
