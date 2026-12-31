#include "instructor/cad/model_check.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/core/model_link.hpp"
#include "instructor/core/project_file.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark_files.hpp"

namespace {

using namespace instructor;
using namespace instructor::test;
using cad::ModelState;
namespace io = spark3d::io;
using Names = std::vector<std::string>;

void SaveStep(const std::filesystem::path& file, double height, const std::string& description = {}) {
    io::AssemblyNode plate;
    plate.name = "Plate";
    plate.shape = Box(40, 30, height);
    io::AssemblyNode root;
    root.name = "Stand" + description;
    root.children = {plate};
    io::AssemblyDocument document;
    document.roots = {root};
    ASSERT_TRUE(io::IoPipeline::ExportStep(document, file));
}

void SavePump(const TestFolder& folder, double at, const std::string& shaft = "Shaft.SPARK") {
    Save(folder / "Pump.SPARK", package::Kind::Assembly, {DocumentEntry(DocumentWith({Component("Shaft:1", "body_1", shaft, {at, 0, 0})}))});
}

void SaveShaft(const TestFolder& folder, double height, const std::string& name = "Shaft") {
    Save(folder / "Shaft.SPARK", package::Kind::Part, {DocumentEntry(DocumentWith({Imported(name, "body_1", Box(9, 9, height))}))});
}

core::Project Open(const std::filesystem::path& file) {
    auto project = cad::OpenProject(file);
    EXPECT_TRUE(project) << project.error;
    return project.value;
}

TEST(ModelCheck, ANewInstructionKnowsItsModelFile) {
    const TestFolder folder;
    SaveStep(folder / "stand.step", 5);
    const auto project = Open(folder / "stand.step");
    ASSERT_TRUE(project.model.source);
    EXPECT_EQ(project.model.source->file, folder / "stand.step");
    EXPECT_EQ(project.model.source->sha256, core::Sha256Of(folder / "stand.step"));
    const auto check = cad::CheckModel(project.model);
    EXPECT_EQ(check.state, ModelState::Same);
    EXPECT_EQ(check.sha256, project.model.source->sha256);
}

TEST(ModelCheck, FindsAChangedPart) {
    const TestFolder folder;
    SaveStep(folder / "stand.step", 5);
    const auto project = Open(folder / "stand.step");
    SaveStep(folder / "stand.step", 6);
    const auto check = cad::CheckModel(project.model);
    ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
    EXPECT_EQ(check.changes.reshaped, Names{"Plate"});
    ASSERT_TRUE(check.now.source);
    EXPECT_EQ(check.now.source->sha256, core::Sha256Of(folder / "stand.step"));
    EXPECT_EQ(cad::CheckModel(check.now).state, ModelState::Same) << "After it was taken over";
}

TEST(ModelCheck, FindsAChangeInAFileOfAPart) {
    const TestFolder folder;
    SaveShaft(folder, 50);
    SavePump(folder, 0);
    const auto project = Open(folder / "Pump.SPARK");
    EXPECT_EQ(cad::CheckModel(project.model).state, ModelState::Same);
    SaveShaft(folder, 60);
    const auto check = cad::CheckModel(project.model);
    EXPECT_EQ(check.sha256, project.model.source->sha256) << "The assembly itself is as it was";
    ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
    EXPECT_EQ(check.changes.reshaped, Names{"Shaft:1"});
}

TEST(ModelCheck, FindsAMovedPart) {
    const TestFolder folder;
    SaveShaft(folder, 50);
    SavePump(folder, 0);
    const auto project = Open(folder / "Pump.SPARK");
    SavePump(folder, 3);
    const auto check = cad::CheckModel(project.model);
    ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
    EXPECT_EQ(check.changes.moved, Names{"Shaft:1"});
}

TEST(ModelCheck, ARenamedPartFileIsNoChange) {
    const TestFolder folder;
    SaveShaft(folder, 50);
    SavePump(folder, 0);
    const auto project = Open(folder / "Pump.SPARK");
    std::filesystem::rename(folder / "Shaft.SPARK", folder / "Long shaft.SPARK");
    SavePump(folder, 0, "Long shaft.SPARK");
    const auto check = cad::CheckModel(project.model);
    EXPECT_NE(check.sha256, project.model.source->sha256);
    EXPECT_EQ(check.state, ModelState::Same) << check.problem;
}

/// The files are also for the tests of Spark Vault.
TEST(ModelCheck, AnInstructionFromAuthorFindsItsAssembly) {
    const auto files = std::filesystem::path(INSTRUCTOR_TEST_FILES).parent_path() / "linked";
    const auto project = Open(files / "Work instructions" / "cover.winst");
    EXPECT_EQ(project.steps.size(), 3U);
    ASSERT_TRUE(project.model.source);
    const auto assembly = files / "Cover" / "cover_assembly.SPARK";
    EXPECT_TRUE(std::filesystem::equivalent(project.model.source->file, assembly));
    EXPECT_EQ(project.model.source->sha256, core::Sha256Of(assembly));
    const auto check = cad::CheckModel(project.model);
    EXPECT_EQ(check.state, ModelState::Same) << check.problem;
}

TEST(ModelCheck, SaysWhenNothingCanBeCompared) {
    const TestFolder folder;
    SaveShaft(folder, 50);
    SavePump(folder, 0);
    const auto project = Open(folder / "Pump.SPARK");
    std::filesystem::remove(folder / "Shaft.SPARK");
    auto check = cad::CheckModel(project.model);
    EXPECT_NE(check.state, ModelState::Same);
    EXPECT_NE(check.state, ModelState::Changed) << "The part is not gone from the assembly";
    EXPECT_NE(check.problem.find("Shaft"), std::string::npos) << check.problem;
    EXPECT_EQ(check.problem.find("drawing"), std::string::npos) << "That is for those who build: " << check.problem;
    std::filesystem::remove(folder / "Pump.SPARK");
    check = cad::CheckModel(project.model);
    EXPECT_EQ(check.state, ModelState::Missing);
    EXPECT_NE(check.problem.find("Pump.SPARK"), std::string::npos) << check.problem;
}

TEST(ModelCheck, APresentationStandsForItsAssembly) {
    const TestFolder folder;
    SaveShaft(folder, 50);
    const json presentation{{"format", "SPARK3D presentation"}, {"version", 2}, {"model", "Shaft.SPARK"}, {"views", json::array()}};
    Save(folder / "Show.SPARK", package::Kind::Presentation, {{std::string(package::kPresentationEntry), presentation.dump(), 2}});
    const auto project = Open(folder / "Show.SPARK");
    ASSERT_TRUE(project.model.source);
    EXPECT_EQ(project.model.source->file, folder / "Shaft.SPARK");
    EXPECT_EQ(project.model.source->sha256, core::Sha256Of(folder / "Shaft.SPARK"));
    EXPECT_EQ(cad::CheckModel(project.model).state, ModelState::Same);
}

/// A layout with a block as the main model, and the product as an assembly behind it
void SaveLayoutAndProduct(const std::filesystem::path& file, double height) {
    Save(file, package::Kind::Part, {DocumentEntry(DocumentWith({Imported("Layout", "body_1", Box(9, 9, 9))}))});
    Save(package::AddressOf({file, "parts/Shaft"}), package::Kind::Part, {DocumentEntry(DocumentWith({Imported("Shaft", "body_1", Box(9, 9, height))}))});
    const auto whole = DocumentWith({Component("Shaft:1", "body_1", "#parts/Shaft", {}), Component("Shaft:2", "body_2", "#parts/Shaft", {50, 0, 0})});
    Save(package::AddressOf({file, "parts/Whole"}), package::Kind::Assembly, {DocumentEntry(whole)});
}

TEST(ModelCheck, KnowsWhichModelOfTheFileItWas) {
    const TestFolder folder;
    SaveLayoutAndProduct(folder / "Stand.SPARK", 40);
    const auto project = Open(folder / "Stand.SPARK");
    EXPECT_EQ(core::PartsOf(project.model).size(), 2U) << "The assembly, and not the layout";
    ASSERT_FALSE(project.model.warnings.empty());
    EXPECT_NE(project.model.warnings.back().find("Stand"), std::string::npos) << project.model.warnings.back();
    ASSERT_TRUE(project.model.source);
    EXPECT_EQ(project.model.source->document, "parts/Whole");

    ASSERT_TRUE(core::SaveProject(project, folder / "stand.winst"));
    const auto loaded = core::LoadProject(folder / "stand.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    ASSERT_TRUE(loaded.value.model.source);
    EXPECT_EQ(loaded.value.model.source->document, "parts/Whole");
    EXPECT_EQ(cad::CheckModel(loaded.value.model).state, ModelState::Same);
    SaveLayoutAndProduct(folder / "Stand.SPARK", 50);
    const auto check = cad::CheckModel(loaded.value.model);
    ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
    EXPECT_EQ(check.changes.reshaped.size(), 2U);
    ASSERT_TRUE(check.now.source);
    EXPECT_EQ(check.now.source->document, "parts/Whole");
}

TEST(ModelCheck, TheLayoutOpensWhenItIsChosen) {
    const TestFolder folder;
    SaveLayoutAndProduct(folder / "Stand.SPARK", 40);
    const auto layout = cad::OpenProject(folder / "Stand.SPARK", std::string());
    ASSERT_TRUE(layout) << layout.error;
    EXPECT_EQ(core::PartsOf(layout.value.model).size(), 1U);
    EXPECT_TRUE(layout.value.model.warnings.empty());
}

TEST(ModelCheck, AnAssemblyThatWasOnlySavedAgainIsTheSame) {
    const TestFolder folder;
    const auto examples = std::filesystem::path(INSTRUCTOR_TEST_FILES).parent_path() / "spark" / "review14";
    for (const auto& each : std::filesystem::directory_iterator(examples)) {
        std::filesystem::copy_file(each.path(), folder / each.path().filename().string());
    }
    const auto file = folder / "assembly_features.SPARK";
    const auto project = Open(file);
    std::string problem;
    std::vector<package::Entry> entries;
    {
        const auto old = package::Reader::OpenFile(file, &problem);
        ASSERT_TRUE(old) << problem;
        for (const auto& name : old->Names()) {
            if (name != package::kShapesEntry && name != "manifest.json") {
                entries.push_back({name, *old->Read(name), name == package::kDocumentEntry ? 3 : 0});
            }
        }
        json shapes = json::parse(*old->Read(package::kShapesEntry));
        int number = 1;
        for (auto& body : shapes["bodies"]) {
            if (body["id"].get<std::string>().find("_copy") != std::string::npos) {
                body["name"] = "Part:" + std::to_string(++number); // As Spark3D names them now
            }
        }
        entries.push_back({std::string(package::kShapesEntry), shapes.dump(), 3});
    }
    Save(file, package::Kind::Assembly, entries);
    const auto now = cad::OpenModel(file);
    ASSERT_TRUE(now) << now.error;
    EXPECT_EQ(FindNode(now.value, "feat_5_copy1")->name, "Part:2");
    const auto check = cad::CheckModel(project.model);
    EXPECT_NE(check.sha256, project.model.source->sha256);
    EXPECT_EQ(check.state, ModelState::Same) << check.problem;
}

} // namespace
