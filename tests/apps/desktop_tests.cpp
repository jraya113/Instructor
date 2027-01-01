#include "main_window.hpp"
#include "cable_page.hpp"
#include "drawing_pages.hpp"
#include "feedback_page.hpp"
#include "instructor/core/project_file.hpp"
#include "instructor/media/wav.hpp"
#include "flexible_page.hpp"
#include "media_list.hpp"
#include "model_tree.hpp"
#include "pdf_export.hpp"
#include "share_dialog.hpp"
#include "step_editor.hpp"
#include "step_sheet.hpp"
#include "test_files.hpp"
#include "station_dialog.hpp"
#include "step_editor.hpp"
#include "tool_dialog.hpp"
#include "view_widget.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QSurfaceFormat>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextDocument>
#include <QToolButton>
#include <QStatusBar>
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
Widget& Find(QWidget& window, const char* name) {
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
    window.findChild<instructor::desktop::ModelTree*>()->topLevelItem(1)->setCheckState(0, Qt::Unchecked);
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
        window.findChild<instructor::desktop::ModelTree*>()->topLevelItem(1)->setSelected(true);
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

TEST(Desktop, KeepsTheMeasurementOfACheckWhoseTextChanges) {
    auto project = TwoParts();
    instructor::core::Question height;
    height.id = "height";
    height.kind = instructor::core::AnswerKind::Measure;
    height.min = 4.9;
    project.AddStep(0).notes = {{instructor::core::NoteKind::Info, "Look"}, {instructor::core::NoteKind::Check, "Height", height}};
    MainWindow window;
    window.ShowProject(project, {});
    Find<QTableWidget>(window, "notes").item(1, 1)->setText(QStringLiteral("Height of the post"));
    const auto& notes = window.Project().steps[0].notes;
    ASSERT_EQ(notes.size(), 2U);
    EXPECT_EQ(notes[0].question, std::nullopt);
    EXPECT_EQ(notes[1].text, "Height of the post");
    EXPECT_EQ(notes[1].question, height);
}

TEST(Desktop, ChangesWhatAChecklistAndACheckAskFor) {
    auto project = TwoParts();
    project.AddStep(0).notes = {{instructor::core::NoteKind::Info, "Height"}};
    MainWindow window;
    window.ShowProject(project, {});
    window.SetChecklists({}, {});
    EXPECT_FALSE(window.isWindowModified()) << "Nothing is different";
    auto& notes = Find<QTableWidget>(window, "notes");
    notes.selectRow(0);
    instructor::core::Question height;
    height.kind = instructor::core::AnswerKind::Measure;
    height.min = 4.9;
    window.findChild<instructor::desktop::StepEditor*>()->SetQuestion(height);
    EXPECT_TRUE(window.isWindowModified());
    const auto& note = window.Project().steps[0].notes.at(0);
    EXPECT_EQ(note.kind, instructor::core::NoteKind::Check);
    ASSERT_TRUE(note.question);
    EXPECT_FALSE(note.question->id.empty()) << "Records refer to it";
    EXPECT_TRUE(notes.item(0, 2)->text().contains(QStringLiteral("4.9")));
    window.findChild<instructor::desktop::StepEditor*>()->SetQuestion(std::nullopt);
    EXPECT_FALSE(window.Project().steps[0].notes.at(0).question);

    instructor::core::Checklist last;
    last.id = "last";
    window.SetChecklists({last}, {false, true});
    EXPECT_EQ(window.Project().checklists.size(), 1U);
    EXPECT_FALSE(window.Project().shiftChecklists.atStart);
}

TEST(Desktop, ObeysSpokenCommands) {
    using instructor::voice::ParseSpeech;
    MainWindow window;
    EXPECT_FALSE(window.Obey(ParseSpeech("Next step.")).isEmpty()) << "Nothing is open";
    window.ShowProject(TwoParts(), {});
    EXPECT_FALSE(window.Obey(ParseSpeech("Write hello.")).isEmpty()) << "There is no step";
    for (const char* said : {"Add a step called mount the plate.", "Write turn in both screws.", "Write Then tighten them.", "Add a step.",
                             "Set the title to Post.", "Add tool torque wrench, 25 newton meters.", "Add a warning: Wear gloves.", "Go back.",
                             "Add a check: The plate is flat.", "Whole model.", "Turn left.", "Step 9."}) {
        EXPECT_EQ(window.Obey(ParseSpeech(said)), QString()) << said;
    }
    const auto& steps = window.Project().steps;
    ASSERT_EQ(steps.size(), 2U);
    EXPECT_EQ(steps[0].title, "Mount the plate");
    EXPECT_EQ(steps[0].text, "Turn in both screws. Then tighten them.");
    ASSERT_EQ(steps[0].notes.size(), 1U);
    EXPECT_EQ(steps[0].notes[0].kind, instructor::core::NoteKind::Check);
    EXPECT_EQ(steps[1].title, "Post");
    EXPECT_EQ(steps[1].tools, (std::vector<instructor::core::Tool>{{"Torque wrench", "25 Nm", 1, "torque_wrench_5_to_25_Nm.jpg"}}))
        << "With its picture from the library";
    EXPECT_EQ(window.Project().media.count("torque_wrench_5_to_25_Nm.jpg"), 1U);
    EXPECT_EQ(steps[1].notes, (std::vector<instructor::core::Note>{{instructor::core::NoteKind::Warning, "Wear gloves."}}));
    EXPECT_EQ(Find<QListWidget>(window, "steps").currentRow(), 0) << "There is no step 9";
    EXPECT_FALSE(window.Obey(ParseSpeech("Show tools.")).isEmpty()) << "This is for operators";
}

TEST(Desktop, DrawingsGoToStepsAndIntoAPdf) {
    using instructor::core::MediaKind;
    const TestFolder folder;
    const auto write = [&folder](const char* name, const std::string& content) {
        std::ofstream(folder / name, std::ios::binary) << content;
        return QString::fromStdU16String((folder / name).u16string());
    };
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    Click(window, "addStep");
    auto& media = window.findChild<instructor::desktop::StepEditor*>()->Media();
    QString remark;
    const auto dxf = write("plan.dxf", "0\nSECTION\n2\nENTITIES\n0\nLINE\n8\n0\n10\n0\n20\n0\n11\n90\n21\n50\n0\nTEXT\n8\n0\n10\n5\n20\n5\n40\n3\n1\nM6\n0\nHATCH\n8\n0\n0\nENDSEC\n0\nEOF\n");
    EXPECT_EQ(media.AddFile(dxf, true, &remark), QString());
    EXPECT_FALSE(remark.isEmpty()) << "The hatch is left out";
    EXPECT_FALSE(media.AddFile(write("bad.pdf", "%PDF-1.7")).isEmpty());
    EXPECT_FALSE(media.AddFile(write("sound.mp3", "ID3 and more bytes"), true).isEmpty()) << "A sound is no drawing";
    const auto& project = window.Project();
    ASSERT_EQ(project.steps[0].attachments.size(), 1U);
    EXPECT_EQ(project.steps[0].attachments[0].kind, MediaKind::Drawing);
    EXPECT_EQ(project.steps[0].attachments[0].media, "plan.svg");

    auto printed = project;
    printed.steps[0].text = QString(QStringLiteral("One more line of text.\n")).repeated(100).toStdString();
    printed.AddStep(1).title = "Second";
    const QString pdf = QString::fromStdU16String((folder / "out.pdf").u16string());
    ASSERT_EQ(instructor::desktop::ExportPdf(printed, {}, pdf, {}), QString());
    std::ifstream file(folder / "out.pdf", std::ios::binary);
    const std::string bytes(std::istreambuf_iterator<char>(file), {});
    const instructor::shared::DrawingPages pages(bytes);
    EXPECT_GE(pages.Count(), 6) << "The start, a long step on some pages, a step and a drawing";
    const QImage last = pages.Render(pages.Count(), 800);
    bool hasInk = false;
    for (int x = 0; x < last.width(); ++x) {
        hasInk = hasInk || last.pixelColor(x, last.height() / 2).lightness() < 128;
    }
    EXPECT_TRUE(hasInk) << "The line of the drawing";
    EXPECT_FALSE(instructor::desktop::ExportPdf(printed, {}, QStringLiteral("/no/such/folder/out.pdf"), {}).isEmpty());
}

TEST(Desktop, PutsTheFinishedProductOnTheCover) {
    const TestFolder folder;
    auto project = TwoParts();
    project.AddStep(0).title = "First";
    std::vector<QImage> views(2, QImage(100, 100, QImage::Format_RGB888));
    views[0].fill(Qt::red);
    views[1].fill(Qt::blue);
    ASSERT_EQ(instructor::desktop::ExportPdf(project, views, QString::fromStdU16String((folder / "out.pdf").u16string()), {}), QString());
    std::ifstream file(folder / "out.pdf", std::ios::binary);
    const instructor::shared::DrawingPages pages(std::string(std::istreambuf_iterator<char>(file), {}));
    ASSERT_EQ(pages.Count(), 2);
    const auto colorOn = [&pages](int page) {
        const QImage sheet = pages.Render(page, 800);
        return sheet.pixelColor(sheet.width() / 4, sheet.height() / 2);
    };
    EXPECT_GT(colorOn(1).blue(), colorOn(1).red());
    EXPECT_GT(colorOn(2).red(), colorOn(2).blue());
}

TEST(Desktop, ReadOnlyAndChangedFilesAreNoticed) {
    namespace fs = std::filesystem;
    constexpr auto kWrite = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
    const TestFolder folder;
    const auto file = folder / "stand.winst";
    const auto path = QString::fromStdU16String(file.u16string());
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    EXPECT_FALSE(window.HasChangedOnDisk()) << "It has no file yet";
    ASSERT_EQ(window.SaveTo(path), QString());
    EXPECT_FALSE(window.HasChangedOnDisk());
    EXPECT_FALSE(window.windowTitle().contains(QStringLiteral("read-only")));
    EXPECT_TRUE(window.windowTitle().endsWith(QStringLiteral(" — Spark Assembler")));

    auto other = TwoParts();
    other.title = "Stand of someone else";
    ASSERT_TRUE(instructor::core::SaveProject(other, file));
    EXPECT_TRUE(window.HasChangedOnDisk());

    fs::permissions(file, kWrite, fs::perm_options::remove);
    window.ShowProject(TwoParts(), path);
    EXPECT_TRUE(window.windowTitle().contains(QStringLiteral("read-only")));
    EXPECT_FALSE(Find<QAction>(window, "save").isEnabled());
    EXPECT_FALSE(window.SaveTo(path).isEmpty());

    const auto copy = QString::fromStdU16String((folder / "copy.winst").u16string());
    EXPECT_EQ(window.SaveTo(copy), QString());
    EXPECT_TRUE(Find<QAction>(window, "save").isEnabled()) << "The copy can be written";
    fs::permissions(file, fs::perms::owner_write, fs::perm_options::add); // So that the folder can be deleted
}

TEST(Desktop, PlayingAStepEndsWithThePartsInPlace) {
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    EXPECT_FALSE(Find<QAction>(window, "playStep").isEnabled()) << "There is no step";
    window.findChild<instructor::desktop::ModelTree*>()->topLevelItem(1)->setSelected(true);
    Click(window, "addStep");
    Click(window, "addParts");
    auto* scene = window.findChild<ViewWidget*>()->View().Renderer();
    const double inPlace = scene->ComputeVisiblePropBounds()[5];
    Find<QAction>(window, "playStep").trigger();
    EXPECT_GT(scene->ComputeVisiblePropBounds()[5], inPlace + 1.0);
    QTest::qWait(1800);
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[5], inPlace, 1e-6);
}

TEST(Desktop, AFlexiblePartArrivesAndThenChangesItsShape) {
    auto project = TwoParts();
    // The post lies down along x at the end of the step, where it is beside the plate.
    project.flexible["Post"].line = {{22.5, 22.5, 5}, {22.5, 22.5, 15}, {22.5, 22.5, 25}, {22.5, 22.5, 35}};
    auto& step = project.AddStep(0);
    step.parts = {"Plate", "Post"};
    step.shapes["Post"] = {{.installed = true}, {.points = {{22.5, 22.5, 7.5}, {52.5, 22.5, 7.5}}}};
    MainWindow window;
    window.ShowProject(std::move(project), {});
    auto* scene = window.findChild<ViewWidget*>()->View().Renderer();
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[5], 35.0, 0.1) << "The whole model is as designed";
    Find<QAction>(window, "followSteps").trigger();
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[1], 52.5, 0.1) << "The step shows its last shape";
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[5], 10.0, 0.1);
    Find<QAction>(window, "playStep").trigger();
    EXPECT_GT(scene->ComputeVisiblePropBounds()[5], 34.9) << "The post arrives upright";
    EXPECT_TRUE(QTest::qWaitFor([&] { return scene->ComputeVisiblePropBounds()[5] < 10.1; }, 6000));
}

TEST(Desktop, TheAuthorBendsAPartInTheView) {
    auto project = TwoParts();
    project.flexible["Post"].line = {{22.5, 22.5, 5}, {22.5, 22.5, 15}, {22.5, 22.5, 25}, {22.5, 22.5, 35}};
    project.AddStep(0);
    MainWindow window;
    window.ShowProject(std::move(project), {});
    Find<QListWidget>(window, "steps").setCurrentRow(0);
    window.findChild<instructor::desktop::ModelTree*>()->topLevelItem(1)->setSelected(true);
    auto& page = *window.findChild<instructor::desktop::FlexiblePage*>();
    auto& view = *window.findChild<ViewWidget*>();
    auto* scene = view.View().Renderer();
    ASSERT_EQ(page.Part(), "Post");
    emit Find<QDockWidget>(window, "flexiblePanel").visibilityChanged(true); // The author opens the panel.
    for (auto* action : Find<QToolButton>(window, "addShape").menu()->actions()) {
        if (action->text() == "Straight") {
            action->trigger();
        }
    }
    ASSERT_EQ(window.Project().steps[0].shapes.at("Post").size(), 1U);
    EXPECT_TRUE(window.isWindowModified());
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[5], 35.0, 0.1);
    ASSERT_EQ(page.Points().size(), 3U);
    emit view.pointPressed(1);
    emit view.pointDragged(1, {42.5, 22.5, 7.5}, false);
    emit view.pointDragged(2, {62.5, 22.5, 7.5}, false);
    emit view.pointDragged(0, {22.5, 22.5, 7.5}, false);
    emit view.pointDropped();
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[1], 52.5, 0.1) << "The post lies down, and keeps its length";
    emit Find<QDockWidget>(window, "flexiblePanel").visibilityChanged(false);
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[5], 35.0, 0.1) << "The view shows the model again";
}

TEST(Desktop, TheAuthorDrawsACableAndBendsIt) {
    const TestFolder folder;
    auto project = TwoParts();
    project.AddStep(0);
    MainWindow window;
    window.ShowProject(std::move(project), {});
    Find<QListWidget>(window, "steps").setCurrentRow(0);
    auto& tree = *window.findChild<instructor::desktop::ModelTree*>();
    auto& page = *window.findChild<instructor::desktop::CablePage*>();
    auto& view = *window.findChild<ViewWidget*>();
    auto* scene = view.View().Renderer();
    emit Find<QDockWidget>(window, "cablePanel").visibilityChanged(true); // The author opens the panel.
    Click(window, "newCable");
    emit view.placeClicked({10, 10, 5}, {0, 0, 1});
    EXPECT_EQ(window.Project().model.roots.size(), 2U);
    emit view.placeClicked({90, 10, 5}, {0, 0, 1});
    ASSERT_EQ(window.Project().model.roots.size(), 3U);
    EXPECT_TRUE(window.isWindowModified());
    EXPECT_EQ(window.statusBar()->currentMessage(), QStringLiteral("3 parts"));
    ASSERT_EQ(tree.topLevelItemCount(), 3);
    EXPECT_TRUE(tree.topLevelItem(2)->isSelected());
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[1], 90.0, 0.01);
    emit view.pointPressed(1);
    emit view.pointDragged(1, {120, 10, 8}, false);
    emit view.pointDropped();
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[1], 120.0, 0.01) << "The view follows the points";
    ASSERT_FALSE(page.Points().empty());
    const auto id = page.Cable();
    Click(window, "drawCable"); // It is ready.
    Click(window, "addParts");
    EXPECT_EQ(window.Project().steps[0].parts, std::vector{id});
    emit Find<QDockWidget>(window, "cablePanel").visibilityChanged(false);
    EXPECT_EQ(window.findChild<instructor::desktop::FlexiblePage*>()->Part(), id) << "It can get shapes like any flexible part";

    const auto file = folder / "stand.winst";
    ASSERT_EQ(window.SaveTo(QString::fromStdU16String(file.u16string())), QString());
    const auto loaded = instructor::core::LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.flexible, window.Project().flexible);
    EXPECT_EQ(loaded.value.model.roots.back().name, "Cable 1");

    Click(window, "removeCable");
    EXPECT_EQ(tree.topLevelItemCount(), 2);
    EXPECT_TRUE(window.Project().steps[0].parts.empty());
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[1], 50.0, 0.01);
}

TEST(Desktop, TheAuthorChoosesFromWhereAPartComes) {
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    window.findChild<instructor::desktop::ModelTree*>()->topLevelItem(1)->setSelected(true);
    Click(window, "addStep");
    Click(window, "addParts");
    auto& arrival = Find<QComboBox>(window, "arrival");
    EXPECT_FALSE(arrival.isEnabled()) << "No part is selected";
    auto& parts = Find<QListWidget>(window, "stepParts");
    parts.item(0)->setSelected(true);
    ASSERT_TRUE(arrival.isEnabled());
    EXPECT_EQ(arrival.currentIndex(), 0) << "Automatic";

    auto* scene = window.findChild<ViewWidget*>()->View().Renderer();
    const double inPlace = scene->ComputeVisiblePropBounds()[1];
    const int right = arrival.findText(QStringLiteral("right"), Qt::MatchContains);
    arrival.setCurrentIndex(right);
    emit arrival.activated(right);
    const auto& step = window.Project().steps[0];
    EXPECT_EQ(step.arrivals.at("Post"), (instructor::core::Direction{1, 0, 0}));
    EXPECT_GT(scene->ComputeVisiblePropBounds()[1], inPlace + 1.0) << "It is shown at once";

    parts.clearSelection();
    parts.item(0)->setSelected(true);
    EXPECT_EQ(arrival.currentIndex(), right);
    arrival.setCurrentIndex(0);
    emit arrival.activated(0);
    EXPECT_TRUE(step.arrivals.empty());
}

TEST(Desktop, FastenersComeFromThePartsOnce) {
    auto project = TwoParts();
    project.model.roots.push_back({"", "M6 x 20 screw:1", Box(1, 1, 1), std::nullopt, {}});
    AssignIdsFromNames(project.model);
    MainWindow window;
    window.ShowProject(std::move(project), {});
    Click(window, "addStep");
    window.findChild<instructor::desktop::ModelTree*>()->selectAll();
    Click(window, "addParts");
    Click(window, "fillFasteners");
    Click(window, "fillFasteners");
    EXPECT_EQ(window.Project().steps[0].fasteners, (std::vector<instructor::core::Fastener>{{"screw", "M6 x 20", "", 1}}));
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

    auto& list = Find<QListWidget>(window, "media");
    list.item(0)->setText(QStringLiteral("The red side"));
    EXPECT_EQ(project.steps[0].attachments[0].caption, "The red side");
    list.setCurrentRow(0);
    Click(window, "removeMedia");
    EXPECT_EQ(project.media.size(), 1U) << "The other one still uses it";
    list.setCurrentRow(0);
    Click(window, "removeMedia");
    EXPECT_TRUE(project.media.empty());
}

TEST(Desktop, ToolsHavePictures) {
    const TestFolder folder;
    const auto path = [&folder](const char* name) { return QString::fromStdU16String((folder / name).u16string()); };
    QImage picture(40, 30, QImage::Format_RGB888);
    picture.fill(Qt::red);
    ASSERT_TRUE(picture.save(path("wrench.png")));
    std::ofstream(folder / "text.png") << "no picture";

    MainWindow window;
    window.ShowProject(TwoParts(), {});
    Click(window, "addStep");
    auto& steps = *window.findChild<instructor::desktop::StepEditor*>();
    EXPECT_FALSE(steps.SetToolPicture(path("wrench.png")).isEmpty()) << "There is no tool yet";
    Click(window, "addTool");
    auto& tools = Find<QTableWidget>(window, "tools");
    tools.selectRow(0);
    EXPECT_FALSE(steps.SetToolPicture(path("text.png")).isEmpty());
    EXPECT_EQ(steps.SetToolPicture(path("wrench.png")), QString());
    const auto& project = window.Project();
    EXPECT_EQ(project.steps[0].tools[0].picture, "wrench.png");
    EXPECT_EQ(project.media.size(), 1U);
    tools.item(0, 0)->setText(QStringLiteral("Wrench"));
    EXPECT_EQ(project.steps[0].tools[0].name, "Wrench");
    EXPECT_EQ(project.steps[0].tools[0].picture, "wrench.png") << "Editing the name keeps the picture";
    EXPECT_EQ(steps.SetToolPicture({}), QString());
    EXPECT_TRUE(project.steps[0].tools[0].picture.empty());
    EXPECT_TRUE(project.media.empty());
}

TEST(Desktop, EveryToolOfTheLibraryHasAPicture) {
    for (const auto& kind : instructor::tools::ToolKinds()) {
        for (const auto& size : kind.sizes) {
            QImage picture;
            EXPECT_TRUE(picture.loadFromData(instructor::desktop::PictureOfTool({kind.id, size}))) << kind.id << ' ' << size;
        }
    }
    instructor::desktop::ToolDialog dialog(nullptr);
    Find<QListWidget>(dialog, "toolKinds").setCurrentRow(1);
    Find<QComboBox>(dialog, "toolSizes").setCurrentIndex(2);
    EXPECT_EQ(dialog.Choice(), (instructor::tools::ToolChoice{"hex_bit", "3 mm"}));
}

TEST(Share, IsOffUntilTheButtonAndStopsWithTheWindow) {
    QString published;
    instructor::desktop::ShareDialog dialog(
        [&published](const QString& folder) {
            published = folder;
            QDir().mkpath(folder);
            return QString();
        },
        [] { return instructor::share::NoteKeeper(); }, {{"This computer", "127.0.0.1"}}, nullptr); // On another network, Windows would ask about its firewall.
    dialog.show();
    EXPECT_TRUE(dialog.Address().isEmpty());
    EXPECT_TRUE(published.isEmpty());
    dialog.findChild<QPushButton*>("share")->click();
    EXPECT_TRUE(dialog.Address().startsWith("http://")) << dialog.Address().toStdString();
    EXPECT_FALSE(published.isEmpty());
    dialog.close();
    EXPECT_TRUE(dialog.Address().isEmpty());
}

TEST(Share, NetworksOfTheShopComeFirst) {
    using instructor::desktop::Adapter;
    using instructor::desktop::IsForDevicesNearby;
    const Adapter card{"Ethernet", "192.168.1.20", QNetworkInterface::Ethernet, "3C:7C:3F:12:34:56", false, 24};
    EXPECT_TRUE(IsForDevicesNearby(card));
    const auto with = [&card](auto change) {
        auto other = card;
        change(other);
        return IsForDevicesNearby(other);
    };
    EXPECT_TRUE(with([](auto& each) { each.type = QNetworkInterface::Wifi; }));
    EXPECT_FALSE(with([](auto& each) { each.type = QNetworkInterface::Virtual; }));
    EXPECT_FALSE(with([](auto& each) { each.name = "vEthernet (Default Switch)"; }));
    EXPECT_FALSE(with([](auto& each) { each.hardware = "00:ff:12:34:56:78"; })) << "Of OpenVPN, which Windows shows as Ethernet";
    EXPECT_FALSE(with([](auto& each) { each.isPointToPoint = true; }));
    EXPECT_FALSE(with([](auto& each) { each.prefixLength = 32; }));
    EXPECT_FALSE(with([](auto& each) { each.address = "169.254.3.4"; })) << "Nobody gave it an address";
}

TEST(Share, QrCodesHaveABorder) {
    const QImage code = instructor::desktop::QrCode(QStringLiteral("http://192.168.1.20:50123/k7m2abcdefgh/"), 2);
    ASSERT_FALSE(code.isNull());
    EXPECT_EQ(code.width(), code.height());
    EXPECT_EQ(code.pixelColor(7, 7), QColor(Qt::white));
    EXPECT_EQ(code.pixelColor(8, 8), QColor(Qt::black)) << "The corner of the first large square";
}

TEST(StepSheet, SaysWhichPartsTheModelDoesNotShow) {
    auto project = TwoParts();
    auto& step = project.AddStep(0);
    step.text = "Hold it.";
    const auto textOf = [&] {
        QTextDocument text;
        instructor::desktop::WriteStepText(project, 0, text);
        return text.toPlainText();
    };
    EXPECT_FALSE(textOf().contains(QStringLiteral("3D model")));
    EXPECT_TRUE(instructor::desktop::NotShownHtml(project).isEmpty()) << "For the first page of a PDF";
    project.model.notShown = {"Shaft:2 (version <80> mm)"};
    EXPECT_TRUE(textOf().contains(QStringLiteral("Caution: Not in the 3D model: Shaft:2 (version <80> mm).")));
    EXPECT_FALSE(instructor::desktop::NotShownHtml(project).isEmpty());
    MainWindow window;
    window.ShowProject(project, {});
    window.show();
    const auto& missing = Find<QLabel>(window, "notShown");
    EXPECT_EQ(missing.text(), QStringLiteral("1 part is not shown"));
    auto& notes = *window.findChild<instructor::desktop::FeedbackPage*>();
    const auto message = [&window] { return window.statusBar()->currentMessage(); };
    emit notes.counted(2);
    EXPECT_TRUE(message().startsWith("2 notes"));
    EXPECT_TRUE(missing.isVisible()) << "No message may hide it";
    emit notes.counted(1);
    EXPECT_TRUE(message().startsWith("1 note ")) << "One was answered";
    emit notes.counted(0);
    EXPECT_EQ(message(), QStringLiteral("2 parts"));
    window.statusBar()->showMessage("Saved");
    emit notes.counted(0);
    EXPECT_EQ(message(), QStringLiteral("Saved"));
    project.model.notShown.clear();
    window.ShowProject(project, {});
    EXPECT_FALSE(missing.isVisible());
}

TEST(StepSheet, ShowsTheModelAndGrowsWithTheText) {
    auto project = TwoParts();
    auto& step = project.AddStep(0);
    step.title = "Put on the <b>post</b>";
    step.text = "Hold it.";
    QImage view(1180, 700, QImage::Format_RGB888);
    view.fill(Qt::green);
    using instructor::desktop::MakeStepSheet;
    EXPECT_TRUE(MakeStepSheet(project, 1, view, QStringLiteral("Guide")).isNull()) << "There is no such step";

    // As in the dark look of Windows
    const QPalette before = QApplication::palette();
    QPalette dark = before;
    dark.setColor(QPalette::Text, Qt::white);
    dark.setColor(QPalette::WindowText, Qt::white);
    QApplication::setPalette(dark);
    const QImage small = MakeStepSheet(project, 0, view, QStringLiteral("Guide"));
    QApplication::setPalette(before);
    ASSERT_EQ(small.width(), 1920);
    EXPECT_EQ(small.pixelColor(600, small.height() - 100), QColor(Qt::green));
    bool isReadable = false;
    for (int y = 0; y < small.height(); ++y) {
        for (int x = 1300; x < small.width(); ++x) {
            isReadable = isReadable || small.pixelColor(x, y).lightness() < 100;
        }
    }
    EXPECT_TRUE(isReadable) << "The text on the right is dark";

    for (int i = 0; i < 60; ++i) {
        step.notes.push_back({instructor::core::NoteKind::Check, "Is it straight?"});
    }
    EXPECT_GT(MakeStepSheet(project, 0, view, QStringLiteral("Guide")).height(), 2 * small.height());
}

TEST(Desktop, ClipsAreKnownByTheirContent) {
    const TestFolder folder;
    const auto wav = instructor::media::MakeWav(std::vector<std::int16_t>(4800, 100), 48000, 1);
    ASSERT_TRUE(wav) << wav.error;
    std::ofstream(folder / "How to.dat", std::ios::binary) << wav.value;
    std::ofstream(folder / "clip.txt", std::ios::binary) << std::string("\0\0\0\x18" "ftypisom", 12) + std::string(100, 'x');

    MainWindow window;
    window.ShowProject(TwoParts(), {});
    Click(window, "addStep");
    auto& media = *window.findChild<instructor::desktop::MediaList*>();
    EXPECT_EQ(media.AddFile(QString::fromStdU16String((folder / "How to.dat").u16string())), QString());
    EXPECT_EQ(media.AddFile(QString::fromStdU16String((folder / "clip.txt").u16string())), QString());
    using instructor::core::MediaKind;
    EXPECT_EQ(window.Project().steps[0].attachments,
              (std::vector<instructor::core::Attachment>{{MediaKind::Audio, "How_to.wav", "How to"}, {MediaKind::Video, "clip.mp4", "clip"}}));
}

TEST(Desktop, APartBelongsToOneStep) {
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    window.findChild<instructor::desktop::ModelTree*>()->topLevelItem(1)->setSelected(true);
    Click(window, "addStep");
    Click(window, "addParts");
    Click(window, "addStep");
    Click(window, "addParts");
    EXPECT_TRUE(window.Project().steps[0].parts.empty());
    EXPECT_EQ(window.Project().steps[1].parts.size(), 1U);
    Click(window, "moveUp");
    EXPECT_EQ(window.Project().steps[0].parts.size(), 1U);
}

TEST(Desktop, TheAuthorMarksAFixture) {
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    auto& tree = *window.findChild<instructor::desktop::ModelTree*>();
    auto& mark = Find<QAction>(window, "fixture");
    EXPECT_FALSE(mark.isEnabled()) << "Nothing is selected";
    auto* plate = tree.topLevelItem(0);
    plate->setSelected(true);
    Click(window, "addStep");
    Click(window, "addParts");
    ASSERT_EQ(window.Project().steps[0].parts.size(), 1U);
    EXPECT_FALSE(mark.isChecked());

    window.setWindowModified(false);
    mark.trigger();
    EXPECT_EQ(window.Project().model.fixtures, (std::set<std::string>{"Plate"}));
    EXPECT_TRUE(window.Project().steps[0].parts.empty()) << "No step adds it any more";
    EXPECT_TRUE(window.isWindowModified());
    EXPECT_TRUE(mark.isChecked());
    EXPECT_EQ(plate->text(0), QStringLiteral("Plate (fixture)"));
    EXPECT_FALSE(Find<QPushButton>(window, "addParts").isEnabled());

    tree.topLevelItem(1)->setSelected(true);
    EXPECT_FALSE(mark.isChecked()) << "Only one of the two is a fixture";
    Click(window, "addParts");
    EXPECT_EQ(window.Project().steps[0].parts, std::vector<std::string>{"Post"});

    const auto project = window.Project();
    window.ShowProject(project, {});
    EXPECT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate (fixture)")) << "Also when it is opened again";
    tree.topLevelItem(0)->setSelected(true);
    mark.trigger();
    EXPECT_TRUE(window.Project().model.fixtures.empty());
    EXPECT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate"));
}

TEST(Desktop, TheAuthorHidesPartsInOneStep) {
    MainWindow window;
    window.ShowProject(TwoParts(), {});
    auto& view = window.findChild<ViewWidget*>()->View();
    auto& tree = *window.findChild<instructor::desktop::ModelTree*>();
    auto& menu = Find<QMenu>(window, "sightMenu");
    auto& normal = Find<QAction>(window, "sightNormal");
    auto& seeThrough = Find<QAction>(window, "sightSeeThrough");
    auto& hide = Find<QAction>(window, "sightHidden");
    tree.topLevelItem(0)->setSelected(true);
    EXPECT_FALSE(menu.isEnabled()) << "There is no step yet";
    Click(window, "addStep");
    Click(window, "addStep"); // This one adds the post.
    tree.SelectId(QStringLiteral("Post"));
    Click(window, "addParts");
    EXPECT_FALSE(hide.isEnabled()) << "The step has to show what it adds";
    EXPECT_TRUE(seeThrough.isEnabled());

    tree.SelectId(QStringLiteral("Plate"));
    EXPECT_TRUE(menu.isEnabled());
    EXPECT_TRUE(normal.isChecked());
    window.setWindowModified(false);
    hide.trigger();
    EXPECT_TRUE(window.isWindowModified());
    EXPECT_TRUE(hide.isChecked());
    EXPECT_EQ(window.Project().steps[1].hidden, (std::set<std::string>{"Plate"}));
    EXPECT_TRUE(view.IsHidden("Plate")) << "Also when the view showed the whole model before";
    EXPECT_FALSE(view.IsHidden("Post"));
    EXPECT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate (hidden in this step)"));
    EXPECT_EQ(tree.topLevelItem(0)->checkState(0), Qt::Checked) << "The box is only for this view";

    Find<QListWidget>(window, "steps").setCurrentRow(0);
    EXPECT_FALSE(view.IsHidden("Plate")) << "Only in the other step";
    EXPECT_TRUE(normal.isChecked());
    EXPECT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate"));

    Find<QListWidget>(window, "steps").setCurrentRow(1);
    EXPECT_TRUE(view.IsHidden("Plate"));
    seeThrough.trigger();
    EXPECT_FALSE(view.IsHidden("Plate"));
    EXPECT_TRUE(window.Project().steps[1].hidden.empty());
    EXPECT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate (see-through in this step)"));
    normal.trigger();
    EXPECT_TRUE(window.Project().steps[1].seeThrough.empty());
    EXPECT_EQ(tree.topLevelItem(0)->text(0), QStringLiteral("Plate"));
}

TEST(Desktop, DraggingAStepChangesTheOrder) {
    MainWindow window;
    auto project = TwoParts();
    project.steps.clear();
    for (const char* title : {"A", "B", "C"}) {
        project.AddStep(project.steps.size()).title = title;
    }
    window.ShowProject(std::move(project), {});
    auto& list = Find<QListWidget>(window, "steps");
    const auto titles = [&window] {
        std::string all;
        for (const auto& step : window.Project().steps) {
            all += step.title;
        }
        return all;
    };
    ASSERT_EQ(titles(), "ABC");
    // What the list does when a dragged step is dropped
    list.model()->moveRow({}, 0, {}, 3);
    EXPECT_EQ(titles(), "BCA");
    EXPECT_TRUE(list.item(0)->text().startsWith("1") && list.item(0)->text().endsWith("B")) << list.item(0)->text().toStdString();
    list.model()->moveRow({}, 2, {}, 1);
    EXPECT_EQ(titles(), "BAC");
    list.setCurrentRow(1);
    EXPECT_EQ(Find<QLineEdit>(window, "stepTitle").text(), "A");
}

TEST(Desktop, DividesTheWorkBetweenStations) {
    MainWindow window;
    auto project = TwoParts();
    project.steps.clear();
    for (const char* title : {"A", "B", "C"}) {
        project.AddStep(project.steps.size()).title = title;
    }
    window.ShowProject(std::move(project), {});
    auto& where = Find<QComboBox>(window, "where");
    EXPECT_FALSE(where.isEnabled()) << "There are no stations yet";

    instructor::desktop::StationDialog dialog({}, nullptr);
    dialog.AddStation();
    dialog.AddPlace();
    dialog.AddPlace();
    const auto stations = dialog.Stations();
    ASSERT_EQ(stations.size(), 1U);
    ASSERT_EQ(stations[0].places.size(), 2U);
    EXPECT_NE(stations[0].places[0].id, stations[0].places[1].id);

    auto& editor = *window.findChild<instructor::desktop::StepEditor*>();
    editor.SetStations(stations);
    ASSERT_EQ(where.count(), 4) << "Everyone, the station, and its places";
    auto& list = Find<QListWidget>(window, "steps");
    list.setCurrentRow(2);
    where.setCurrentIndex(3);
    emit where.activated(3);
    const auto& steps = window.Project().steps;
    EXPECT_EQ(steps[2].place, stations[0].places[1].id);
    EXPECT_TRUE(list.item(2)->text().contains("Place 2")) << list.item(2)->text().toStdString();
    editor.SetWaitsFor(steps[0].id, true);
    editor.SetWaitsFor(steps[1].id, true);
    EXPECT_EQ(steps[2].after.size(), 2U);
    Click(window, "moveUp"); // Now B comes after C.
    EXPECT_EQ(steps[1].after, (std::vector<std::string>{steps[0].id}));
    EXPECT_EQ(where.currentIndex(), 3);
    editor.SetStations({});
    EXPECT_TRUE(steps[1].station.empty() && steps[1].after.empty());
}

} // namespace

int main(int argc, char* argv[]) {
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    // ctest runs several of these programs at once. None may see the settings of another one.
    const QTemporaryDir settings;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
