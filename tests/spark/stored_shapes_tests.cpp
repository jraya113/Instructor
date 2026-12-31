// Shapes that an assembly stores beside those of its parts: version 3 of shapes.json
#include "instructor/spark/spark_model.hpp"

#include "spark3d/package/revisions.hpp"
#include "spark_files.hpp"

#include <map>

namespace {

using namespace instructor::test;
using instructor::spark::ReadSparkModel;

json PlaceAt(double x) {
    return {{"origin", {x, 0.0, 0.0}}, {"normal", {0.0, 0.0, 1.0}}, {"xDir", {1.0, 0.0, 0.0}}};
}

json Body(const std::string& id, const std::string& name, const std::string& file) {
    return {{"id", id}, {"name", name}, {"file", file}};
}

json CopyOf(const std::string& original, const std::string& id, const std::string& name, double x) {
    return {{"id", id}, {"name", name}, {"copyOf", original}, {"place", PlaceAt(x)}};
}

/// What an assembly stores, and the shape of each file in it
struct Stored {
    std::vector<json> bodies;
    std::map<std::string, std::string> parts;
    std::vector<std::string> removed{};
    std::map<std::string, instructor::core::Shape> files{};
};

void SaveAssembly(const std::filesystem::path& address, const std::vector<json>& features, const Stored& stored) {
    json shapes{{"version", 3}, {"displayOnly", true}, {"history", HashOf(json(features))}, {"bodies", stored.bodies}, {"parts", stored.parts}};
    if (!stored.removed.empty()) {
        shapes["removed"] = stored.removed;
    }
    std::vector<package::Entry> entries{DocumentEntry(DocumentWith(features)), {std::string(package::kShapesEntry), shapes.dump(), 3}};
    for (const auto& [name, shape] : stored.files) {
        entries.push_back({name, Brep(shape), 0});
    }
    Save(address, package::Kind::Assembly, entries);
}

std::vector<std::string> IdsOf(const instructor::core::Model& model) {
    std::vector<std::string> ids;
    ForEachNode(model, [&ids](const auto& node) { ids.push_back(node.id); });
    return ids;
}

TEST(StoredShapes, AddsReplacesCopiesAndRemoves) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    SaveAssembly(folder / "Frame.SPARK",
                 {Component("Shaft:1", "body_1", "Shaft.SPARK", {}), Component("Shaft:2", "body_2", "Shaft.SPARK", {100, 0, 0}),
                  Component("Shaft:3", "body_3", "Shaft.SPARK", {200, 0, 0}), Feature("LinearPattern", "Pattern1", "body_4")},
                 {{Body("body_2", "Cut", "shapes/1.brep"), CopyOf("body_1", "body_4", "Copy", 30), CopyOf("body_2", "body_5", "Copy of the cut", 40)},
                  {{"Shaft.SPARK", package::ContentAt(folder / "Shaft.SPARK")}},
                  {"body_3"},
                  {{"shapes/1.brep", Box(10, 10, 20, {100, 0, 0})}}});
    const auto model = ReadSparkModel(folder / "Frame.SPARK");
    ASSERT_TRUE(model) << model.error;
    EXPECT_TRUE(model.value.warnings.empty()) << model.value.warnings.front();
    EXPECT_TRUE(model.value.notShown.empty());
    ASSERT_EQ(IdsOf(model.value), (std::vector<std::string>{"body_1", "body_2", "body_4", "body_5"}));
    const auto& roots = model.value.roots;
    EXPECT_NEAR(BoundsOf(roots[1].shape).max.z, 20.0, 1e-3) << "As the assembly cut it";
    EXPECT_EQ(roots[1].color, (instructor::core::Color{0.0, 1.0, 0.0})) << "Still that of the part";
    EXPECT_NEAR(BoundsOf(roots[2].shape).min.x, 30.0, 1e-3);
    EXPECT_NEAR(BoundsOf(roots[2].shape).max.z, 50.0, 1e-3);
    EXPECT_EQ(roots[2].color, (instructor::core::Color{0.0, 1.0, 0.0}));
    EXPECT_NEAR(BoundsOf(roots[3].shape).min.x, 140.0, 1e-3);
    EXPECT_NEAR(BoundsOf(roots[3].shape).max.z, 20.0, 1e-3);
}

TEST(StoredShapes, DoNotCountWhenAPartHasChanged) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    SaveAssembly(folder / "Frame.SPARK", {Component("Shaft:1", "body_1", "Shaft.SPARK", {}), Feature("LinearPattern", "Pattern1", "body_2")},
                 {{CopyOf("body_1", "body_2", "Copy", 30)}, {{"Shaft.SPARK", "another content"}}});
    const auto model = ReadSparkModel(folder / "Frame.SPARK");
    ASSERT_TRUE(model) << model.error;
    EXPECT_EQ(IdsOf(model.value), std::vector<std::string>{"body_1"});
    EXPECT_EQ(model.value.notShown, std::vector<std::string>{"Frame (1 feature)"});
    ASSERT_EQ(model.value.warnings.size(), 1U);
    EXPECT_NE(model.value.warnings[0].find("save it again"), std::string::npos) << model.value.warnings[0];
}

TEST(StoredShapes, LookAtTheLinkedPartsInAnAssemblyToo) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    const auto saveAll = [&](const std::string& contentOfShaft) {
        auto shaft = Component("Shaft:1", "body_1", "Shaft.SPARK", {});
        shaft["componentContent"] = contentOfShaft;
        auto second = Component("Shaft:2", "body_2", "Shaft.SPARK", {0, 20, 0}); // A unit with one part is shown as that part
        second["componentContent"] = contentOfShaft;
        Save(folder / "Unit.SPARK", package::Kind::Assembly, {DocumentEntry(DocumentWith({shaft, second}))});
        SaveAssembly(folder / "Frame.SPARK", {Component("Unit:1", "body_1", "Unit.SPARK", {}), Feature("LinearPattern", "Pattern1", "body_2")},
                     {{CopyOf("body_1", "body_2", "Unit:2", 30)}, {{"Unit.SPARK", package::ContentAt(folder / "Unit.SPARK")}}});
        return ReadSparkModel(folder / "Frame.SPARK");
    };
    const auto same = saveAll(package::ContentAt(folder / "Shaft.SPARK"));
    ASSERT_TRUE(same) << same.error;
    EXPECT_TRUE(same.value.notShown.empty());
    ASSERT_EQ(IdsOf(same.value), (std::vector<std::string>{"body_1", "body_1/body_1", "body_1/body_2", "body_2", "body_2/body_1", "body_2/body_2"}))
        << "A copy of a whole unit";
    EXPECT_NEAR(BoundsOf(FindNode(same.value, "body_2/body_1")->shape).min.x, 30.0, 1e-3);

    const auto changed = saveAll("the content before");
    ASSERT_TRUE(changed) << changed.error;
    EXPECT_EQ(IdsOf(changed.value), (std::vector<std::string>{"body_1", "body_1/body_1", "body_1/body_2"}));
    EXPECT_EQ(changed.value.notShown, std::vector<std::string>{"Frame (1 feature)"});
}

TEST(StoredShapes, HaveThePartsOfOtherVersions) {
    const TestFolder folder;
    const auto file = folder / "Pump.SPARK";
    auto part = PartWithFinishedBody();
    json document = json::parse(part.front().data);
    document["configurations"] = {{"active", "50 mm"}, {"rows", json::array({{{"name", "50 mm"}}, {{"name", "80 mm"}}})}};
    part.front() = DocumentEntry(document);
    std::vector<json> features;
    for (int i = 1; i <= 3; ++i) {
        features.push_back(Component("Shaft:" + std::to_string(i), "body_" + std::to_string(i), "#parts/Shaft", {100.0 * i, 0, 0}));
        features.back()["configuration"] = "80 mm";
    }
    Save(file, package::Kind::Assembly, {DocumentEntry(DocumentWith(features))});
    Save(package::AddressOf({file, "parts/Shaft"}), package::Kind::Part, part);
    SaveAssembly(file, features,
                 {{Body("body_1", "Shaft:1", "shapes/1.brep"), CopyOf("body_1", "body_2", "Shaft:2", 100)},
                  {{"#parts/Shaft", package::ContentAt(package::AddressOf({file, "parts/Shaft"}))}},
                  {},
                  {{"shapes/1.brep", Box(10, 10, 80, {100, 0, 0})}}});
    const auto model = ReadSparkModel(file);
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(IdsOf(model.value), (std::vector<std::string>{"body_1", "body_2"}));
    EXPECT_NEAR(BoundsOf(model.value.roots[1].shape).max.z, 80.0, 1e-3);
    EXPECT_NEAR(BoundsOf(model.value.roots[1].shape).min.x, 200.0, 1e-3);
    EXPECT_EQ(model.value.notShown, std::vector<std::string>{"Shaft:3 (version 80 mm)"}) << "Assemblies of earlier versions have no body for it";
}

TEST(StoredShapes, SayWhenTheOriginalOfACopyIsMissing) {
    const TestFolder folder;
    SaveAssembly(folder / "Frame.SPARK",
                 {Component("Gone:1", "body_1", "Gone.SPARK", {}), Imported("Housing", "body_2", Box(9, 9, 9)), Feature("LinearPattern", "Pattern1", "body_3")},
                 {{Body("body_2", "Housing", "shapes/1.brep"), CopyOf("body_1", "body_3", "Gone:2", 30)},
                  {{"Gone.SPARK", "some content"}},
                  {},
                  {{"shapes/1.brep", Box(9, 9, 9)}}});
    const auto model = ReadSparkModel(folder / "Frame.SPARK");
    ASSERT_TRUE(model) << model.error;
    EXPECT_EQ(IdsOf(model.value), std::vector<std::string>{"body_2"});
    EXPECT_EQ(model.value.notShown, (std::vector<std::string>{"Gone:1", "Gone:2"}));
}

TEST(StoredShapes, AreAllThereIsInAPart) {
    const TestFolder folder;
    auto part = PartWithFinishedBody();
    json shapes = json::parse(part[1].data);
    shapes["version"] = 3;
    shapes["displayOnly"] = true;
    part[1].data = shapes.dump();
    Save(folder / "Sheet.SPARK", package::Kind::Part, part);
    const auto model = ReadSparkModel(folder / "Sheet.SPARK");
    ASSERT_TRUE(model) << model.error;
    EXPECT_EQ(IdsOf(model.value), std::vector<std::string>{"body_1"});
    EXPECT_TRUE(model.value.notShown.empty());
}

/// Spark3D called copies after the mirror or pattern, and later after their part. The IDs are the same.
TEST(StoredShapes, CopiesHaveTheNamesThatSpark3dGivesThem) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    json mirror{{"id", "feat_2"}, {"type", "Mirror"}, {"name", "Mirror1"}, {"outputBody", "feat_2"}, {"targetBody", "body_1"}, {"suppressed", false}};
    json pattern{{"id", "feat_3"}, {"type", "PatternCircular"}, {"name", "Pattern1"}, {"outputBody", "feat_3"}, {"targetBody", "body_1"}, {"suppressed", false}};
    const auto save = [&](const std::string& mirrored, const std::string& copy) {
        SaveAssembly(folder / "Frame.SPARK", {Component("Shaft:1", "body_1", "Shaft.SPARK", {}), mirror, pattern},
                     {{Body("feat_2_copy1", mirrored, "shapes/1.brep"), CopyOf("body_1", "feat_3_copy1", copy, 60)},
                      {{"Shaft.SPARK", package::ContentAt(folder / "Shaft.SPARK")}},
                      {},
                      {{"shapes/1.brep", Box(10, 10, 50, {-30, 0, 0})}}});
        const auto model = ReadSparkModel(folder / "Frame.SPARK");
        EXPECT_TRUE(model) << model.error;
        EXPECT_EQ(IdsOf(model.value), (std::vector<std::string>{"body_1", "feat_2_copy1", "feat_3_copy1"}));
        return std::pair{FindNode(model.value, "feat_2_copy1")->name, FindNode(model.value, "feat_3_copy1")->name};
    };
    EXPECT_EQ(save("Mirror1", "Pattern1"), (std::pair<std::string, std::string>{"Shaft (mirrored)", "Shaft:2"}));
    EXPECT_EQ(save("Shaft:2", "Shaft:3"), (std::pair<std::string, std::string>{"Shaft:2", "Shaft:3"}));
}

} // namespace
