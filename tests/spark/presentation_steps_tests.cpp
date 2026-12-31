// Instructions and media in presentations of Spark3D: version 3 of presentation.json
#include "instructor/spark/spark_model.hpp"

#include "spark_files.hpp"

#include <map>
#include <set>

namespace {

using namespace instructor::test;
using namespace instructor;

/// Saves a model with one part, and a presentation of it with these steps.
core::Result<core::Project> Present(const TestFolder& folder, const json& steps, const std::vector<package::Entry>& media = {}) {
    Save(folder / "Pump.SPARK", package::Kind::Assembly, {DocumentEntry(DocumentWith({Imported("Housing", "body_1", Box(9, 9, 9))}))});
    const json presentation{{"format", "SPARK3D presentation"},
                            {"version", 3},
                            {"model", "Pump.SPARK"},
                            {"views", json::array({{{"id", 1}, {"steps", steps}}})}};
    std::vector<package::Entry> entries{{std::string(package::kPresentationEntry), presentation.dump(), 3}};
    entries.insert(entries.end(), media.begin(), media.end());
    Save(folder / "Show.SPARK", package::Kind::Presentation, entries);
    return spark::ReadSparkProject(folder / "Show.SPARK");
}

json Step(const std::string& title) {
    return {{"title", title}, {"bodies", json::array()}};
}

TEST(PresentationSteps, HaveInstructionsAndMedia) {
    const TestFolder folder;
    auto step = Step("Fasten the block");
    step["id"] = "step-7";
    step["text"] = "Put the block on the plate.\nTighten both screws in turns.";
    step["fasteners"] = json::array({{{"name", "Screw"}, {"size", "M6 x 45"}, {"torque", "10 Nm"}, {"count", 2}}});
    step["tools"] = json::array({{{"name", "Torque wrench"}, {"setting", "10 Nm"}, {"count", 0}, {"picture", "wrench.png"}}});
    step["notes"] = json::array({{{"kind", "warning"}, {"text", "Wear gloves."}}, {{"kind", "smell"}, {"text", "Of a later version"}}});
    step["attachments"] = json::array({{{"kind", "drawing"}, {"media", "plan.pdf"}, {"caption", "Plan"}, {"page", 3}},
                                       {{"kind", "hologram"}, {"media", "plan.pdf"}, {"caption", ""}},
                                       {{"kind", "picture"}, {"media", "gone.png"}, {"caption", ""}}});
    const auto project = Present(folder, json::array({step}), {{"media/plan.pdf", "drawing", 0}, {"media/wrench.png", "picture", 0}});
    ASSERT_TRUE(project) << project.error;
    ASSERT_EQ(project.value.steps.size(), 1U);
    const auto& read = project.value.steps[0];
    EXPECT_EQ(read.id, "step-7");
    EXPECT_EQ(read.text, "Put the block on the plate.\nTighten both screws in turns.");
    EXPECT_EQ(read.fasteners, (std::vector<core::Fastener>{{"Screw", "M6 x 45", "10 Nm", 2}}));
    EXPECT_EQ(read.tools, (std::vector<core::Tool>{{"Torque wrench", "10 Nm", 1, "wrench.png"}}));
    EXPECT_EQ(read.notes, (std::vector<core::Note>{{core::NoteKind::Warning, "Wear gloves."}, {core::NoteKind::Info, "Of a later version"}}));
    EXPECT_EQ(read.attachments, (std::vector<core::Attachment>{{core::MediaKind::Drawing, "plan.pdf", "Plan", 3}}));
    EXPECT_EQ(project.value.media, (std::map<std::string, std::string>{{"plan.pdf", "drawing"}, {"wrench.png", "picture"}}));
    EXPECT_EQ(project.value.model.warnings.size(), 2U) << "The hologram and the missing picture";
}

TEST(PresentationSteps, NeverShareAnId) {
    const TestFolder folder;
    auto first = Step("First");
    first["id"] = "step-2";
    auto second = Step("Second");
    second["id"] = "step-2";
    auto project = Present(folder, json::array({first, second, Step("Third")}));
    ASSERT_TRUE(project) << project.error;
    project.value.AddStep(0);
    std::set<std::string> ids;
    for (const auto& step : project.value.steps) {
        ids.insert(step.id);
    }
    EXPECT_EQ(ids.size(), 4U);
    EXPECT_TRUE(ids.contains("step-2"));
}

} // namespace
