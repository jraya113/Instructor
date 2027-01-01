#include "instructor/publish/publish.hpp"

#include "test_files.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

using instructor::core::MediaKind;
using instructor::core::NoteKind;
using instructor::core::Project;
using instructor::publish::ClipsForFewBrowsers;
using instructor::publish::PublishFile;
using instructor::publish::PublishFolder;
using instructor::publish::ViewerFiles;
using instructor::test::Box;
using instructor::test::TestFolder;
namespace fs = std::filesystem;

const std::string kPng("\x89PNG\r\n\x1a\n\0rest", 13);
const std::string kAvi = "RIFF1234AVI LIST";

std::string Read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

ViewerFiles Viewer() {
    const fs::path folder = INSTRUCTOR_VIEWER_FOLDER;
    return {Read(folder / "index.html"), Read(folder / "viewer.css"), Read(folder / "viewer.js")};
}

Project TwoSteps() {
    Project project;
    project.title = "Pump";
    auto& first = project.AddStep(0);
    first.title = "Put on the </script><b>seal</b>";
    first.notes = {{NoteKind::Check, "Flat?"}};
    first.tools = {{"Clamp", "", 2, "clamp.png"}};
    auto& second = project.AddStep(1);
    second.title = "Close it";
    second.attachments = {{MediaKind::Video, "close.avi", "How"}};
    project.media = {{"clamp.png", kPng}, {"close.avi", kAvi}, {"unused.png", kPng}};
    return project;
}

nlohmann::json ScriptValue(const std::string& page, const std::string& start) {
    const auto from = page.find(start) + start.size();
    return nlohmann::json::parse(page.substr(from, page.find(";\n", from) - from));
}

nlohmann::json InstructionIn(const std::string& page) {
    return ScriptValue(page, "var instruction = ");
}

nlohmann::json ModelIn(const std::string& page) {
    return ScriptValue(page, "var instructionModel = ");
}

TEST(Publish, WritesAFolder) {
    const TestFolder folder;
    const auto out = folder / "Pump";
    const auto done = PublishFolder(TwoSteps(), {{kPng, ""}, {}}, Viewer(), out);
    ASSERT_TRUE(done) << done.error;
    EXPECT_EQ(Read(out / "index.html"), Viewer().page);
    EXPECT_EQ(Read(out / "viewer.js"), Viewer().script);
    EXPECT_EQ(Read(out / "views" / "1.png"), kPng);
    EXPECT_EQ(Read(out / "media" / "clamp.png"), kPng);
    EXPECT_FALSE(fs::exists(out / "media" / "unused.png"));
    const auto instruction = InstructionIn(Read(out / "instruction.js"));
    EXPECT_EQ(instruction["title"], "Pump");
    EXPECT_EQ(instruction["steps"][0]["title"], "Put on the </script><b>seal</b>");
    EXPECT_EQ(instruction["steps"][0]["view"], "views/1.png");
    EXPECT_FALSE(instruction["steps"][1].contains("view"));
    EXPECT_EQ(instruction["media"]["clamp.png"], "media/clamp.png");
}

TEST(Publish, TellsWhoDoesWhat) {
    const TestFolder folder;
    auto project = TwoSteps();
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "all"));
    EXPECT_FALSE(InstructionIn(Read(folder / "all" / "instruction.js")).contains("stations"));
    project.stations = {{"a", "Station A", {{"l", "Left side"}}}};
    project.steps[0].station = "a";
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "divided"));
    const auto instruction = InstructionIn(Read(folder / "divided" / "instruction.js"));
    EXPECT_EQ(instruction["stations"][0]["places"][0]["name"], "Left side");
    EXPECT_EQ(instruction["steps"][0]["station"], "a");
}

TEST(Publish, TakesAlongWhatACheckAsksFor) {
    const TestFolder folder;
    auto project = TwoSteps();
    instructor::core::Question question;
    question.kind = instructor::core::AnswerKind::Measure;
    question.min = 19.8;
    question.unit = "mm";
    project.steps[0].notes[0].question = question;
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "out"));
    const auto asked = InstructionIn(Read(folder / "out" / "instruction.js"))["steps"][0]["notes"][0]["question"];
    EXPECT_EQ(asked["kind"], "measure");
    EXPECT_EQ(asked["min"], 19.8);
    EXPECT_FALSE(asked.contains("max"));
    EXPECT_EQ(asked["unit"], "mm");
    EXPECT_EQ(asked["stop"], true);
}

TEST(Publish, TakesThePhasesAlong) {
    const TestFolder folder;
    auto project = TwoSteps();
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "without"));
    EXPECT_FALSE(InstructionIn(Read(folder / "without" / "instruction.js")).contains("phases"));
    const auto id = project.StartPhase(1, "Finish");
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "with"));
    const auto instruction = InstructionIn(Read(folder / "with" / "instruction.js"));
    EXPECT_EQ(instruction["phases"][0]["name"], "Finish");
    EXPECT_EQ(instruction["steps"][1]["phase"], id);
    EXPECT_FALSE(instruction["steps"][0].contains("phase"));
}

TEST(Publish, SaysWhichPartsTheModelDoesNotShow) {
    const TestFolder folder;
    auto project = TwoSteps();
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "whole"));
    EXPECT_FALSE(InstructionIn(Read(folder / "whole" / "instruction.js")).contains("notShown"));
    project.model.notShown = {"Shaft:2 (version 80 mm)"};
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "part"));
    EXPECT_EQ(InstructionIn(Read(folder / "part" / "instruction.js"))["notShown"], NotShownText(project.model));
}

TEST(Publish, TakesTheLookAlong) {
    const TestFolder folder;
    auto project = TwoSteps();
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "usual"));
    EXPECT_FALSE(InstructionIn(Read(folder / "usual" / "instruction.js")).contains("look"));
    project.look.font = "Verdana";
    project.look.main = "#ffd400";
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "yellow"));
    const auto look = InstructionIn(Read(folder / "yellow" / "instruction.js"))["look"];
    EXPECT_EQ(look["font"], "Verdana");
    EXPECT_EQ(look["textPercent"], 100);
    EXPECT_EQ(look["colors"]["accent"], "#ffd400");
    EXPECT_EQ(look["colors"]["accent-ink"], "#000000") << "White cannot be read on yellow";
    project.look = {"", 120, "", "", "", ""};
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "large"));
    const auto large = InstructionIn(Read(folder / "large" / "instruction.js"));
    for (const auto& [name, color] : large["look"]["colors"].items()) {
        EXPECT_NE(Viewer().style.find("--" + name + ": " + color.get<std::string>() + ";"), std::string::npos) << "The style has another usual color: " << name;
    }
}

TEST(Publish, WritesOneFile) {
    const TestFolder folder;
    const auto file = folder / "pump.html";
    const auto done = PublishFile(TwoSteps(), {{kPng, ""}, {}}, Viewer(), file);
    ASSERT_TRUE(done) << done.error;
    const auto page = Read(file);
    EXPECT_EQ(page.find("src=\"viewer.js\""), std::string::npos);
    EXPECT_EQ(page.find("</script><b>"), std::string::npos) << "It would end the script";
    const auto instruction = InstructionIn(page);
    EXPECT_EQ(instruction["steps"][0]["title"], "Put on the </script><b>seal</b>");
    EXPECT_EQ(instruction["steps"][0]["view"], "data:image/png;base64,iVBORw0KGgoAcmVzdA==");
    EXPECT_EQ(instruction["media"]["close.avi"].get<std::string>().substr(0, 28), "data:video/x-msvideo;base64,");
}

TEST(Publish, ReplacesOnlyWhatItPublished) {
    const TestFolder folder;
    const auto out = folder / "Pump";
    auto project = TwoSteps();
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), out));
    project.steps[0].tools.clear();
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), out));
    EXPECT_FALSE(fs::exists(out / "media" / "clamp.png")) << "Nothing old is left";
    EXPECT_FALSE(fs::exists(folder / "Pump.old"));

    fs::create_directories(folder / "Letters");
    std::ofstream(folder / "Letters/dear.txt") << "Dear";
    const auto refused = PublishFolder(project, {}, Viewer(), folder / "Letters");
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error.find("other files"), std::string::npos) << refused.error;
    EXPECT_TRUE(fs::exists(folder / "Letters/dear.txt"));

    fs::create_directories(folder / "Pump.old");
    EXPECT_FALSE(PublishFolder(project, {}, Viewer(), out)) << "Someone else's folder with that name stays";
    EXPECT_TRUE(fs::exists(folder / "Pump.old"));
    EXPECT_TRUE(fs::exists(out / "index.html"));
}

TEST(Publish, WritesThePartsWithTheirSteps) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.roots.resize(3);
    project.model.roots[0] = {"plate", "Plate", Box(100, 50, 10), {}, {}};
    project.model.roots[1] = {"pin", "Pin", Box(10, 10, 40, {0, 0, 10}), instructor::core::Color{1, 0, 0}, {}};
    project.model.roots[2] = {"pin#2", "Pin", Box(10, 10, 40, {60, 20, 10}), {}, {}};
    project.steps[1].parts = {"pin", "pin#2"};
    const auto done = PublishFolder(project, {}, Viewer(), folder / "Pump");
    ASSERT_TRUE(done) << done.error;
    EXPECT_FALSE(done.value.isSimplified);
    const auto model = ModelIn(Read(folder / "Pump" / "model.js"));
    ASSERT_EQ(model["parts"].size(), 3U);
    EXPECT_EQ(model["meshes"].size(), 2U) << "Both pins share one";
    EXPECT_EQ(model["parts"][0]["from"], 0) << "No step adds the plate";
    EXPECT_EQ(model["parts"][1]["from"], 1);
    EXPECT_EQ(model["parts"][1]["color"], nlohmann::json({1.0, 0.0, 0.0}));
    EXPECT_EQ(model["parts"][2]["place"], nlohmann::json({60.0, 20.0, 10.0}));
    EXPECT_NEAR(model["parts"][2]["unit"].get<double>() * 65535, 40.0, 1e-6);
    EXPECT_EQ(model["arrivals"], nlohmann::json::parse("[[], [1, 2]]"));
}

TEST(Publish, HidesPartsInOneStep) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.roots.resize(2);
    project.model.roots[0] = {"housing", "Housing", Box(100, 50, 10), {}, {}};
    project.model.roots[1] = {"pin", "Pin", Box(10, 10, 40, {0, 0, 10}), {}, {}};
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "without"));
    EXPECT_FALSE(ModelIn(Read(folder / "without" / "model.js")).contains("hidden"));
    project.steps[0].seeThrough = {"housing"};
    project.steps[1].hidden = {"housing"};
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "with"));
    const auto model = ModelIn(Read(folder / "with" / "model.js"));
    EXPECT_EQ(model["version"], 3) << "An older viewer must not show it";
    EXPECT_EQ(model["seeThrough"].dump(), "[[0],[]]");
    EXPECT_EQ(model["hidden"].dump(), "[[],[0]]");
    const auto instruction = InstructionIn(Read(folder / "with" / "instruction.js"));
    EXPECT_FALSE(instruction["steps"][0].contains("hiddenText"));
    EXPECT_NE(instruction["steps"][1]["hiddenText"].get<std::string>().find("Housing"), std::string::npos);
}

TEST(Publish, FixturesAreThereFromTheStart) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.roots.resize(2);
    project.model.roots[0] = {"jig", "Jig", Box(100, 50, 10), {}, {}};
    project.model.roots[1] = {"pin", "Pin", Box(10, 10, 40, {0, 0, 10}), {}, {}};
    project.steps[1].parts = {"jig", "pin"};
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "without"));
    EXPECT_FALSE(InstructionIn(Read(folder / "without" / "instruction.js")).contains("fixtures"));
    project.model.fixtures = {"jig"};
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "with"));
    EXPECT_EQ(InstructionIn(Read(folder / "with" / "instruction.js"))["fixtures"], nlohmann::json({"Jig"}));
    const auto model = ModelIn(Read(folder / "with" / "model.js"));
    EXPECT_EQ(model["parts"][0]["from"], 0);
    EXPECT_EQ(model["parts"][1]["from"], 1);
    EXPECT_EQ(model["arrivals"], nlohmann::json::parse("[[], [1]]"));
}

TEST(Publish, WritesTheShapesOfFlexibleParts) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.roots = {{"plate", "Plate", Box(100, 50, 10), {}, {}}, {"cord", "Cord", Box(4, 4, 60, {0, 0, 10}), {}, {}}};
    project.steps[0].parts = {"plate"};
    project.steps[1].parts = {"cord"};
    project.flexible["cord"].line = {{2, 2, 10}, {2, 2, 30}, {2, 2, 50}, {2, 2, 70}};
    project.steps[1].shapes["cord"] = {{.points = {{2, 2, 12}, {62, 2, 12}}}, {.installed = true}};
    const auto done = PublishFolder(project, {}, Viewer(), folder / "Cord");
    ASSERT_TRUE(done) << done.error;
    const auto model = ModelIn(Read(folder / "Cord" / "model.js"));
    EXPECT_EQ(model["version"], 2) << "An older viewer must not show it";
    EXPECT_EQ(model["legs"], nlohmann::json::parse("[1, 2]"));
    EXPECT_FALSE(model["parts"][0].contains("bend"));
    const auto& bend = model["parts"][1]["bend"];
    EXPECT_EQ(bend["line"], 4);
    EXPECT_TRUE(bend["steps"][0].is_null()) << "The cord is not there yet";
    EXPECT_EQ(bend["steps"][1]["heights"].size(), 61U) << "30 shapes for each of two movements, and the first one";
    EXPECT_GT(model["meshes"][1]["triangles"].get<int>(), 12) << "The long triangles of the box are split";
}

TEST(Publish, WritesTheNeckOfAPlug) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.roots = {{"plate", "Plate", Box(100, 50, 10), {}, {}}, {"plug", "Plug", Box(8, 8, 30, {0, 0, 10}), {}, {}}};
    project.steps[0].parts = {"plate"};
    project.steps[1].parts = {"plug"};
    auto& plug = project.flexible["plug"];
    plug.kind = instructor::core::FlexibleKind::Plug;
    plug.line = {{4, 4, 10}, {4, 4, 25}, {4, 4, 40}};
    plug.neck = {0.25, 0.5, 6.0};
    const auto done = PublishFolder(project, {}, Viewer(), folder / "Plug");
    ASSERT_TRUE(done) << done.error;
    const auto model = ModelIn(Read(folder / "Plug" / "model.js"));
    EXPECT_EQ(model["version"], 2) << "An older viewer must not show it";
    EXPECT_FALSE(model["parts"][0].contains("bend"));
    const auto& bend = model["parts"][1]["bend"];
    EXPECT_EQ(bend["neck"], nlohmann::json::parse("[0.25, 0.5, 6.0]"));
    EXPECT_EQ(bend["radii"].size(), bend["line"].get<std::size_t>()) << "One for each point of the line";
    EXPECT_TRUE(bend["steps"][1].is_null()) << "Its arrival decides its shape";
}

TEST(Publish, WritesConnectorsAndStretchedShapes) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.roots = {{"cord", "Cord", Box(60, 4, 4), {}, {}}, {"plug", "Plug", Box(10, 10, 10, {60, -3, -3}), {}, {}}};
    project.steps[0].parts = {"cord", "plug"};
    project.steps[1].parts = {};
    auto& cord = project.flexible["cord"];
    cord.line = {{0, 2, 2}, {20, 2, 2}, {40, 2, 2}, {60, 2, 2}};
    cord.carries = {{"plug", 1.0}};
    project.steps[0].shapes["cord"] = {{.points = {{0, 2, 2}, {0, 2, 90}}, .stretch = 1.44}, {.installed = true}};
    const auto done = PublishFolder(project, {}, Viewer(), folder / "Cord");
    ASSERT_TRUE(done) << done.error;
    const auto model = ModelIn(Read(folder / "Cord" / "model.js"));
    const auto& bend = model["parts"][0]["bend"];
    EXPECT_EQ(bend["carries"], nlohmann::json::parse("[[1, 3]]")) << "The second part goes with the last point";
    EXPECT_NEAR(bend["steps"][0]["widths"][0].get<double>(), 1.0 / 1.2, 1e-6);
    EXPECT_NEAR(bend["steps"][0]["widths"].back().get<double>(), 1.0, 1e-9);
    EXPECT_FALSE(model["parts"][1].contains("bend"));
}

TEST(Publish, KeepsTheEdgesOfMeshesSharp) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.model.roots.push_back({"box", "Box", instructor::test::AsMesh(Box(10, 10, 10)), {}, {}});
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "Box"));
    const auto mesh = ModelIn(Read(folder / "Box" / "model.js"))["meshes"][0];
    EXPECT_EQ(mesh["points"], 24) << "Each of the six sides has four points of its own";
    EXPECT_EQ(mesh["triangles"], 12);
    EXPECT_EQ(mesh["edges"], 12) << "The viewer draws them as lines";
    EXPECT_FALSE(mesh.contains("isOpen"));
}

TEST(Publish, SimplifiesLargeModels) {
    const TestFolder folder;
    const auto ball = spark3d::kernel::KernelAdapter::MakeSphere(50.0);
    ASSERT_TRUE(ball) << ball.error;
    auto project = TwoSteps();
    project.model.roots.push_back({"ball", "Ball", ball.value, {}, {}});
    ASSERT_TRUE(PublishFolder(project, {}, Viewer(), folder / "Fine"));
    const auto fine = ModelIn(Read(folder / "Fine" / "model.js"))["meshes"][0]["triangles"].get<int>();
    const auto done = PublishFolder(project, {}, Viewer(), folder / "Coarse", static_cast<std::size_t>(fine / 2));
    ASSERT_TRUE(done) << done.error;
    EXPECT_TRUE(done.value.isSimplified);
    const auto coarse = ModelIn(Read(folder / "Coarse" / "model.js"))["meshes"][0]["triangles"].get<int>();
    EXPECT_LT(coarse, fine * 0.6);
    EXPECT_GT(coarse, fine * 0.3);
}

TEST(Publish, NamesClipsThatFewBrowsersPlay) {
    EXPECT_EQ(ClipsForFewBrowsers(TwoSteps()), std::vector<std::string>{"close.avi"});

    Project phone;
    const auto name = phone.AddMedia("phone.mp4", std::string("\0\0\0\x0c" "ftypmp42" "\0\0\0\x20" "moov" "\0\0\0\x18" "stsd" "\0\0\0\0\0\0\0\1\0\0\0\x08" "hvc1", 44));
    phone.AddStep(0).attachments.push_back({MediaKind::Video, name, ""});
    EXPECT_EQ(ClipsForFewBrowsers(phone), std::vector<std::string>{"phone.mp4"}) << "H.265 from a new phone";
}

TEST(Publish, GivesDrawingsAsPictures) {
    const TestFolder folder;
    auto project = TwoSteps();
    project.media["plan.pdf"] = "%PDF-1.7";
    project.steps[0].attachments.push_back({instructor::core::MediaKind::Drawing, "plan.pdf", "Plan", 2});
    ASSERT_TRUE(PublishFolder(project, {{}, {{"plan.pdf", {{2, kPng}}}}}, Viewer(), folder / "Pump"));
    EXPECT_TRUE(std::filesystem::exists(folder / "Pump" / "drawings" / "plan.pdf.2.png"));
    EXPECT_FALSE(std::filesystem::exists(folder / "Pump" / "media" / "plan.pdf"));
}



TEST(Publish, HasTheNameOfTheInstruction) {
    const TestFolder folder;
    instructor::publish::Pictures pictures;
    pictures.name = "Pump guide";
    ASSERT_TRUE(PublishFolder(TwoSteps(), pictures, Viewer(), folder / "Pump"));
    EXPECT_EQ(InstructionIn(Read(folder / "Pump" / "instruction.js"))["title"], "Pump guide");
}

} // namespace
