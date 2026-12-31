#include "instructor/core/model_link.hpp"

#include "instructor/core/project_file.hpp"
#include "project_json.hpp"
#include "test_files.hpp"

#include <fstream>

namespace {

using namespace instructor::core;
using instructor::test::Box;
using instructor::test::ProjectIn;
using instructor::test::Rewrite;
using instructor::test::TestFolder;
namespace fs = std::filesystem;
using nlohmann::json;

Project MadeFrom(const fs::path& model) {
    Project project;
    project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    project.model.source = ModelSource{model, "abc123"};
    project.AddStep(0).text = "Put it down.";
    return project;
}

TEST(ModelLink, IsRelativeToTheInstruction) {
    const TestFolder folder;
    const auto project = folder / "Work" / "pump.winst";
    EXPECT_EQ(PathToModel(folder / "Work" / "Pump.SPARK", project, {}), "Pump.SPARK");
    EXPECT_EQ(PathToModel(folder / "Pump" / "Pump.SPARK", project, {}), "../Pump/Pump.SPARK");
    EXPECT_EQ(PathToModel(folder / "Work" / ".." / "Pump" / "Pump.SPARK", project, {}), "../Pump/Pump.SPARK");
    EXPECT_EQ(PathToModel(folder / "Geh\xC3\xA4use.step", project, {}).has_value(), true);
    EXPECT_EQ(PathToModel(folder / "Work", project, {}), std::nullopt) << "A folder is no model";
    EXPECT_EQ(PathToModel({}, project, {}), std::nullopt);
}

TEST(ModelLink, DoesNotTellTheHomeFolder) {
    const TestFolder folder;
    const auto home = folder / "home";
    const auto model = home / "Pump.SPARK";
    EXPECT_EQ(PathToModel(model, folder / "shop" / "pump.winst", home), std::nullopt);
    EXPECT_EQ(PathToModel(model, home / "Work" / "pump.winst", home), "../Pump.SPARK") << "Both are in it";
    EXPECT_EQ(PathToModel(folder / "shop" / "Pump.SPARK", home / "pump.winst", home), "../shop/Pump.SPARK");
}

TEST(ModelLink, FindsTheFileFromTheFolderOfTheInstruction) {
    const TestFolder folder;
    const auto project = folder / "Work" / "pump.winst";
    EXPECT_EQ(ModelAt("../Pump/Pump.SPARK", project), folder / "Pump" / "Pump.SPARK");
    EXPECT_EQ(ModelAt("Pump.SPARK", project), folder / "Work" / "Pump.SPARK");
    for (const char* path : {"", "/etc/Pump.SPARK", "//server/share/Pump.SPARK", "\\\\server\\share\\Pump.SPARK"}) {
        EXPECT_EQ(ModelAt(path, project), std::nullopt) << path;
    }
}

TEST(ModelLink, AnOlderProgramRefusesALinkToAnotherModelInTheFile) {
    const TestFolder folder;
    auto project = MadeFrom(folder / "Pump.SPARK");
    ASSERT_TRUE(SaveProject(project, folder / "main.winst"));
    EXPECT_FALSE(ProjectIn(folder / "main.winst").contains("needs"));

    project.model.source->document = "parts/Whole";
    ASSERT_TRUE(SaveProject(project, folder / "other.winst"));
    const auto text = ProjectIn(folder / "other.winst");
    EXPECT_EQ(text["needs"], json{"source-document"}) << "Trial 8 would offer to take over the main model.";
    EXPECT_EQ(text["model"]["sourceDocument"], "parts/Whole");
    const auto loaded = LoadProject(folder / "other.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_EQ(loaded.value.model.source->document, "parts/Whole");

    project.model.source->file.clear(); // Such as on another drive: then there is no link that can be misread.
    ASSERT_TRUE(SaveProject(project, folder / "none.winst"));
    EXPECT_FALSE(ProjectIn(folder / "none.winst").contains("needs"));
}
TEST(ModelLink, IsSavedAndFollowsTheInstructionToAnotherFolder) {
    const TestFolder folder;
    fs::create_directories(folder / "Work");
    fs::create_directories(folder / "Deep");
    fs::create_directories(folder / "Deep" / "Er");
    const auto project = MadeFrom(folder / "Pump.SPARK");
    for (const auto& [file, path] : {std::pair(folder / "Work" / "a.winst", "../Pump.SPARK"), {folder / "Deep" / "Er" / "a.winst", "../../Pump.SPARK"}}) {
        ASSERT_TRUE(SaveProject(project, file));
        const auto text = ProjectIn(file);
        EXPECT_EQ(text["model"]["source"], (json{{"path", path}, {"sha256", "abc123"}}));
        const auto loaded = LoadProject(file);
        ASSERT_TRUE(loaded) << loaded.error;
        ASSERT_TRUE(loaded.value.model.source);
        EXPECT_EQ(loaded.value.model.source->file, folder / "Pump.SPARK");
        EXPECT_EQ(loaded.value.model.source->sha256, "abc123");
    }
}

TEST(ModelLink, IsNotNeeded) {
    const TestFolder folder;
    auto project = MadeFrom(folder / "Pump.SPARK");
    project.model.source.reset();
    ASSERT_TRUE(SaveProject(project, folder / "a.winst"));
    EXPECT_FALSE(ProjectIn(folder / "a.winst")["model"].contains("source"));
    const auto loaded = LoadProject(folder / "a.winst");
    ASSERT_TRUE(loaded) << loaded.error;
    EXPECT_FALSE(loaded.value.model.source);
}

TEST(ModelLink, OthersWithAnUnusablePathStillOpen) {
    const TestFolder folder;
    const auto file = folder / "a.winst";
    ASSERT_TRUE(SaveProject(MadeFrom(folder / "Pump.SPARK"), file));
    for (const json& source : {json("text"), json{{"path", 7}}, json{{"path", "//server/x.SPARK"}}, json::array()}) {
        auto text = ProjectIn(file);
        text["model"]["source"] = source;
        Rewrite(file, text);
        const auto loaded = LoadProject(file);
        ASSERT_TRUE(loaded) << loaded.error;
        EXPECT_FALSE(loaded.value.model.source) << source;
    }
}

TEST(ModelLink, AnotherPathIsNoChangeOfTheInstruction) {
    const TestFolder folder;
    const auto file = folder / "a.winst";
    ASSERT_TRUE(SaveProject(MadeFrom(folder / "Pump.SPARK"), file));
    const auto before = MarkOf(file);
    ASSERT_TRUE(before);

    auto text = ProjectIn(file);
    text["model"]["source"]["path"] = "New/Pump 2.SPARK";
    Rewrite(file, text);
    const auto moved = MarkOf(file);
    ASSERT_TRUE(moved);
    EXPECT_EQ(moved->content, before->content);
    ASSERT_TRUE(moved->source);
    EXPECT_EQ(moved->source->file, folder / "New" / "Pump 2.SPARK");

    text["steps"][0]["text"] = "Hold it.";
    Rewrite(file, text);
    EXPECT_NE(MarkOf(file)->content, before->content);
    EXPECT_FALSE(MarkOf(folder / "nothing.winst"));
}

TEST(ModelLink, ChecksumIsOfAllBytes) {
    const TestFolder folder;
    std::ofstream(folder / "a", std::ios::binary) << "abc";
    EXPECT_EQ(Sha256Of(folder / "a"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(Sha256Of(folder / "nothing"), "");
}

} // namespace
