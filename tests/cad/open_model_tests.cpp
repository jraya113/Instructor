#include "instructor/cad/open_model.hpp"

#include "instructor/core/project_file.hpp"
#include "spark3d/io/file_formats.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/shape_placement.hpp"
#include "test_files.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>

namespace {

using instructor::cad::ModelEndings;
using instructor::cad::OpenModel;
using instructor::test::BoundsOf;
using instructor::test::Box;
using instructor::test::TestFolder;
namespace io = spark3d::io;

io::AssemblyNode Part(const std::string& name, const instructor::core::Shape& shape) {
    io::AssemblyNode node;
    node.name = name;
    node.shape = shape;
    return node;
}

io::AssemblyDocument SmallAssembly() {
    io::AssemblyNode bracket;
    bracket.name = "Bracket";
    bracket.children = {Part("Base", Box(40, 30, 5)), Part("Post", Box(5, 5, 20, {10, 10, 5}))};
    bracket.children[0].hasColor = true;
    bracket.children[0].color = {1.0, 0.0, 0.0, 1.0};
    io::AssemblyDocument document;
    document.roots = {bracket};
    return document;
}

class StepEnding : public ::testing::TestWithParam<const char*> {};

TEST_P(StepEnding, KeepsTreeNamesColorsAndPlaces) {
    const TestFolder folder;
    const auto file = folder / (std::string("bracket") + GetParam());
    ASSERT_TRUE(io::IoPipeline::ExportStep(SmallAssembly(), file));

    const auto opened = OpenModel(file);
    ASSERT_TRUE(opened) << opened.error;
    ASSERT_EQ(opened.value.roots.size(), 1U);
    const auto* post = FindNode(opened.value, "Bracket/Post");
    ASSERT_NE(post, nullptr);
    EXPECT_NEAR(BoundsOf(post->shape).min.z, 5.0, 1e-3);
    EXPECT_NEAR(BoundsOf(post->shape).max.z, 25.0, 1e-3);
    const auto* base = FindNode(opened.value, "Bracket/Base");
    ASSERT_NE(base, nullptr);
    ASSERT_TRUE(base->color);
    EXPECT_NEAR(base->color->r, 1.0, 0.01);
    EXPECT_NEAR(base->color->g, 0.0, 0.01);
}

INSTANTIATE_TEST_SUITE_P(OpenModel, StepEnding, ::testing::Values(".step", ".stp", ".STEP"),
                         [](const auto& info) { return "Ending" + std::to_string(info.index); });

TEST(OpenModel, NamesThePartsWithoutAShape) {
    const TestFolder folder;
    ASSERT_TRUE(io::IoPipeline::ExportStep(SmallAssembly(), folder / "bracket.step"));
    std::ifstream in(folder / "bracket.step", std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(in), {}};
    in.close();
    // Takes the solid out of the last part, and leaves its axes. Other programs write empty parts this way.
    const std::string solid = "ADVANCED_BREP_SHAPE_REPRESENTATION(";
    const auto at = text.rfind(solid);
    ASSERT_NE(at, std::string::npos);
    const auto second = text.find(',', text.find("(#", at + solid.size()));
    text.erase(second, text.find(')', second) - second);
    text.replace(at, solid.size(), "SHAPE_REPRESENTATION(");
    std::ofstream(folder / "bracket.step", std::ios::binary) << text;
    const auto opened = OpenModel(folder / "bracket.step");
    ASSERT_TRUE(opened) << opened.error;
    EXPECT_EQ(PartsOf(opened.value).size(), 1U);
    EXPECT_EQ(opened.value.notShown, std::vector<std::string>{"Post"});
    ASSERT_EQ(opened.value.warnings.size(), 1U);
    EXPECT_NE(opened.value.warnings[0].find("Post"), std::string::npos) << opened.value.warnings[0];
}

class IgesEnding : public ::testing::TestWithParam<const char*> {};

TEST_P(IgesEnding, OpensAsParts) {
    const TestFolder folder;
    const auto file = folder / (std::string("bracket") + GetParam());
    ASSERT_TRUE(io::IoPipeline::ExportIges(SmallAssembly(), file));
    const auto opened = OpenModel(file);
    ASSERT_TRUE(opened) << opened.error;
    EXPECT_EQ(PartsOf(opened.value).size(), 2U);
}

INSTANTIATE_TEST_SUITE_P(OpenModel, IgesEnding, ::testing::Values(".iges", ".igs"),
                         [](const auto& info) { return "Ending" + std::to_string(info.index); });

TEST(OpenModel, OpensBrep) {
    const TestFolder folder;
    ASSERT_TRUE(io::IoPipeline::ExportBrep(Box(1, 2, 3), folder / "box.brep"));
    const auto opened = OpenModel(folder / "box.brep");
    ASSERT_TRUE(opened) << opened.error;
    EXPECT_EQ(PartsOf(opened.value).size(), 1U);
}

class MeshEnding : public ::testing::TestWithParam<const char*> {};

TEST_P(MeshEnding, OpensInItsSizeAndIsSaved) {
    const TestFolder folder;
    const auto file = folder / (std::string("post") + GetParam());
    io::AssemblyDocument document;
    document.roots = {Part("Post", Box(5, 6, 20, {10, 10, 5}))};
    const auto written = io::WriteModelFile(document, file);
    ASSERT_TRUE(written) << written.error;

    const auto opened = instructor::cad::OpenProject(file);
    ASSERT_TRUE(opened) << opened.error;
    ASSERT_TRUE(instructor::core::SaveProject(opened.value, folder / "post.winst"));
    const auto again = instructor::core::LoadProject(folder / "post.winst");
    ASSERT_TRUE(again) << again.error;
    for (const auto* project : {&opened.value, &again.value}) {
        const auto parts = PartsOf(project->model);
        ASSERT_EQ(parts.size(), 1U);
        const auto bounds = BoundsOf(parts[0]->shape);
        EXPECT_NEAR(bounds.SizeX(), 5.0, 1e-3);
        EXPECT_NEAR(bounds.SizeY(), 6.0, 1e-3);
        EXPECT_NEAR(bounds.SizeZ(), 20.0, 1e-3) << "Z is still up";
    }
}

INSTANTIATE_TEST_SUITE_P(OpenModel, MeshEnding, ::testing::Values(".stl", ".3mf", ".obj", ".ply", ".glb"),
                         [](const auto& info) { return "Ending" + std::to_string(info.index); });

TEST(OpenModel, SaysThatAnStlFileHasNoUnit) {
    const TestFolder folder;
    io::AssemblyDocument document;
    document.roots = {Part("Post", Box(5, 6, 20))};
    ASSERT_TRUE(io::WriteModelFile(document, folder / "post.stl"));
    ASSERT_TRUE(io::WriteModelFile(document, folder / "post.3mf"));
    const auto stl = OpenModel(folder / "post.stl");
    ASSERT_TRUE(stl) << stl.error;
    ASSERT_EQ(stl.value.warnings.size(), 1U);
    EXPECT_NE(stl.value.warnings[0].find("millimeters"), std::string::npos);
    const auto known = OpenModel(folder / "post.3mf");
    ASSERT_TRUE(known) << known.error;
    EXPECT_TRUE(known.value.warnings.empty());
}

TEST(OpenModel, StartsAProjectFromAModel) {
    const TestFolder folder;
    ASSERT_TRUE(io::IoPipeline::ExportStep(SmallAssembly(), folder / "bracket.step"));
    const auto project = instructor::cad::OpenProject(folder / "bracket.step");
    ASSERT_TRUE(project) << project.error;
    EXPECT_EQ(project.value.title, "bracket");
    EXPECT_TRUE(project.value.steps.empty());
    EXPECT_TRUE(instructor::cad::IsProjectFile("a.WINST"));
    EXPECT_FALSE(instructor::cad::OpenProject(folder / "none.SPARK"));
}

TEST(OpenModel, SaysWhatIsWrong) {
    const TestFolder folder;
    EXPECT_EQ(OpenModel(folder / "none.step").error, "There is no file none.step.");
    std::ofstream(folder / "notes.txt") << "text";
    EXPECT_NE(OpenModel(folder / "notes.txt").error.find("cannot open this kind of file"), std::string::npos);
    for (const char* name : {"bad.step", "bad.igs", "bad.brep", "bad.SPARK", "bad.stl", "bad.3mf", "bad.obj", "bad.glb"}) {
        std::ofstream(folder / name) << "this is no model";
        const auto opened = OpenModel(folder / name);
        EXPECT_FALSE(opened) << name;
        EXPECT_NE(opened.error.find("bad"), std::string::npos) << opened.error;
    }
}

TEST(OpenModel, ListsTheEndingsThatWereAskedFor) {
    const auto endings = ModelEndings();
    for (const char* wanted : {".step", ".stp", ".iges", ".igs", ".brep", ".spark", ".stl", ".3mf", ".obj", ".gltf"}) {
        EXPECT_NE(std::find(endings.begin(), endings.end(), wanted), endings.end()) << wanted;
    }
}

TEST(OpenModel, CopiesAreCalledAsTheirPart) {
    const auto wedge = Box(40, 30, 5);
    const auto moved = [&wedge](double x) { return spark3d::kernel::TranslateShape(wedge, {x, 0, 0}).value; };
    io::AssemblyDocument document;
    document.roots = {Part("Bracket", wedge), Part("Screw:1", Box(4, 4, 20, {0, 90, 0})), Part("Mirror1", moved(100)), Part("Mirror2", moved(200)),
                      Part("Pattern1", Box(4, 4, 20, {50, 90, 0})), Part("Mirror3", Box(7, 7, 7, {0, 200, 0}))};
    const TestFolder folder;
    ASSERT_TRUE(io::IoPipeline::ExportStep(document, folder / "stand.step"));
    const auto opened = OpenModel(folder / "stand.step");
    ASSERT_TRUE(opened) << opened.error;
    const auto nameOf = [&opened](const char* end) {
        for (const auto* part : PartsOf(opened.value)) {
            if (part->id.ends_with(end)) {
                return part->name;
            }
        }
        return std::string("no part with this ID");
    };
    EXPECT_EQ(nameOf("Mirror1"), "Bracket (mirrored)") << "The ID is still made from the name in the file";
    EXPECT_EQ(nameOf("Mirror2"), "Bracket (mirrored):2");
    EXPECT_EQ(nameOf("Pattern1"), "Screw:2");
    EXPECT_EQ(nameOf("Mirror3"), "Mirror3") << "Nothing else has this shape";
    EXPECT_EQ(nameOf("Bracket"), "Bracket");
}

/// As in a tracked robot of the operator test, where the sprocket and the wheel are the same shape
TEST(OpenModel, ThePlaceTellsWhichOfTwoEqualPartsWasMirrored) {
    io::AssemblyDocument document;
    document.roots = {Part("Wall:1", Box(120, 5, 30, {0, 50, 0})),    Part("Sprocket:1", Box(10, 4, 10, {0, 60, 0})), Part("Wheel:1", Box(10, 4, 10, {100, 60, 0})),
                      Part("Mirror1", Box(10, 4, 10, {100, -64, 0})), Part("Mirror2", Box(10, 4, 10, {0, -64, 0})),   Part("Mirror3", Box(120, 5, 30, {0, -55, 0})),
                      Part("Mirror4", Box(10, 4, 10, {50, -64, 0}))};
    const TestFolder folder;
    ASSERT_TRUE(io::IoPipeline::ExportStep(document, folder / "robot.step"));
    const auto opened = OpenModel(folder / "robot.step");
    ASSERT_TRUE(opened) << opened.error;
    std::map<std::string, std::string> names; // By the end of the ID, which stays
    for (const auto* part : PartsOf(opened.value)) {
        names[part->id.substr(part->id.rfind('/') + 1)] = part->name;
    }
    EXPECT_EQ(names["Mirror1"], "Wheel (mirrored)");
    EXPECT_EQ(names["Mirror2"], "Sprocket (mirrored)");
    EXPECT_EQ(names["Mirror3"], "Wall (mirrored)");
    EXPECT_EQ(names["Mirror4"], "Mirror4") << "Nothing is on the other side of it, so nobody knows.";
}
} // namespace
