#include "instructor/assistant/instruction_check.hpp"
#include "instructor/assistant/model_report.hpp"
#include "instructor/assistant/step_changes.hpp"
#include "instructor/core/fixtures.hpp"
#include "test_files.hpp"

namespace {

using instructor::assistant::AddSteps;
using instructor::assistant::ChangeStep;
using instructor::assistant::CheckInstruction;
using instructor::assistant::DescribeInstruction;
using instructor::assistant::DescribeNeighbors;
using instructor::assistant::DescribeParts;
using instructor::assistant::MoveStep;
using instructor::assistant::PartBoxes;
using instructor::assistant::RemoveSteps;
using instructor::core::Node;
using instructor::core::Project;
using instructor::test::Box;
using nlohmann::json;

/// A plate with a post on it, two equal screws in the plate, and an assembly of two parts far away
Project Stand() {
    Project project;
    project.title = "Stand";
    project.model.name = "Stand";
    project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}},
                           {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}},
                           {"", "Screw M4 x 10:1", Box(4, 4, 10, {2, 2, 0}), std::nullopt, {}},
                           {"", "Screw M4 x 10:2", Box(4, 4, 10, {40, 2, 0}), std::nullopt, {}},
                           {"", "Lamp", {}, std::nullopt, {Node{"", "Bulb", Box(3, 3, 3, {100, 0, 0}), std::nullopt, {}}, Node{"", "Cap", Box(3, 3, 3, {103, 0, 0}), std::nullopt, {}}}}};
    AssignIdsFromNames(project.model);
    return project;
}

json Entry(const json& list, const std::string& name) {
    for (const auto& entry : list) {
        if (entry["name"] == name) {
            return entry;
        }
    }
    return {};
}

TEST(ModelReport, ListsPartsWithEqualOnesTogether) {
    const auto project = Stand();
    const PartBoxes boxes(project.model);
    const auto all = DescribeParts(project, {}, boxes);
    ASSERT_TRUE(all) << all.error;
    EXPECT_EQ(all.value["parts"], 6);
    const auto screws = Entry(all.value["contains"], "Screw M4 x 10");
    EXPECT_EQ(screws["ids"], json({"Screw M4 x 10:1", "Screw M4 x 10:2"}));
    EXPECT_EQ(screws["fastener"], true);
    EXPECT_EQ(screws["size"], json({4.0, 4.0, 10.0}));
    EXPECT_EQ(screws["centers"][1], json({42.0, 4.0, 5.0}));
    EXPECT_EQ(Entry(all.value["contains"], "Lamp")["contains"][0]["ids"][0], "Lamp/Bulb");

    const auto top = DescribeParts(project, {.depth = 1}, boxes);
    EXPECT_EQ(Entry(top.value["contains"], "Lamp")["opened"], false);
    EXPECT_TRUE(top.value.contains("remark"));
    EXPECT_EQ(DescribeParts(project, {.in = "Lamp"}, boxes).value["contains"].size(), 2U);
    EXPECT_EQ(DescribeParts(project, {.search = "scREW"}, boxes).value["found"].size(), 1U);
    EXPECT_FALSE(DescribeParts(project, {.in = "Pump"}, boxes));
}

TEST(ModelReport, OpensFewerLevelsOfLargeModels) {
    Project project;
    for (int i = 0; i < 20; ++i) {
        Node unit{"", "Unit " + std::string(1, static_cast<char>('A' + i)), {}, std::nullopt, {}};
        for (int j = 0; j < 20; ++j) {
            unit.children.push_back({"", "Part " + std::string(1, static_cast<char>('A' + j)), Box(1, 1, 1 + j), std::nullopt, {}});
        }
        project.model.roots.push_back(unit);
    }
    AssignIdsFromNames(project.model);
    const auto parts = DescribeParts(project, {}, PartBoxes(project.model));
    EXPECT_EQ(parts.value["contains"].size(), 20U);
    EXPECT_EQ(parts.value["contains"][0]["opened"], false);
}

TEST(ModelReport, BoxesKnowTheirModel) {
    auto project = Stand();
    const PartBoxes boxes(project.model);
    EXPECT_TRUE(boxes.Fit(project.model));
    EXPECT_FALSE(boxes.Fit(Stand().model)); // Equal, but other shapes
    project.model.roots.pop_back();
    EXPECT_FALSE(boxes.Fit(project.model));
}

TEST(ModelReport, FindsWhatAScrewHolds) {
    const auto project = Stand();
    const PartBoxes boxes(project.model);
    const auto screw = DescribeNeighbors(project, {"Screw M4 x 10:1"}, 0.2, boxes);
    ASSERT_TRUE(screw) << screw.error;
    const auto found = screw.value["neighbors"]["Screw M4 x 10:1"];
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0]["id"], "Plate");
    EXPECT_EQ(found[0]["how"], "overlaps");
    const auto post = DescribeNeighbors(project, {"Post", "Lamp"}, 0.2, boxes);
    EXPECT_EQ(post.value["neighbors"]["Post"][0]["how"], "touches");
    EXPECT_EQ(post.value["neighbors"]["Lamp"].size(), 0U); // Its own parts are no neighbors.
    const auto far = DescribeNeighbors(project, {"Post"}, 14.0, boxes);
    EXPECT_EQ(Entry(far.value["neighbors"]["Post"], "Screw M4 x 10:2")["how"], json()); // 15.2 mm away
    EXPECT_FALSE(DescribeNeighbors(project, {"Pump"}, 0.2, boxes));
}

TEST(StepChanges, HidesPartsInOneStep) {
    auto project = Stand();
    ASSERT_TRUE(AddSteps(project, {{{"title", "Post"}, {"parts", {"Post"}}, {"hidden", {"Lamp"}}, {"see_through", {"Plate"}}}}, "", {}));
    EXPECT_EQ(project.steps[0].hidden, (std::set<std::string>{"Lamp"}));
    EXPECT_EQ(project.steps[0].seeThrough, (std::set<std::string>{"Plate"}));
    const auto step = DescribeInstruction(project)["steps"][0];
    EXPECT_EQ(step["hidden"], json({"Lamp"}));
    EXPECT_EQ(step["see_through"], json({"Plate"}));
    EXPECT_FALSE(ChangeStep(project, project.steps[0].id, {{"hidden", {"Pump"}}}, {})) << "There is no such part";
    ASSERT_TRUE(ChangeStep(project, project.steps[0].id, {{"hidden", json::array()}}, {}));
    EXPECT_TRUE(project.steps[0].hidden.empty());
    EXPECT_EQ(project.steps[0].seeThrough.size(), 1U) << "Only what is named changes";
}

TEST(StepChanges, AddStepsWithAllTheirFields) {
    auto project = Stand();
    const json steps{{{"title", "Place the plate"}, {"text", "Lay it flat."}, {"parts", {"Plate"}}, {"comes_from", {{{"part", "Plate"}, {"side", "below"}}}}},
                     {{"title", "Screw it down"},
                      {"parts", {"Screw M4 x 10:1", "Screw M4 x 10:2"}},
                      {"tools", {{{"name", "Hex key"}, {"setting", "3 mm"}}, {{"name", "Magic wand"}}}},
                      {"notes", {{{"kind", "warning"}, {"text", "Sharp"}}}}}};
    const auto first = AddSteps(project, steps, "", [](const auto& tool) { return "picture of " + tool.kind; });
    ASSERT_TRUE(first) << first.error;
    EXPECT_EQ(first.value, 0U);
    ASSERT_EQ(project.steps.size(), 2U);
    EXPECT_NE(project.steps[0].id, project.steps[1].id);
    EXPECT_EQ(project.steps[0].arrivals.at("Plate").z, -1.0);
    const auto& second = project.steps[1];
    ASSERT_EQ(second.fasteners.size(), 1U); // Filled from the names
    EXPECT_EQ(second.fasteners[0].count, 2);
    EXPECT_EQ(second.fasteners[0].torque, "");
    EXPECT_EQ(project.media.at(second.tools[0].picture), "picture of hex_key");
    EXPECT_EQ(second.tools[1].picture, "");
    EXPECT_EQ(second.notes[0].kind, instructor::core::NoteKind::Warning);
    const auto told = DescribeInstruction(project)["steps"][0];
    EXPECT_EQ(told["comes_from"], json({{{"part", "Plate"}, {"side", "below"}}}));
}

TEST(StepChanges, AMistakeChangesNothing) {
    auto project = Stand();
    ASSERT_TRUE(AddSteps(project, {{{"title", "Lamp"}, {"parts", {"Lamp"}}}}, "", {}));
    const auto before = project.steps;
    const auto refused = [&](const json& step) {
        const auto result = AddSteps(project, {{{"title", "Good"}, {"parts", {"Plate"}}}, step}, "", {});
        EXPECT_FALSE(result);
        EXPECT_EQ(project.steps, before);
        return result.error;
    };
    EXPECT_NE(refused({{"title", "A"}, {"parts", {"Nothing"}}}).find("step 2"), std::string::npos);
    EXPECT_NE(refused({{"title", "A"}, {"parts", {"Lamp/Bulb"}}}).find("already"), std::string::npos); // Within the assembly
    EXPECT_NE(refused({{"title", "A"}, {"parts", {"Plate"}}}).find("already"), std::string::npos);
    EXPECT_NE(refused({{"title", "A"}, {"parts", {"Post", "Post"}}}).find("twice"), std::string::npos);
    EXPECT_NE(refused({{"title", ""}}).find("title"), std::string::npos);
    EXPECT_NE(refused({{"title", "A"}, {"comes_from", {{{"part", "Post"}, {"side", "above"}}}}}).find("comes_from"), std::string::npos);
    EXPECT_FALSE(AddSteps(project, {{{"title", "A"}}}, "step_99", {}));
}

TEST(StepChanges, ChangeMoveAndRemove) {
    auto project = Stand();
    ASSERT_TRUE(AddSteps(project, {{{"title", "A"}, {"parts", {"Plate"}}}, {{"title", "B"}, {"text", "Keep"}, {"parts", {"Screw M4 x 10:1"}}}, {{"title", "C"}}}, "", {}));
    const auto a = project.steps[0].id;
    const auto b = project.steps[1].id;
    const auto c = project.steps[2].id;
    ASSERT_TRUE(AddSteps(project, {{{"title", "First"}}}, "start", {}));
    EXPECT_EQ(project.steps[0].title, "First");
    project.steps[2].notes = {{instructor::core::NoteKind::Check, "", instructor::core::Question{"q", "", "How long?", {}, {}, {}, "", "", true}}};
    ASSERT_TRUE(ChangeStep(project, b, {{"parts", {"Screw M4 x 10:1", "Screw M4 x 10:2"}}, {"notes", {{{"kind", "info"}, {"text", "New"}}}}}, {}));
    EXPECT_EQ(project.steps[2].text, "Keep");
    EXPECT_EQ(project.steps[2].fasteners[0].count, 2);
    ASSERT_EQ(project.steps[2].notes.size(), 2U); // The question of the person is still there.
    EXPECT_TRUE(project.steps[2].notes[0].question);

    project.steps[3].after = {a};
    const auto moved = MoveStep(project, a, c);
    ASSERT_TRUE(moved);
    EXPECT_EQ(moved.value, 3U);
    EXPECT_EQ(project.steps[3].id, a);
    EXPECT_TRUE(project.steps[2].after.empty()); // It cannot wait for a later one.
    EXPECT_EQ(MoveStep(project, a, "start").value, 0U);
    ASSERT_TRUE(RemoveSteps(project, {a, c}));
    EXPECT_EQ(project.steps.size(), 2U);
    EXPECT_FALSE(RemoveSteps(project, {b, a}));
    EXPECT_EQ(project.steps.size(), 2U);
}

TEST(InstructionCheck, FindsWhatIsMissing) {
    auto project = Stand();
    ASSERT_TRUE(AddSteps(project, {{{"title", "A"}, {"text", "Do"}, {"parts", {"Plate", "Post", "Lamp"}}}, {{"title", "B"}, {"parts", {"Screw M4 x 10:1"}}}}, "", {}));
    const auto problems = CheckInstruction(project);
    ASSERT_EQ(problems.size(), 3U);
    EXPECT_EQ(problems[0]["parts"], json({"Screw M4 x 10:2"}));
    EXPECT_EQ(problems[1]["steps"], json({project.steps[1].id})); // No text
    EXPECT_EQ(problems[2]["steps"], json({project.steps[1].id})); // No torque
}

TEST(InstructionCheck, FixturesBelongToNoStep) {
    auto project = Stand();
    project.model.roots.back().name = "Welding_Jig 2"; // Was the lamp. Its ID stays.
    EXPECT_EQ(CheckInstruction(project)[0]["parts"], json({"Lamp"}));
    MarkAsFixture(project, "Lamp");
    const auto problems = CheckInstruction(project);
    ASSERT_EQ(problems.size(), 1U);
    EXPECT_EQ(problems[0]["count"], 4); // No step adds these, and the fixture is not among them.
    const auto entry = Entry(DescribeParts(project, {}, PartBoxes(project.model)).value["contains"], "Welding_Jig 2");
    EXPECT_EQ(entry["fixture"], true);
    EXPECT_FALSE(entry.contains("contains")); // In one piece
    EXPECT_NE(AddSteps(project, {{{"title", "A"}, {"parts", {"Lamp/Bulb"}}}}, "", {}).error.find("fixture"), std::string::npos);
}

TEST(StepChanges, GroupsTheStepsIntoPhases) {
    using instructor::assistant::SetPhases;
    auto project = Stand();
    ASSERT_TRUE(AddSteps(project, {{{"title", "A"}}, {{"title", "B"}}, {{"title", "C"}}}, "", {}));
    const auto id = [&](std::size_t i) { return project.steps[i].id; };
    const auto first = SetPhases(project, {{{"name", "Frame"}, {"first_step", id(1)}}, {{"name", "Finish"}, {"first_step", id(2)}}});
    ASSERT_TRUE(first) << first.error;
    EXPECT_EQ(first.value, 1U);
    const auto told = DescribeInstruction(project);
    EXPECT_EQ(told["phases"], json({"Frame", "Finish"}));
    EXPECT_FALSE(told["steps"][0].contains("phase"));
    EXPECT_EQ(told["steps"][1]["phase"], "Frame");

    const auto before = project;
    EXPECT_FALSE(SetPhases(project, {{{"name", "Late"}, {"first_step", id(2)}}, {{"name", "Early"}, {"first_step", id(0)}}}));
    EXPECT_FALSE(SetPhases(project, {{{"name", "One"}, {"first_step", id(0)}}, {{"name", "Two"}, {"first_step", id(0)}}}));
    EXPECT_FALSE(SetPhases(project, {{{"name", "Same"}, {"first_step", id(0)}}, {{"name", "Same"}, {"first_step", id(1)}}}));
    EXPECT_FALSE(SetPhases(project, {{{"name", ""}, {"first_step", id(0)}}}));
    EXPECT_FALSE(SetPhases(project, {{{"name", "Lost"}, {"first_step", "step-99"}}}));
    EXPECT_EQ(project.phases, before.phases);
    EXPECT_EQ(project.steps, before.steps) << "A mistake changes nothing";

    ASSERT_TRUE(SetPhases(project, {{{"name", "Finish"}, {"first_step", id(1)}}}));
    ASSERT_EQ(project.phases.size(), 1U);
    EXPECT_EQ(project.phases[0].id, before.phases[1].id) << "The same name is the same phase";
    EXPECT_EQ(project.steps[2].phase, project.phases[0].id);
    ASSERT_TRUE(SetPhases(project, json::array()));
    EXPECT_TRUE(project.phases.empty() && project.steps[1].phase.empty());
}

} // namespace
