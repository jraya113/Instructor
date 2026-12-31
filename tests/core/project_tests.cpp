#include "instructor/core/project.hpp"
#include "instructor/core/project_file.hpp"
#include "test_files.hpp"

#include <fstream>
#include <iterator>

namespace {

using namespace instructor::core;
using instructor::test::BoundsOf;
using instructor::test::Box;
using instructor::test::TestFolder;

Project SmallProject() {
    Project project;
    project.title = "Pump \xC3\xA4"; // Also with letters beyond ASCII
    project.model.name = "Pump";
    project.model.file = "C:/secret folder/pump.step";
    project.model.roots = {{"", "Unit", {}, std::nullopt, {{"", "Plate", Box(10, 10, 1), Color{1.0, 0.5, 0.0}, {}}, {"", "Post", Box(1, 1, 5, {0, 0, 1}), std::nullopt, {}}}},
                           {"", "Lid", Box(10, 10, 1, {0, 0, 6}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    auto& first = project.AddStep(0);
    first.title = "Post";
    first.text = "Put the post on the plate.";
    first.parts = {"Unit/Post"};
    first.fasteners = {{"Socket head cap screw", "M6 x 45", "10 Nm", 2}};
    first.tools = {{"Torque wrench", "25 Nm", 1, {}}, {"Clamp", "", 2, "clamp.png"}};
    first.notes = {{NoteKind::Warning, "Wear gloves."}, {NoteKind::Check, "The post stands straight."}};
    first.attachments = {{MediaKind::Picture, "post.png", "The post"}, {MediaKind::Drawing, "post.pdf", "", 3}};
    first.arrivals = {{"Post", {0, -1, 0}}, {"Plate", {}}};
    auto& second = project.AddStep(1);
    second.title = "Lid";
    second.parts = {"Lid"};
    project.media["post.png"] = std::string("\x89PNG\0bytes", 10);
    return project;
}

TEST(Project, PartsAppearWithTheirStep) {
    const auto project = SmallProject();
    EXPECT_EQ(project.PartsStillMissing(0), (std::set<std::string>{"Lid"})) << "The plate is in no step, so it is there from the start";
    EXPECT_TRUE(project.PartsStillMissing(1).empty());
}

TEST(Project, AnAssemblyStandsForItsParts) {
    auto project = SmallProject();
    project.steps[1].parts = {"Unit"};
    project.steps[0].parts = {"Lid"};
    EXPECT_EQ(project.PartsStillMissing(0), (std::set<std::string>{"Unit/Plate", "Unit/Post"}));
    EXPECT_FALSE(IsInNode("Unit2/Post", "Unit"));
}

TEST(Project, MediaGetsSafeNamesOfItsOwn) {
    Project project;
    EXPECT_EQ(project.AddMedia("Seal 1.PNG", "a"), "Seal_1.PNG");
    EXPECT_EQ(project.AddMedia("seal 1.png", "b"), "seal_1-2.png") << "Windows takes both names for the same";
    EXPECT_EQ(project.AddMedia("other.png", "a"), "Seal_1.PNG") << "The same bytes";
    EXPECT_EQ(project.AddMedia("/folder/x", "c"), "_folder_x");
    EXPECT_EQ(project.AddMedia("...", "d"), "file");
    project.AddStep(0).attachments = {{MediaKind::Picture, "seal_1-2.png", ""}};
    project.RemoveUnusedMedia();
    EXPECT_EQ(project.media, (std::map<std::string, std::string>{{"seal_1-2.png", "b"}}));
}

TEST(Project, StepsMoveAndKeepTheirIds) {
    Project project;
    for (int i = 0; i < 4; ++i) {
        project.AddStep(99);
    }
    const auto order = [&project] {
        std::string ids;
        for (const auto& step : project.steps) {
            ids += step.id.back();
        }
        return ids;
    };
    project.MoveStep(0, 2);
    EXPECT_EQ(order(), "2314");
    project.MoveStep(3, 0);
    EXPECT_EQ(order(), "4231");
    project.MoveStep(0, 9);
    EXPECT_EQ(order(), "4231");
    project.RemoveStep(0);
    EXPECT_EQ(project.AddStep(0).id, "step-5") << "The ID of a step that is gone is not used again";
}

TEST(Project, PlaceholderStepsSkipTheUnitAroundEverything) {
    auto model = SmallProject().model;
    EXPECT_EQ(PlaceholderSteps(model).size(), 2U);
    model.roots.pop_back();
    const auto steps = PlaceholderSteps(model);
    ASSERT_EQ(steps.size(), 2U);
    EXPECT_EQ(steps[0].title, "Plate");
    EXPECT_EQ(steps[1].parts, (std::vector<std::string>{"Unit/Post"}));
}

TEST(ProjectFile, KeepsEverything) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    const auto project = SmallProject();
    const auto saved = SaveProject(project, file);
    ASSERT_TRUE(saved) << saved.error;
    const auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.title, project.title);
    EXPECT_EQ(loaded.value.steps, project.steps);
    EXPECT_EQ(loaded.value.media, project.media);
    EXPECT_EQ(loaded.value.nextStep, 3);
    EXPECT_EQ(loaded.value.model.file, "pump.step") << "The folder is nobody's business";
    const auto* plate = FindNode(loaded.value.model, "Unit/Plate");
    ASSERT_NE(plate, nullptr);
    EXPECT_EQ(plate->color, (Color{1.0, 0.5, 0.0}));
    EXPECT_NEAR(BoundsOf(FindNode(loaded.value.model, "Lid")->shape).max.z, 7.0, 1e-3);
}

TEST(ProjectFile, SavingTheSameAgainGivesTheSameBytes) {
    const TestFolder folder;
    const auto bytes = [&folder](const char* name) {
        std::ifstream in(folder / name, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    ASSERT_TRUE(SaveProject(SmallProject(), folder / "first.winst"));
    const auto loaded = LoadProject(folder / "first.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    ASSERT_TRUE(SaveProject(loaded.value, folder / "second.winst"));
    EXPECT_TRUE(bytes("first.winst") == bytes("second.winst")) << "A vault would see a change where there is none";
}

TEST(ProjectFile, NeverReplacesAReadOnlyFile) {
    namespace fs = std::filesystem;
    constexpr auto kWrite = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    EXPECT_FALSE(IsReadOnly(file)) << "There is no file yet";
    ASSERT_TRUE(SaveProject(SmallProject(), file));
    EXPECT_FALSE(IsReadOnly(file));
    const auto before = StateOf(file);
    fs::permissions(file, kWrite, fs::perm_options::remove);
    EXPECT_TRUE(IsReadOnly(file));
    auto changed = SmallProject();
    changed.title = "Changed";
    const auto saved = SaveProject(changed, file);
    EXPECT_FALSE(saved);
    EXPECT_NE(saved.error.find("read-only"), std::string::npos) << saved.error;
    EXPECT_EQ(StateOf(file), before);
    fs::permissions(file, fs::perms::owner_write, fs::perm_options::add); // So that the folder can be deleted
    EXPECT_TRUE(SaveProject(changed, file));
}

TEST(ProjectFile, RefusesWhatItCannotRead) {
    const TestFolder folder;
    EXPECT_FALSE(LoadProject(folder / "none.winst"));
    std::ofstream(folder / "text.winst") << "no project";
    EXPECT_FALSE(LoadProject(folder / "text.winst"));

    const auto file = folder / "pump.winst";
    ASSERT_TRUE(SaveProject(SmallProject(), file));
    std::filesystem::resize_file(file, std::filesystem::file_size(file) / 2);
    EXPECT_FALSE(LoadProject(file)) << "Half of a file";
}

} // namespace
