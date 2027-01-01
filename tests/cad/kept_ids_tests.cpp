// Parts that got another name in a STEP or mesh file. Spark3D did that to mirrored parts and to copies of patterns.
#include "instructor/cad/model_check.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/core/model_changes.hpp"
#include "instructor/core/project_file.hpp"
#include "spark3d/io/file_formats.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "test_files.hpp"

namespace {

using namespace instructor;
using cad::ModelState;
using test::BoundsOf;
using test::Box;
using test::TestFolder;
using Names = std::vector<std::string>;
namespace io = spark3d::io;

io::AssemblyNode Part(const std::string& name, const core::Shape& shape) {
    io::AssemblyNode node;
    node.name = name;
    node.shape = shape;
    return node;
}

void Export(const std::vector<io::AssemblyNode>& parts, const std::filesystem::path& file, const std::string& assembly = "Stand") {
    io::AssemblyDocument document;
    if (file.extension() == ".step") {
        io::AssemblyNode root;
        root.name = assembly;
        root.children = parts;
        document.roots = {root};
        ASSERT_TRUE(io::IoPipeline::ExportStep(document, file));
    } else {
        document.roots = parts;
        ASSERT_TRUE(io::WriteModelFile(document, file));
    }
}

core::Project Open(const std::filesystem::path& file) {
    auto project = cad::OpenProject(file);
    EXPECT_TRUE(project) << project.error;
    return project.value;
}

std::vector<io::AssemblyNode> Stand(const Names& names, double height = 5) {
    return {Part(names[0], Box(40, 30, height)), Part(names[1], Box(40, 30, height, {100, 0, 0})), Part(names[2], Box(4, 4, 20, {0, 90, 0})),
            Part(names[3], Box(4, 4, 20, {50, 90, 0})), Part(names[4], Box(4, 4, 20, {90, 90, 0}))};
}
const Names kBefore{"Coupler:1", "Mirror1", "Bolt:1", "Pattern1", "Pattern1"};
const Names kNow{"Coupler:1", "Coupler:2", "Bolt:1", "Bolt:2", "Bolt:3"};

/// The names that the parts have now, by their IDs
std::string NameOf(const core::Model& model, const std::string& id) {
    const auto* node = FindNode(model, id);
    return node ? node->name : "gone";
}

TEST(KeptIds, NewNamesAloneAreNoChange) {
    const TestFolder folder;
    for (const char* name : {"stand.step", "stand.3mf"}) {
        SCOPED_TRACE(name);
        Export(Stand(kBefore), folder / name);
        const auto project = Open(folder / name);
        Export(Stand(kNow), folder / name);
        const auto check = cad::CheckModel(project.model);
        EXPECT_EQ(check.state, ModelState::Same) << check.problem << (check.changes.added.empty() ? "" : check.changes.added.front());
    }
}

TEST(KeptIds, StepsKeepThePartsOfANewExport) {
    const TestFolder folder;
    for (const char* name : {"stand.step", "stand.3mf"}) {
        SCOPED_TRACE(name);
        const std::string top = std::string(name) == "stand.step" ? "Stand/" : "";
        Export(Stand(kBefore), folder / name);
        auto project = Open(folder / name);
        ASSERT_TRUE(FindNode(project.model, top + "Pattern1#2"));
        ASSERT_TRUE(Rename(project.model, top + "Mirror1", "Left coupler"));
        project.model.fixtures = {top + "Pattern1"};
        project.AddStep(0).parts = {top + "Mirror1", top + "Pattern1#2"};

        Export(Stand(kNow, 6), folder / name); // The coupler has changed too, and with it the mirrored one.
        auto check = cad::CheckModel(project.model);
        ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
        EXPECT_EQ(check.changes.reshaped, (Names{"Coupler:1", "Coupler:2"}));
        EXPECT_TRUE(check.changes.added.empty() && check.changes.removed.empty() && check.changes.moved.empty());
        TakeOverModel(project, std::move(check.now));
        for (const auto& id : project.steps[0].parts) {
            EXPECT_NE(FindNode(project.model, id), nullptr) << id;
        }
        EXPECT_EQ(NameOf(project.model, top + "Mirror1"), "Left coupler") << "The author chose it";
        EXPECT_EQ(NameOf(project.model, top + "Pattern1#2"), "Bolt:3") << "Each copy is still the one in its place";
        EXPECT_NEAR(BoundsOf(FindNode(project.model, top + "Pattern1#2")->shape).min.x, 90.0, 1e-3);
        EXPECT_EQ(project.model.fixtures, std::set<std::string>{top + "Pattern1"});
        EXPECT_EQ(cad::CheckModel(project.model).state, ModelState::Same) << "The next time too";
    }
}

TEST(KeptIds, ANumberThatGoesToAnotherPartTakesNoStepAlong) {
    const TestFolder folder;
    const auto file = folder / "stand.step";
    Export(Stand(kNow), file);
    const auto project = Open(file);
    auto parts = Stand({"Coupler:1", "Coupler:3", "Bolt:1", "Bolt:2", "Bolt:3"}); // The mirrored one makes room
    parts.push_back(Part("Coupler:2", Box(40, 30, 5, {0, 0, 200})));
    Export(parts, file);
    const auto check = cad::CheckModel(project.model);
    ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
    EXPECT_EQ(check.changes.added, Names{"Coupler:2"});
    EXPECT_TRUE(check.changes.moved.empty() && check.changes.removed.empty());
    EXPECT_EQ(NameOf(check.now, "Stand/Coupler:2"), "Coupler:3") << "The body that the steps know by this ID";
}

TEST(KeptIds, ARenamedAssemblyStaysTheSame) {
    const TestFolder folder;
    const auto file = folder / "stand.step";
    Export(Stand(kNow), file);
    const auto project = Open(file);
    auto parts = Stand(kNow);
    parts.push_back(Part("Lid", Box(9, 9, 9, {0, 0, 50})));
    Export(parts, file, "New stand");
    const auto check = cad::CheckModel(project.model);
    ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
    EXPECT_EQ(check.changes.added, Names{"Lid"});
    EXPECT_TRUE(check.changes.removed.empty());
    EXPECT_EQ(NameOf(check.now, "Stand"), "New stand");
    EXPECT_EQ(NameOf(check.now, "Stand/Lid"), "Lid") << "Inside of its assembly";
}

TEST(KeptIds, AnotherPartIsStillAnotherPart) {
    const TestFolder folder;
    const auto file = folder / "stand.step";
    Export({Part("Plate", Box(40, 30, 5)), Part("Post", Box(5, 5, 30, {0, 0, 5}))}, file);
    const auto project = Open(file);
    Export({Part("Plate", Box(40, 30, 5)), Part("Knob", Box(5, 5, 12, {0, 0, 5}))}, file);
    const auto check = cad::CheckModel(project.model);
    EXPECT_EQ(check.changes.added, Names{"Knob"});
    EXPECT_EQ(check.changes.removed, Names{"Post"});
}

// Files of Spark3D itself: the same assembly with the names that it gave before, and the ones it gives since v0.8.0-review.15.
class CopyNames : public testing::TestWithParam<const char*> {
protected:
    void SetUp() override { Use("before"); }
    /// Puts the export of this folder in the place of the model file
    void Use(const char* when) {
        const auto sample = std::filesystem::path(INSTRUCTOR_COPY_NAMES) / when / GetParam();
        std::filesystem::copy_file(sample, folder_ / GetParam(), std::filesystem::copy_options::overwrite_existing);
    }
    /// An instruction with a step for each part, saved and opened again
    core::Project Instruction() {
        auto project = Open(folder_ / GetParam());
        EXPECT_EQ(project.model.roots.size(), 11U);
        EXPECT_TRUE(Rename(project.model, "Mirror1", "Left coupler"));
        EXPECT_TRUE(Rename(project.model, "Rectangular Pattern1#2", "Middle wall"));
        project.model.fixtures = {"Mirror2"};
        for (std::size_t i = 0; i < project.model.roots.size(); ++i) {
            project.AddStep(i).parts = {project.model.roots[i].id};
        }
        EXPECT_TRUE(SaveProject(project, folder_ / "guide.winst"));
        auto saved = core::LoadProject(folder_ / "guide.winst");
        EXPECT_TRUE(saved) << saved.error;
        return saved.value;
    }

    const TestFolder folder_;
};

TEST_P(CopyNames, TheNewNamesAloneAreNoChange) {
    const auto project = Instruction();
    Use("after");
    const auto check = cad::CheckModel(project.model);
    EXPECT_EQ(check.state, ModelState::Same) << check.problem;
    EXPECT_NE(check.sha256, project.model.source->sha256) << "It is another file";
}

TEST_P(CopyNames, StepsAndChosenNamesStayWhenTheNewExportIsTakenOver) {
    auto project = Instruction();
    std::erase_if(project.model.roots, [](const core::Node& part) { return part.name == "Cover:1"; }); // As if it came later
    const auto before = project;
    Use("after");
    auto check = cad::CheckModel(project.model);
    ASSERT_EQ(check.state, ModelState::Changed) << check.problem;
    EXPECT_EQ(check.changes.added, Names{"Cover:1"});
    EXPECT_TRUE(check.changes.removed.empty() && check.changes.moved.empty() && check.changes.reshaped.empty());
    TakeOverModel(project, std::move(check.now));

    ASSERT_EQ(project.steps.size(), before.steps.size());
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        EXPECT_EQ(project.steps[i].parts, before.steps[i].parts);
    }
    for (const auto& old : before.model.roots) {
        SCOPED_TRACE(old.id);
        const auto* part = FindNode(project.model, old.id);
        ASSERT_TRUE(part);
        EXPECT_TRUE(core::IsSameInPlace(old.shape, part->shape)) << "Each step has the copy that it had";
    }
    EXPECT_EQ(NameOf(project.model, "Mirror1"), "Left coupler");
    EXPECT_EQ(NameOf(project.model, "Mirror2"), "Spacer:3");
    EXPECT_EQ(NameOf(project.model, "Rectangular Pattern1"), "Bulkhead:2");
    EXPECT_EQ(NameOf(project.model, "Rectangular Pattern1#2"), "Middle wall");
    EXPECT_EQ(NameOf(project.model, "Rectangular Pattern1#3"), "Bulkhead:4");
    EXPECT_EQ(project.model.fixtures, std::set<std::string>{"Mirror2"});
}

INSTANTIATE_TEST_SUITE_P(Samples, CopyNames, testing::Values("sample_assembly.step", "sample_assembly.3mf"),
                         [](const auto& sample) { return std::string(sample.index == 0 ? "Step" : "ThreeMf"); });

} // namespace
