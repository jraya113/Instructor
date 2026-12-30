#include "main_window.hpp"
#include "instructor/core/project_file.hpp"
#include "media_list.hpp"
#include "step_editor.hpp"
#include "test_files.hpp"
#include "view_widget.hpp"

#include <QAction>
#include <QApplication>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QSurfaceFormat>
#include <QTreeWidget>
#include <QVTKOpenGLNativeWidget.h>

#include <fstream>

namespace {

using instructor::core::Project;
using instructor::desktop::MainWindow;
using instructor::desktop::ViewWidget;
using instructor::test::Box;
using instructor::test::TestFolder;

Project TwoParts() {
    Project project;
    project.title = "Stand";
    project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}}, {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    return project;
}

template <typename Widget>
Widget& Find(MainWindow& window, const char* name) {
    auto* found = window.findChild<Widget*>(QString::fromLatin1(name));
    EXPECT_NE(found, nullptr) << name;
    return *found;
}

void Click(MainWindow& window, const char* name) {
    Find<QPushButton>(window, name).click();
}

TEST(Desktop, SliderAndBoxesReachTheView) {
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    auto& view = window.findChild<ViewWidget*>()->View();
    Find<QSlider>(window, "explosion").setValue(500);
    EXPECT_DOUBLE_EQ(view.Explosion(), 0.5);
    window.findChild<QTreeWidget*>()->topLevelItem(1)->setCheckState(0, Qt::Unchecked);
    EXPECT_TRUE(view.IsHidden("Post"));
    EXPECT_FALSE(view.IsHidden("Plate"));
}

TEST(Desktop, StepsAreEditedSavedAndOpenedAgain) {
    const TestFolder folder;
    const auto file = folder / "stand.winst";
    {
        MainWindow window;
        window.ShowProject(TwoParts(), {});
        EXPECT_FALSE(window.isWindowModified());
        Click(window, "addStep");
        emit Find<QLineEdit>(window, "stepTitle").textEdited(QStringLiteral("Plate"));
        Click(window, "addStep");
        emit Find<QLineEdit>(window, "stepTitle").textEdited(QStringLiteral("Post"));
        window.findChild<QTreeWidget*>()->topLevelItem(1)->setSelected(true);
        Click(window, "addParts");
        Click(window, "addTool");
        Click(window, "addNote");
        EXPECT_TRUE(window.isWindowModified());

        auto& view = window.findChild<ViewWidget*>()->View();
        Find<QAction>(window, "followSteps").trigger();
        EXPECT_FALSE(view.IsHidden("Post")) << "The second step adds it";
        Find<QListWidget>(window, "steps").setCurrentRow(0);
        EXPECT_TRUE(view.IsHidden("Post"));

        ASSERT_EQ(window.SaveTo(QString::fromStdU16String(file.u16string())), QString());
        EXPECT_FALSE(window.isWindowModified());
    }
    const auto loaded = instructor::core::LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    ASSERT_EQ(loaded.value.steps.size(), 2U);
    EXPECT_EQ(loaded.value.steps[0].title, "Plate");
    EXPECT_EQ(loaded.value.steps[1].parts, (std::vector<std::string>{"Post"}));
    EXPECT_EQ(loaded.value.steps[1].tools.size(), 1U);
    EXPECT_EQ(loaded.value.steps[1].notes.size(), 1U);

    MainWindow again;
    again.ShowProject(loaded.value, QStringLiteral("stand.winst"));
    EXPECT_EQ(Find<QListWidget>(again, "steps").count(), 2);
    EXPECT_FALSE(again.isWindowModified()) << "Showing a project is no change";
}

TEST(Desktop, PicturesAreAddedAndRemoved) {
    const TestFolder folder;
    const auto path = [&folder](const char* name) { return QString::fromStdU16String((folder / name).u16string()); };
    QImage picture(40, 30, QImage::Format_RGB888);
    picture.fill(Qt::red);
    ASSERT_TRUE(picture.save(path("red part.png")));
    ASSERT_TRUE(picture.save(path("wrong name.jpg"), "PNG"));
    std::ofstream(folder / "text.png") << "no picture";

    MainWindow window;
    window.ShowProject(TwoParts(), {});
    auto& media = *window.findChild<instructor::desktop::MediaList*>();
    EXPECT_FALSE(media.AddFile(path("red part.png")).isEmpty()) << "There is no step yet";
    Click(window, "addStep");
    EXPECT_EQ(media.AddFile(path("red part.png")), QString());
    EXPECT_EQ(media.AddFile(path("wrong name.jpg")), QString());
    EXPECT_FALSE(media.AddFile(path("text.png")).isEmpty());
    const auto& project = window.Project();
    ASSERT_EQ(project.steps[0].attachments.size(), 2U);
    EXPECT_EQ(project.steps[0].attachments[0].media, "red_part.png");
    EXPECT_EQ(project.steps[0].attachments[0].caption, "red part");
    EXPECT_EQ(project.media.size(), 1U) << "Both files have the same bytes";

    auto& list = Find<QListWidget>(window, "pictures");
    list.item(0)->setText(QStringLiteral("The red side"));
    EXPECT_EQ(project.steps[0].attachments[0].caption, "The red side");
    list.setCurrentRow(0);
    Click(window, "removePicture");
    EXPECT_EQ(project.media.size(), 1U) << "The other one still uses it";
    list.setCurrentRow(0);
    Click(window, "removePicture");
    EXPECT_TRUE(project.media.empty());
}

TEST(Desktop, APartBelongsToOneStep) {
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    window.findChild<QTreeWidget*>()->topLevelItem(1)->setSelected(true);
    Click(window, "addStep");
    Click(window, "addParts");
    Click(window, "addStep");
    Click(window, "addParts");
    EXPECT_TRUE(window.Project().steps[0].parts.empty());
    EXPECT_EQ(window.Project().steps[1].parts.size(), 1U);
    Click(window, "moveUp");
    EXPECT_EQ(window.Project().steps[0].parts.size(), 1U);
}

} // namespace

int main(int argc, char* argv[]) {
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
