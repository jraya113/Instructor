#include "instructor/core/project.hpp"
#include "instructor/core/project_file.hpp"
#include "spark3d/package/package.hpp"
#include "spark3d/package/safe_file.hpp"
#include "test_files.hpp"

#include <array>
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

TEST(Project, KeepsItsLook) {
    const TestFolder folder;
    auto project = SmallProject();
    project.look = {"Verdana", 120, "#1f7a43", "", "#fffdf8", ""};
    ASSERT_TRUE(SaveProject(project, folder / "pump.winst"));
    const auto loaded = LoadProject(folder / "pump.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.look, project.look);

    const auto file = spark3d::package::Reader::OpenFile(folder / "pump.winst");
    ASSERT_TRUE(file);
    const auto text = file->Read("project.json").value_or("");
    EXPECT_NE(text.find("\"version\": 1"), std::string::npos) << "Older programs show the steps too, in the standard look";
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

/// Four steps: one for everyone, one for each side of station A, and one for station B
Project DividedProject() {
    auto project = SmallProject();
    project.stations = {{"a", "Station A", {{"l", "Left side"}, {"r", "Right side"}}}, {"b", "Station B", {}}};
    project.AddStep(2);
    project.AddStep(3);
    project.steps[1].station = "a";
    project.steps[1].place = "l";
    project.steps[2].station = "a";
    project.steps[2].place = "r";
    project.steps[3].station = "b";
    project.steps[3].after = {project.steps[2].id, project.steps[1].id, "step-99"};
    return project;
}

TEST(Project, EachPlaceHasItsSteps) {
    using Positions = std::vector<std::size_t>;
    auto project = DividedProject();
    EXPECT_EQ(project.StepsAt("", ""), (Positions{0, 1, 2, 3}));
    EXPECT_EQ(project.StepsAt("a", ""), (Positions{0, 1, 2}));
    EXPECT_EQ(project.StepsAt("a", "l"), (Positions{0, 1}));
    EXPECT_EQ(project.StepsAt("b", ""), (Positions{0, 3}));
    EXPECT_EQ(project.WhereOf(project.steps[0]), "");
    EXPECT_EQ(project.WhereOf(project.steps[1]), "Station A, Left side");
    EXPECT_EQ(project.WhereOf(project.steps[3]), "Station B");
    EXPECT_EQ(project.StepsBefore(3), (Positions{1, 2})) << "A step that is not there does not count";
    project.MoveStep(1, 2);
    EXPECT_EQ(project.StepsBefore(3), (Positions{1, 2}));
    project.RemoveStep(1);
    EXPECT_EQ(project.StepsBefore(2), (Positions{1}));
}

TEST(Project, StepsOfDifferentPeopleMayRunTogether) {
    Project project;
    for (int i = 0; i < 5; ++i) {
        project.AddStep(project.steps.size());
    }
    auto& steps = project.steps;
    EXPECT_FALSE(project.MayRunTogether(0, 4)) << "One person does all of them";
    const std::array places{"l", "r", "l", "r", ""};
    for (std::size_t i = 0; i < steps.size(); ++i) {
        steps[i].station = "a";
        steps[i].place = places[i];
    }
    EXPECT_TRUE(project.MayRunTogether(0, 1));
    EXPECT_TRUE(project.MayRunTogether(3, 0));
    EXPECT_FALSE(project.MayRunTogether(0, 2)) << "The same person";
    EXPECT_FALSE(project.MayRunTogether(1, 4)) << "The last step is for both";
    EXPECT_FALSE(project.MayRunTogether(1, 1));
    EXPECT_FALSE(project.MayRunTogether(1, 9));
    steps[3].after = {steps[2].id};
    EXPECT_FALSE(project.MayRunTogether(0, 3)) << "It waits for a step that comes after the first one";
    EXPECT_TRUE(project.MayRunTogether(1, 2));
    steps[1].station = "b";
    EXPECT_TRUE(project.MayRunTogether(1, 4)) << "Someone at another station";
    steps[2].station.clear();
    EXPECT_FALSE(project.MayRunTogether(1, 4)) << "The step between them is for everyone";
}

TEST(Project, StepsOfARemovedStationAreForEveryone) {
    auto project = DividedProject();
    project.SetStations({{"a", "New name", {{"r", "Right side"}}}});
    EXPECT_EQ(project.WhereOf(project.steps[1]), "New name");
    EXPECT_EQ(project.steps[1].place, "");
    EXPECT_EQ(project.WhereOf(project.steps[2]), "New name, Right side");
    EXPECT_EQ(project.steps[3].station, "");
    EXPECT_NE(RandomId(), RandomId());
    EXPECT_EQ(RandomId().size(), 16U);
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

std::string JsonOf(const std::filesystem::path& file) {
    return spark3d::package::Reader::OpenFile(file, nullptr)->Read("project.json").value();
}

// The program has another name now, but earlier versions and Spark Vault only take files with this one.
TEST(ProjectFile, KeepsTheOldNameOfTheProgramInTheFormat) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    ASSERT_TRUE(SaveProject(SmallProject(), file));
    EXPECT_NE(JsonOf(file).find("\"Instructor project\""), std::string::npos);
}

TEST(ProjectFile, HasVersion2OnlyWhenTheWorkIsDivided) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    ASSERT_TRUE(SaveProject(SmallProject(), file));
    EXPECT_NE(JsonOf(file).find("\"version\": 1"), std::string::npos);
    EXPECT_EQ(JsonOf(file).find("needs"), std::string::npos);

    auto project = DividedProject();
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"version\": 2"), std::string::npos);
    const auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.steps, project.steps);
    EXPECT_EQ(loaded.value.stations, project.stations);

    project.steps[3].after.clear();
    project.SetStations({});
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"version\": 1"), std::string::npos) << "Older programs can read it again";
}

TEST(ProjectFile, HasVersion2ForChecklistsAndMeasurements) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    Question height;
    height.id = RandomId();
    height.kind = AnswerKind::Measure;
    height.min = 4.9;
    height.max = 5.1;
    height.unit = "mm";
    height.gage = "CAL-14";

    auto measured = SmallProject();
    measured.steps[0].notes.push_back({NoteKind::Check, "Height of the post", height});
    ASSERT_TRUE(SaveProject(measured, file));
    EXPECT_NE(JsonOf(file).find("\"checklists\""), std::string::npos) << "Among the needs";
    auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.steps, measured.steps);

    auto inspected = SmallProject();
    inspected.stations = {{"a", "Station A", {}}};
    Checklist last;
    last.id = "checklist";
    last.title = "Final inspection";
    last.stations = {"a", "b"};
    height.text = "Height";
    last.Add(height);
    inspected.checklists = {last};
    ASSERT_TRUE(SaveProject(inspected, file));
    loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.checklists, inspected.checklists);
    inspected.SetStations(inspected.stations);
    EXPECT_EQ(inspected.checklists[0].stations, (std::vector<std::string>{"a"}));

    auto withoutShift = SmallProject();
    withoutShift.shiftChecklists.atStart = false;
    ASSERT_TRUE(SaveProject(withoutShift, file));
    EXPECT_NE(JsonOf(file).find("\"checklists\""), std::string::npos) << "An older Operator would ask all the same";
    loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.shiftChecklists, withoutShift.shiftChecklists);

    measured.steps[0].notes.back().kind = NoteKind::Info;
    ASSERT_TRUE(SaveProject(measured, file));
    EXPECT_NE(JsonOf(file).find("\"version\": 1"), std::string::npos) << "Only a check asks";
}

TEST(ProjectFile, HasVersion2ForFlexibleParts) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    auto project = SmallProject();
    project.flexible["Lid"] = {FlexibleKind::Sheet, {{0, 5, 6.5}, {10, 5, 6.5}}, Point{0, 1, 0}, std::nullopt, false, 12.5};
    project.flexible["Unit/Post"] = {FlexibleKind::Seal, {{0, 0, 1}, {0, 0, 6}, {0, 0, 1}}, std::nullopt, Point{1, 0, 0}, true, 0.0};
    project.steps[1].shapes["Lid"] = {{.name = "Rolled", .points = {{0, 0, 9}, {1, 0, 9}, {2, 0, 8}}, .up = Point{0, 0, 1}, .squeeze = 1.3, .held = 0.5}, {.installed = true}};
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"version\": 2"), std::string::npos);
    const auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.steps, project.steps);
    EXPECT_EQ(loaded.value.flexible, project.flexible);

    project.steps[1].shapes["Lid"][0].squeeze = 0.0;
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_FALSE(LoadProject(file)) << "Nothing can be pressed to no height at all";
}

TEST(ProjectFile, KeepsHowACableWasDrawn) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    auto project = SmallProject();
    auto& cable = project.flexible["Lid"];
    cable.line = {{0, 0, 0}, {5, 0, 0}, {10, 0, 0}};
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_EQ(JsonOf(file).find("drawn-cables"), std::string::npos) << "Older programs can open it";
    cable.drawn = {{{0, 0, 0}, {10, 0, 0}}, 6.5};
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"drawn-cables\""), std::string::npos) << "Trial 3 would drop the route";
    const auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.flexible, project.flexible);
    cable.drawn->diameter = 0.0;
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_FALSE(LoadProject(file));
}

TEST(ProjectFile, KeepsTheNeckOfAPlug) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    auto project = SmallProject();
    auto& plug = project.flexible["Lid"];
    plug.kind = FlexibleKind::Plug;
    plug.line = {{0, 0, 0}, {0, 0, 10}};
    plug.neck = {0.25, 0.5, 12.5};
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"plugs\""), std::string::npos) << "Among the needs";
    const auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.flexible, project.flexible);
    plug.neck->to = 0.1;
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_FALSE(LoadProject(file)) << "It would end before it begins";
}

TEST(ProjectFile, KeepsConnectorsAndStretchedShapes) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    auto project = SmallProject();
    auto& cable = project.flexible["Lid"];
    cable.line = {{0, 0, 0}, {0, 0, 10}};
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_EQ(JsonOf(file).find("\"connectors\""), std::string::npos);
    EXPECT_EQ(JsonOf(file).find("\"stretching\""), std::string::npos);
    cable.carries = {{"Unit", 1.0}, {"Clip", 0.25}};
    project.steps[0].shapes["Lid"] = {{.points = {{0, 0, 0}, {0, 0, 5}}, .stretch = 1.2}};
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"connectors\""), std::string::npos) << "Among the needs";
    EXPECT_NE(JsonOf(file).find("\"stretching\""), std::string::npos) << "Among the needs";
    const auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.flexible, project.flexible);
    EXPECT_EQ(loaded.value.steps[0].shapes, project.steps[0].shapes);
}

TEST(ProjectFile, RemembersWhichPartsTheModelDoesNotShow) {
    const TestFolder folder;
    const auto file = folder / "pump.winst";
    auto project = SmallProject();
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_EQ(JsonOf(file).find("not-shown"), std::string::npos);
    EXPECT_EQ(NotShownText(project.model), "");
    project.model.notShown = {"Shaft:2 (version 80 mm)", "Seal:1"};
    ASSERT_TRUE(SaveProject(project, file));
    EXPECT_NE(JsonOf(file).find("\"not-shown\""), std::string::npos) << "Among the needs, so that Trial 3 does not show it as if it were whole";
    const auto loaded = LoadProject(file);
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.model.notShown, project.model.notShown);
    const std::string text = "Not in the 3D model: Shaft:2 (version 80 mm), Seal:1. Look at the drawing before you go on.";
    EXPECT_EQ(loaded.value.model.warnings, std::vector<std::string>{text}) << "Author says it each time";
    project.model.notShown.assign(12, "Screw");
    EXPECT_NE(NotShownText(project.model).find("and 2 more."), std::string::npos);
}

TEST(ProjectFile, RefusesWhatItWouldLose) {
    const TestFolder folder;
    const auto file = folder / "new.winst";
    const std::string text = R"({"format": "Instructor project", "version": 2, "needs": ["something"], "title": "", "model": {"name": "", "file": "", "nodes": []}, "steps": [], "nextStep": 1})";
    const auto write = [&file](const std::string& json) {
        const std::vector<spark3d::package::Entry> entries{{"project.json", json, 0}};
        return spark3d::package::WriteSafely(file, spark3d::package::Write(entries).value());
    };
    ASSERT_EQ(write(text), "");
    const auto loaded = LoadProject(file);
    ASSERT_FALSE(loaded);
    EXPECT_NE(loaded.error.find("newer version"), std::string::npos) << loaded.error;
    auto known = text;
    known.replace(known.find("something"), 9, "stations");
    ASSERT_EQ(write(known), "");
    EXPECT_TRUE(LoadProject(file));
    known.replace(known.find("\"stations\""), 10, "\"checklists\"");
    ASSERT_EQ(write(known), "");
    EXPECT_TRUE(LoadProject(file));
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
