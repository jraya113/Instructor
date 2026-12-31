#include "instructor/spark/spark_model.hpp"

#include "spark3d/package/documents.hpp"
#include "spark3d/package/package.hpp"
#include "test_files.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <fstream>

namespace {

using instructor::spark::ReadSparkModel;
using instructor::test::BoundsOf;
using instructor::test::Box;
using instructor::test::TestFolder;
using nlohmann::json;
using spark3d::kernel::KernelAdapter;
namespace package = spark3d::package;

std::string Brep(const instructor::core::Shape& shape) {
    const auto text = KernelAdapter::SerializeBrep(shape);
    EXPECT_TRUE(text) << text.error;
    return text.value;
}

json Feature(const std::string& type, const std::string& name, const std::string& body) {
    return {{"id", "feature_" + body}, {"type", type}, {"name", name}, {"outputBody", body}, {"suppressed", false}};
}

json Imported(const std::string& name, const std::string& body, const instructor::core::Shape& shape) {
    json feature = Feature("ImportedBody", name, body);
    feature["brep"] = Brep(shape);
    return feature;
}

json Component(const std::string& name, const std::string& body, const std::string& link, const spark3d::kernel::Vec3& at) {
    json feature = Feature("Component", name, body);
    feature["component"] = link;
    feature["plane"] = {{"origin", {at.x, at.y, at.z}}, {"normal", {0.0, 0.0, 1.0}}, {"xDir", {1.0, 0.0, 0.0}}};
    return feature;
}

/// Takes a vector, because JSON for Modern C++ reads a list with one entry in braces as that entry.
json DocumentWith(const std::vector<json>& features) {
    return {{"format", "SPARK3D document"}, {"version", 3}, {"features", features}};
}

package::Entry DocumentEntry(const json& document) {
    return {std::string(package::kDocumentEntry), document.dump(1), 3};
}

void Save(const std::filesystem::path& address, package::Kind kind, const std::vector<package::Entry>& entries) {
    const auto problem = package::SaveAt(address, kind, entries);
    ASSERT_EQ(problem, "");
}

std::string HashOf(const json& features) { // As FILE_FORMAT.md describes it
    std::uint64_t hash = 0xcbf29ce484222325U;
    for (const char c : features.dump()) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001b3U;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(hash));
    return text;
}

/// A part whose one feature Instructor cannot compute, with its finished body
std::vector<package::Entry> PartWithFinishedBody(const std::string& history = {}) {
    const json features = json::array({Feature("ExtrudeSketch", "Extrusion1", "body_1")});
    json document = DocumentWith(features.get<std::vector<json>>());
    document["records"] = {{"browser", {{"bodyNames", {{"body_1", "Shaft"}}}, {"bodyColors", {{"body_1", {0.0, 1.0, 0.0}}}}}}};
    const json shapes{{"version", 2},
                      {"history", history.empty() ? HashOf(features) : history},
                      {"bodies", json::array({{{"id", "body_1"}, {"name", "Solid1"}, {"file", "shapes/1.brep"}}})}};
    return {DocumentEntry(document), {std::string(package::kShapesEntry), shapes.dump(), 2}, {"shapes/1.brep", Brep(Box(10, 10, 50)), 0}};
}

TEST(SparkModel, ReadsFinishedBodiesWithTheirNamesAndColors) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    const auto model = ReadSparkModel(folder / "Shaft.SPARK");
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(model.value.roots.size(), 1U);
    const auto& body = model.value.roots.front();
    EXPECT_EQ(body.id, "body_1");
    EXPECT_EQ(body.name, "Shaft");
    EXPECT_EQ(body.color, (instructor::core::Color{0.0, 1.0, 0.0}));
    EXPECT_NEAR(BoundsOf(body.shape).max.z, 50.0, 1e-3);
    EXPECT_TRUE(model.value.warnings.empty());
}

TEST(SparkModel, IgnoresFinishedBodiesOfAnotherState) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody("0000000000000000"));
    const auto model = ReadSparkModel(folder / "Shaft.SPARK");
    ASSERT_FALSE(model);
    EXPECT_NE(model.error.find("save it again in Spark3D"), std::string::npos) << model.error;
}

TEST(SparkModel, PlacesThePartsOfAnAssembly) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    Save(folder / "Pump.SPARK", package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Component("Shaft:1", "body_1", "Shaft.SPARK", {0, 0, 0}),
                                      Component("Shaft:2", "body_2", "Shaft.SPARK", {100, 0, 7})}))});
    const auto model = ReadSparkModel(folder / "Pump.SPARK");
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(model.value.roots.size(), 2U);
    const auto& second = model.value.roots[1];
    EXPECT_EQ(second.id, "body_2") << "Presentations of Spark3D name the body of the assembly";
    EXPECT_EQ(second.name, "Shaft:2");
    EXPECT_NEAR(BoundsOf(second.shape).min.x, 100.0, 1e-3);
    EXPECT_NEAR(BoundsOf(second.shape).max.z, 57.0, 1e-3);
}

TEST(SparkModel, ReadsPartsInTheSameFileAndAssembliesInAssemblies) {
    const TestFolder folder;
    const auto file = folder / "Pump.SPARK";
    Save(file, package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Component("Unit:1", "body_1", "#parts/Unit", {0, 0, 10})}))});
    Save(package::AddressOf({file, "parts/Shaft"}), package::Kind::Part, PartWithFinishedBody());
    Save(package::AddressOf({file, "parts/Unit"}), package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Component("Shaft:1", "body_1", "#parts/Shaft", {0, 0, 0}),
                                      Component("Shaft:2", "body_2", "#parts/Shaft", {20, 0, 5})}))});
    const auto model = ReadSparkModel(file);
    ASSERT_TRUE(model) << model.error;
    EXPECT_TRUE(model.value.roots.at(0).IsAssembly());
    const auto* inner = FindNode(model.value, "body_1/body_2");
    ASSERT_NE(inner, nullptr);
    EXPECT_NEAR(BoundsOf(inner->shape).min.z, 15.0, 1e-3) << "Both places count";
}

TEST(SparkModel, OpensThePresentedModel) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    const json presentation{{"format", "SPARK3D presentation"}, {"version", 2}, {"model", "Shaft.SPARK"}, {"views", json::array()}};
    Save(folder / "Show.SPARK", package::Kind::Presentation, {{std::string(package::kPresentationEntry), presentation.dump(), 2}});
    const auto model = ReadSparkModel(folder / "Show.SPARK");
    ASSERT_TRUE(model) << model.error;
    EXPECT_EQ(PartsOf(model.value).size(), 1U);
}

TEST(SparkModel, MakesStandardParts) {
    const TestFolder folder;
    Save(folder / "Screws.SPARK", package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Component("Screw:1", "body_1", "library:iso-4017?size=M8&length=30", {0, 0, 100}),
                                      Component("Screw:2", "body_2", "library:iso-4017?size=M8&length=30", {50, 0, 100}),
                                      Component("Odd:1", "body_3", "library:iso-4017?size=M8.5&length=30", {})}))});
    const auto model = ReadSparkModel(folder / "Screws.SPARK");
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(model.value.roots.size(), 2U);
    const auto screw = BoundsOf(model.value.roots[1].shape);
    EXPECT_NEAR(screw.min.z, 70.0, 0.05) << "The shank goes down from the head";
    EXPECT_NEAR(screw.max.z, 105.3, 0.05) << "An M8 head is 5.3 mm high";
    EXPECT_NEAR((screw.min.x + screw.max.x) / 2.0, 50.0, 0.05);
    ASSERT_EQ(model.value.warnings.size(), 1U);
    EXPECT_NE(model.value.warnings[0].find("Odd:1"), std::string::npos);
}

TEST(SparkModel, TakesTheStepsOfAPresentation) {
    const TestFolder folder;
    Save(folder / "Pump.SPARK", package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Imported("Housing", "body_1", Box(9, 9, 9)), Imported("Lid", "body_2", Box(9, 9, 1, {0, 0, 9}))}))});
    const auto view = [](int id, const char* title) {
        return json{{"id", id}, {"steps", {{{"title", title}, {"bodies", {"body_1"}}}, {{"title", ""}, {"bodies", {"body_2", "body_9"}}}}}};
    };
    json presentation{{"format", "SPARK3D presentation"}, {"version", 2}, {"model", "Pump.SPARK"}, {"shown", 2}};
    presentation["views"] = json::array({view(1, "Other"), view(2, "Start here")});
    Save(folder / "Show.SPARK", package::Kind::Presentation, {{std::string(package::kPresentationEntry), presentation.dump(), 2}});
    const auto project = instructor::spark::ReadSparkProject(folder / "Show.SPARK");
    ASSERT_TRUE(project) << project.error;
    const auto& steps = project.value.steps;
    ASSERT_EQ(steps.size(), 2U);
    EXPECT_EQ(steps[0].title, "Start here") << "From the view that is shown";
    EXPECT_EQ(steps[1].title, "Lid") << "A step without a title gets the name of its part";
    EXPECT_EQ(steps[1].parts, (std::vector<std::string>{"body_2", "body_9"})) << "Unknown bodies can come back";
    EXPECT_EQ(project.value.PartsStillMissing(0), (std::set<std::string>{"body_2"}));
}

TEST(SparkModel, ShowsTheRestWhenAPartIsMissing) {
    const TestFolder folder;
    Save(folder / "Pump.SPARK", package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Component("Gone:1", "body_1", "Gone.SPARK", {}),
                                      Component("M8 screw:1", "body_2", "library:bolt?size=M8", {}),
                                      Component("Far:1", "body_3", "//server/share/Far.SPARK", {}),
                                      Component("Self:1", "body_4", "Pump.SPARK", {}), Imported("Housing", "body_5", Box(9, 9, 9))}))});
    const auto model = ReadSparkModel(folder / "Pump.SPARK");
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(model.value.roots.size(), 1U);
    EXPECT_EQ(model.value.roots[0].name, "Housing");
    EXPECT_EQ(model.value.warnings.size(), 4U);
    EXPECT_EQ(model.value.notShown, (std::vector<std::string>{"Gone:1", "M8 screw:1", "Far:1", "Self:1"}));
}

TEST(SparkModel, SaysWhenAnAssemblyMakesShapesItself) {
    const TestFolder folder;
    Save(folder / "Frame.SPARK", package::Kind::Assembly,
         {DocumentEntry(DocumentWith({Imported("Housing", "body_1", Box(9, 9, 9)), Feature("LinearPattern", "Pattern1", "body_2")}))});
    const auto model = ReadSparkModel(folder / "Frame.SPARK");
    ASSERT_TRUE(model) << model.error;
    EXPECT_EQ(model.value.roots.size(), 1U);
    EXPECT_EQ(model.value.warnings.size(), 1U);
    EXPECT_EQ(model.value.notShown, std::vector<std::string>{"Frame (1 feature)"});
}

TEST(SparkModel, UsesTheCopyOfALinkedPart) {
    const TestFolder folder;
    Save(folder / "Shaft.SPARK", package::Kind::Part, PartWithFinishedBody());
    std::ifstream in(folder / "Shaft.SPARK", std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    in.close();
    std::filesystem::remove(folder / "Shaft.SPARK");
    auto component = Component("Shaft:1", "body_1", "Shaft.SPARK", {});
    component["componentContent"] = "abc123";
    Save(folder / "Pump.SPARK", package::Kind::Assembly, {DocumentEntry(DocumentWith({component})), {"linked/abc123.SPARK", bytes, 0}});
    const auto model = ReadSparkModel(folder / "Pump.SPARK");
    ASSERT_TRUE(model) << model.error;
    EXPECT_TRUE(model.value.warnings.empty());
    EXPECT_NEAR(BoundsOf(model.value.roots.at(0).shape).max.z, 50.0, 1e-3);
}

TEST(SparkModel, NeverShowsAnotherVersionOfAPart) {
    const TestFolder folder;
    auto part = PartWithFinishedBody();
    json document = json::parse(part.front().data);
    document["configurations"] = {{"active", "50 mm"}, {"rows", json::array({{{"name", "50 mm"}}, {{"name", "80 mm"}}})}};
    part.front() = DocumentEntry(document);
    Save(folder / "Shaft.SPARK", package::Kind::Part, part);
    auto same = Component("Shaft:1", "body_1", "Shaft.SPARK", {});
    same["configuration"] = "50 mm";
    auto other = Component("Shaft:2", "body_2", "Shaft.SPARK", {100, 0, 0});
    other["configuration"] = "80 mm";
    const auto whatItHas = Component("Shaft:3", "body_3", "Shaft.SPARK", {200, 0, 0});
    Save(folder / "Pump.SPARK", package::Kind::Assembly, {DocumentEntry(DocumentWith({same, other, whatItHas}))});
    const auto model = ReadSparkModel(folder / "Pump.SPARK");
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(model.value.roots.size(), 2U);
    EXPECT_EQ(model.value.roots[0].id, "body_1");
    EXPECT_EQ(model.value.roots[1].id, "body_3");
    ASSERT_EQ(model.value.warnings.size(), 1U);
    EXPECT_NE(model.value.warnings[0].find("Shaft:2"), std::string::npos);
    EXPECT_NE(model.value.warnings[0].find("80 mm"), std::string::npos);
    EXPECT_EQ(model.value.notShown, (std::vector<std::string>{"Shaft:2 (version 80 mm)"}));
}

TEST(SparkModel, RefusesNewerFiles) {
    const TestFolder folder;
    json document = DocumentWith({Imported("Housing", "body_1", Box(1, 1, 1))});
    document["version"] = 4;
    Save(folder / "New.SPARK", package::Kind::Part, {DocumentEntry(document)});
    EXPECT_NE(ReadSparkModel(folder / "New.SPARK").error.find("newer version"), std::string::npos);
}

TEST(SparkModel, ReadsTheTextOfOldFiles) {
    const TestFolder folder;
    json document = DocumentWith({Imported("Housing", "body_1", Box(1, 1, 1))});
    document["version"] = 1;
    std::ofstream(folder / "Old.spark3d") << document.dump();
    const auto model = ReadSparkModel(folder / "Old.spark3d");
    ASSERT_TRUE(model) << model.error;
    EXPECT_EQ(model.value.roots.at(0).name, "Housing");
}

} // namespace
