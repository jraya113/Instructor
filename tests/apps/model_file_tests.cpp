// The link from an instruction to its model file, in the window. See docs/model_link.md.
#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/core/project_file.hpp"
#include "project_json.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "step_editor.hpp"
#include "spark/spark_files.hpp"
#include "test_files.hpp"

#include <QAction>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTest>

#include <filesystem>
#include <string>
#include <vector>

namespace {

using instructor::desktop::MainWindow;
using instructor::test::Box;
using instructor::test::TestFolder;
namespace fs = std::filesystem;
namespace io = spark3d::io;

/// A plate, and on it a post of this height. Without a height there is no post.
void SaveStand(const fs::path& file, double height) {
    io::AssemblyNode stand;
    stand.name = "Stand";
    io::AssemblyNode plate;
    plate.name = "Plate";
    plate.shape = Box(50, 50, 5);
    stand.children = {plate};
    if (height > 0) {
        io::AssemblyNode post;
        post.name = "Post";
        post.shape = Box(5, 5, height, {20, 20, 5});
        stand.children.push_back(post);
    }
    io::AssemblyDocument document;
    document.roots = {stand};
    ASSERT_TRUE(io::IoPipeline::ExportStep(document, file));
}

QString PathOf(const fs::path& file) {
    return QString::fromStdU16String(file.u16string());
}

/// Makes an instruction with two steps for the model, and saves it.
void SaveInstruction(const fs::path& model, const fs::path& file) {
    auto project = instructor::cad::OpenProject(model);
    ASSERT_TRUE(project) << project.error;
    project.value.AddStep(0).parts = {"Stand/Plate"};
    project.value.AddStep(1).parts = {"Stand/Post"};
    ASSERT_TRUE(instructor::core::SaveProject(project.value, file));
}

QMessageBox* Told(const MainWindow& window) {
    return window.findChild<QMessageBox*>(QStringLiteral("modelFile"));
}

bool SaysChanged(const MainWindow& window) {
    return !window.findChild<QLabel*>(QStringLiteral("modelChanged"))->isHidden();
}

QAction& Action(const MainWindow& window, const char* name) {
    return *window.findChild<QAction*>(QString::fromLatin1(name));
}

/// Waits until the window has compared the files.
bool HasCompared(const MainWindow& window) {
    return QTest::qWaitFor([&window] { return !window.statusBar()->currentMessage().startsWith(QStringLiteral("Comparing")); }, 20000);
}

void Open(MainWindow& window, const fs::path& file) {
    QString problem = QStringLiteral("not open");
    window.OpenFile(PathOf(file), [&problem](const QString& text) { problem = text; });
    ASSERT_TRUE(QTest::qWaitFor([&problem] { return problem.isEmpty(); }, 20000)) << problem.toStdString();
    ASSERT_TRUE(HasCompared(window));
}

TEST(ModelFile, AnUnchangedModelIsNotWorthAWord) {
    const TestFolder folder;
    SaveStand(folder / "stand.step", 30);
    SaveInstruction(folder / "stand.step", folder / "stand.winst");
    MainWindow window;
    Open(window, folder / "stand.winst");
    EXPECT_EQ(Told(window), nullptr);
    EXPECT_FALSE(SaysChanged(window));
    EXPECT_FALSE(window.isWindowModified());

    Action(window, "checkModel").trigger();
    ASSERT_TRUE(HasCompared(window));
    ASSERT_NE(Told(window), nullptr) << "Whoever asks gets an answer";
    EXPECT_TRUE(Told(window)->text().contains(QStringLiteral("the same"))) << Told(window)->text().toStdString();
}

TEST(ModelFile, AChangedModelIsTakenOverWithTheSteps) {
    const TestFolder folder;
    SaveStand(folder / "stand.step", 30);
    SaveInstruction(folder / "stand.step", folder / "stand.winst");
    SaveStand(folder / "stand.step", 40);
    MainWindow window;
    Open(window, folder / "stand.winst");
    ASSERT_NE(Told(window), nullptr);
    EXPECT_TRUE(Told(window)->informativeText().contains(QStringLiteral("Another shape: Post"))) << Told(window)->informativeText().toStdString();
    EXPECT_TRUE(SaysChanged(window));
    const auto height = [&window] { return instructor::test::BoundsOf(FindNode(window.Project().model, "Stand/Post")->shape).max.z; };
    EXPECT_NEAR(height(), 35.0, 1e-3) << "Nothing changes by itself";
    EXPECT_FALSE(window.isWindowModified());

    window.findChild<instructor::desktop::StepEditor*>()->GoTo(1);
    Told(window)->findChild<QPushButton*>(QStringLiteral("takeModel"))->click();
    EXPECT_NEAR(height(), 45.0, 1e-3);
    EXPECT_FALSE(SaysChanged(window));
    EXPECT_TRUE(window.isWindowModified());
    EXPECT_FALSE(window.HasChangedOnDisk());
    ASSERT_EQ(window.Project().steps.size(), 2U);
    EXPECT_EQ(window.Project().steps[1].parts, std::vector<std::string>{"Stand/Post"});
    EXPECT_EQ(window.findChild<instructor::desktop::StepEditor*>()->CurrentStep(), 1U);

    window.Undo();
    EXPECT_NEAR(height(), 35.0, 1e-3) << "The older model is back";
    EXPECT_FALSE(window.isWindowModified());
    EXPECT_TRUE(SaysChanged(window)) << "The file is still newer";
    window.Redo();
    EXPECT_NEAR(height(), 45.0, 1e-3);
    EXPECT_FALSE(SaysChanged(window));
    EXPECT_TRUE(window.isWindowModified());
    ASSERT_EQ(window.SaveTo(PathOf(folder / "stand.winst")), QString());

    MainWindow again;
    Open(again, folder / "stand.winst");
    EXPECT_EQ(Told(again), nullptr);
}

TEST(ModelFile, NotNowLeavesAllAsItWas) {
    const TestFolder folder;
    SaveStand(folder / "stand.step", 30);
    SaveInstruction(folder / "stand.step", folder / "stand.winst");
    SaveStand(folder / "stand.step", 0);
    MainWindow window;
    Open(window, folder / "stand.winst");
    ASSERT_NE(Told(window), nullptr);
    EXPECT_TRUE(Told(window)->informativeText().contains(QStringLiteral("Not there any more: Post")));
    Told(window)->findChild<QPushButton*>(QStringLiteral("keepModel"))->click();
    EXPECT_NE(FindNode(window.Project().model, "Stand/Post"), nullptr);
    EXPECT_TRUE(SaysChanged(window)) << "The status bar still says so";
    EXPECT_FALSE(window.isWindowModified());
    ASSERT_EQ(window.SaveTo(PathOf(folder / "stand.winst")), QString());

    MainWindow again;
    Open(again, folder / "stand.winst");
    EXPECT_NE(Told(again), nullptr) << "Saving does not hide the change";
}

TEST(ModelFile, AMissingModelKeepsTheLink) {
    const TestFolder folder;
    SaveStand(folder / "stand.step", 30);
    SaveInstruction(folder / "stand.step", folder / "stand.winst");
    fs::rename(folder / "stand.step", folder / "new stand.step");
    MainWindow window;
    Open(window, folder / "stand.winst");
    EXPECT_EQ(Told(window), nullptr);
    EXPECT_TRUE(window.statusBar()->currentMessage().contains(QStringLiteral("stand.step"))) << window.statusBar()->currentMessage().toStdString();
    ASSERT_EQ(window.SaveTo(PathOf(folder / "stand.winst")), QString());
    EXPECT_EQ(instructor::test::ProjectIn(folder / "stand.winst")["model"]["source"]["path"], "stand.step");

    window.LinkModelTo(PathOf(folder / "new stand.step"));
    ASSERT_TRUE(HasCompared(window));
    ASSERT_NE(Told(window), nullptr);
    EXPECT_TRUE(Told(window)->text().contains(QStringLiteral("the same")));
    EXPECT_TRUE(window.isWindowModified());
    ASSERT_EQ(window.SaveTo(PathOf(folder / "stand.winst")), QString());
    EXPECT_EQ(instructor::test::ProjectIn(folder / "stand.winst")["model"]["source"]["path"], "new stand.step");
}

TEST(ModelFile, AnInstructionWithoutALinkWorksAsBefore) {
    const TestFolder folder;
    SaveStand(folder / "stand.step", 30);
    SaveInstruction(folder / "stand.step", folder / "stand.winst");
    auto text = instructor::test::ProjectIn(folder / "stand.winst");
    text["model"].erase("source");
    instructor::test::Rewrite(folder / "stand.winst", text);
    SaveStand(folder / "stand.step", 40);
    MainWindow window;
    Open(window, folder / "stand.winst");
    EXPECT_EQ(Told(window), nullptr);
    EXPECT_FALSE(Action(window, "checkModel").isEnabled());
    EXPECT_TRUE(Action(window, "chooseModel").isEnabled());
    ASSERT_EQ(window.SaveTo(PathOf(folder / "stand.winst")), QString());
    EXPECT_FALSE(instructor::test::ProjectIn(folder / "stand.winst")["model"].contains("source"));
}

TEST(ModelFile, AVaultMayCorrectThePath) {
    const TestFolder folder;
    SaveStand(folder / "stand.step", 30);
    SaveInstruction(folder / "stand.step", folder / "stand.winst");
    MainWindow window;
    Open(window, folder / "stand.winst");
    fs::create_directories(folder / "Stands");
    fs::rename(folder / "stand.step", folder / "Stands" / "stand 2.step");
    auto text = instructor::test::ProjectIn(folder / "stand.winst");
    text["model"]["source"]["path"] = "Stands/stand 2.step";
    instructor::test::Rewrite(folder / "stand.winst", text);
    EXPECT_FALSE(window.HasChangedOnDisk()) << "Nobody changed the instruction";
    ASSERT_TRUE(window.Project().model.source);
    EXPECT_EQ(window.Project().model.source->file, folder / "Stands" / "stand 2.step");

    text["steps"][0]["title"] = "By someone else";
    instructor::test::Rewrite(folder / "stand.winst", text);
    EXPECT_TRUE(window.HasChangedOnDisk());
}

TEST(ModelFile, ATemporaryModelGetsNoLink) {
    const TestFolder folder;
    SaveStand(folder / "stand.step", 30);
    for (const bool isCopy : {true, false}) {
        MainWindow window;
        bool isOpen = false;
        window.OpenFile(PathOf(folder / "stand.step"), [&isOpen](const QString& problem) { isOpen = problem.isEmpty(); }, isCopy);
        ASSERT_TRUE(QTest::qWaitFor([&isOpen] { return isOpen; }, 20000));
        EXPECT_EQ(window.Project().model.source.has_value(), !isCopy);
    }
}

/// A layout as the main model, and an assembly of two shafts behind it
void SaveLayoutAndProduct(const fs::path& file) {
    using namespace instructor::test;
    Save(file, package::Kind::Part, {DocumentEntry(DocumentWith({Imported("Layout", "body_1", Box(9, 9, 9))}))});
    Save(package::AddressOf({file, "parts/Shaft"}), package::Kind::Part, {DocumentEntry(DocumentWith({Imported("Shaft", "body_1", Box(9, 9, 40))}))});
    const auto whole = DocumentWith({Component("Shaft:1", "body_1", "#parts/Shaft", {}), Component("Shaft:2", "body_2", "#parts/Shaft", {50, 0, 0})});
    Save(package::AddressOf({file, "parts/Whole"}), package::Kind::Assembly, {DocumentEntry(whole)});
}

TEST(ModelFile, AsksWhichModelOfAFileWithSeveral) {
    const TestFolder folder;
    SaveLayoutAndProduct(folder / "Stand.SPARK");
    for (const int choice : {0, 1}) {
        MainWindow window;
        window.OpenFile(PathOf(folder / "Stand.SPARK"));
        QInputDialog* question = nullptr;
        ASSERT_TRUE(QTest::qWaitFor([&] { return (question = window.findChild<QInputDialog*>(QStringLiteral("whichModel"))) != nullptr; }, 20000));
        ASSERT_EQ(question->comboBoxItems().size(), 2);
        EXPECT_EQ(question->textValue(), QStringLiteral("Whole (assembly)")) << "The assembly comes first";
        question->setTextValue(question->comboBoxItems().at(choice));
        question->accept();
        ASSERT_TRUE(QTest::qWaitFor([&window] { return !window.Project().model.roots.empty(); }, 20000));
        EXPECT_EQ(PartsOf(window.Project().model).size(), choice == 0 ? 2U : 1U);
        ASSERT_TRUE(window.Project().model.source);
        EXPECT_EQ(window.Project().model.source->document, choice == 0 ? "parts/Whole" : "");
    }
}

TEST(ModelFile, ACanceledQuestionLeavesTheInstruction) {
    const TestFolder folder;
    SaveLayoutAndProduct(folder / "Stand.SPARK");
    MainWindow window;
    window.OpenFile(PathOf(folder / "Stand.SPARK"));
    QInputDialog* question = nullptr;
    ASSERT_TRUE(QTest::qWaitFor([&] { return (question = window.findChild<QInputDialog*>(QStringLiteral("whichModel"))) != nullptr; }, 20000));
    question->reject();
    QTest::qWait(50);
    EXPECT_TRUE(window.Project().model.roots.empty());
    EXPECT_FALSE(window.isWindowModified());
}

} // namespace
