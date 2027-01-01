// Files that Spark3D saved itself. The other tests make their files from its description of the format.
#include "instructor/core/fasteners.hpp"
#include "instructor/spark/spark_model.hpp"

#include "spark_files.hpp"

#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <numbers>

namespace {

using namespace instructor::test;
using instructor::spark::ReadSparkModel;

const std::filesystem::path kFiles = INSTRUCTOR_SPARK_FILES;

double VolumeOf(const instructor::core::Shape& shape) {
    const auto volume = KernelAdapter::ComputeVolume(shape);
    EXPECT_TRUE(volume) << volume.error;
    return volume.value;
}

/// The first cover has the hole, and the second one does not.
void ExpectBothCovers(const instructor::core::Model& model) {
    EXPECT_TRUE(model.warnings.empty()) << model.warnings.front();
    EXPECT_TRUE(model.notShown.empty()) << model.notShown.front();
    ASSERT_EQ(model.roots.size(), 2U);
    const auto& first = model.roots[0];
    const auto& second = model.roots[1];
    EXPECT_EQ(first.id, "body_1");
    EXPECT_EQ(first.name, "Cover:1");
    EXPECT_NEAR(VolumeOf(first.shape), 11162.85, 0.01);
    EXPECT_NEAR(BoundsOf(first.shape).min.x, -40.051, 1e-3);
    EXPECT_NEAR(BoundsOf(first.shape).min.z, 10.819, 1e-3);
    EXPECT_EQ(second.id, "body_2");
    EXPECT_EQ(second.name, "Cover:2");
    EXPECT_NEAR(VolumeOf(second.shape), 11445.59, 0.01);
    EXPECT_NEAR(BoundsOf(second.shape).min.x, 25.769, 1e-3);
    EXPECT_NEAR(BoundsOf(second.shape).min.z, -0.351, 1e-3);
}

TEST(SavedBySpark3d, APartShowsItsActiveVersion) {
    const auto model = ReadSparkModel(kFiles / "Cover.SPARK");
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(model.value.roots.size(), 1U);
    EXPECT_NEAR(VolumeOf(model.value.roots[0].shape), 11162.85, 0.01);
}

TEST(SavedBySpark3d, AnAssemblyShowsBothVersions) {
    const auto model = ReadSparkModel(kFiles / "Two versions.SPARK");
    ASSERT_TRUE(model) << model.error;
    ExpectBothCovers(model.value);
}

TEST(SavedBySpark3d, TheAssemblyIsEnoughWithoutThePart) {
    const TestFolder folder;
    std::filesystem::copy_file(kFiles / "Two versions.SPARK", folder / "Two versions.SPARK");
    const auto model = ReadSparkModel(folder / "Two versions.SPARK");
    ASSERT_TRUE(model) << model.error;
    ASSERT_EQ(model.value.roots.size(), 2U) << "The file has a copy of the part";
    EXPECT_NEAR(VolumeOf(model.value.roots[0].shape), 11162.85, 0.01);
    EXPECT_NEAR(VolumeOf(model.value.roots[1].shape), 11445.59, 0.01);
}

TEST(SavedBySpark3d, APresentationInItsOwnFileOpens) {
    const auto project = instructor::spark::ReadSparkProject(kFiles / "Presentation.SPARK");
    ASSERT_TRUE(project) << project.error;
    ExpectBothCovers(project.value.model);
    EXPECT_TRUE(project.value.steps.empty()) << "Its views have no steps";
}

TEST(SavedBySpark3d, AnAssemblyWithAPresentationInsideOpens) {
    const auto project = instructor::spark::ReadSparkProject(kFiles / "Two versions.SPARK");
    ASSERT_TRUE(project) << project.error;
    ExpectBothCovers(project.value.model); // A presentation that cannot be read would give a warning.
    EXPECT_TRUE(project.value.steps.empty()) << "The views of its presentation have no steps";
}
const std::filesystem::path kExamples = kFiles / "examples";

json Expected(const std::string& name) {
    std::ifstream file(kExamples / (name + ".expected.json"), std::ios::binary);
    return json::parse(file);
}

/// How much of a cylinder along Z the body fills
double FilledIn(const instructor::core::Shape& body, const json& face, double diameter) {
    const double from = face.at("zMin").get<double>();
    const auto cylinder = KernelAdapter::MakeCylinder(diameter / 2.0, face.at("zMax").get<double>() - from, {{face.at("x"), face.at("y"), from}, {0.0, 0.0, 1.0}});
    EXPECT_TRUE(cylinder) << cylinder.error;
    const auto common = KernelAdapter::Boolean(body, cylinder.value, spark3d::kernel::BooleanOp::Common);
    return common ? VolumeOf(common.value) : 0.0; // Nothing in common gives no shape.
}

/// A hole is empty inside and has material around it. A screw is the other way round. Volume and box alone would not
/// show a hole in the wrong place.
void ExpectRoundFace(const instructor::core::Shape& body, const json& face) {
    SCOPED_TRACE(face.dump());
    const double diameter = face.at("diameter").get<double>();
    const double wider = 1.1 * diameter;
    const double height = face.at("zMax").get<double>() - face.at("zMin").get<double>();
    const auto volume = [height](double across) { return std::numbers::pi / 4.0 * across * across * height; };
    const double inside = FilledIn(body, face, diameter);
    const double around = FilledIn(body, face, wider) - inside;
    EXPECT_NEAR(std::abs(inside / volume(diameter) - around / (volume(wider) - volume(diameter))), 1.0, 0.02);
}

/// Compares every body with what Spark3D says about it. The order in the tree may be another one.
void ExpectBodies(const instructor::core::Model& model, const json& bodies) {
    EXPECT_TRUE(model.warnings.empty()) << model.warnings.front();
    EXPECT_TRUE(model.notShown.empty()) << model.notShown.front();
    EXPECT_EQ(PartsOf(model).size(), bodies.size());
    for (const auto& body : bodies) {
        const auto id = body.at("id").get<std::string>();
        SCOPED_TRACE(id);
        const auto* node = FindNode(model, id);
        ASSERT_NE(node, nullptr);
        ASSERT_FALSE(node->shape.IsNull());
        if (id.find("_copy") == std::string::npos) { // Copies are called as their part. See CopiesAreCalledAsTheirPart.
            EXPECT_EQ(node->name, body.at("name").get<std::string>());
        }
        EXPECT_NEAR(VolumeOf(node->shape), body.at("volume").get<double>(), 0.01);
        const auto box = BoundsOf(node->shape);
        const auto min = body.at("min").get<std::array<double, 3>>();
        const auto max = body.at("max").get<std::array<double, 3>>();
        EXPECT_NEAR(box.min.x, min[0], 2e-3);
        EXPECT_NEAR(box.min.y, min[1], 2e-3);
        EXPECT_NEAR(box.min.z, min[2], 2e-3);
        EXPECT_NEAR(box.max.x, max[0], 2e-3);
        EXPECT_NEAR(box.max.y, max[1], 2e-3);
        EXPECT_NEAR(box.max.z, max[2], 2e-3);
        for (const auto& face : body.value("roundFaces", json::array())) {
            ExpectRoundFace(node->shape, face);
        }
    }
}

TEST(SavedBySpark3d, ShapesThatAnAssemblyMakesAreRight) {
    const auto expected = Expected("assembly_features");
    ASSERT_EQ(expected.size(), 2U) << "The unfolded part and the assembly";
    for (const auto& file : expected) {
        const auto name = file.at("file").get<std::string>();
        SCOPED_TRACE(name);
        const auto model = ReadSparkModel(kExamples / name);
        ASSERT_TRUE(model) << model.error;
        ExpectBodies(model.value, file.at("bodies"));
        EXPECT_EQ(FindNode(model.value, "body_6"), nullptr) << "It was joined with another part";
    }
}

TEST(SavedBySpark3d, ShapesOfAnAssemblyNeedNoFilesOfTheParts) {
    const TestFolder folder;
    std::filesystem::copy_file(kExamples / "assembly_features.SPARK", folder / "assembly_features.SPARK");
    const auto model = ReadSparkModel(folder / "assembly_features.SPARK");
    ASSERT_TRUE(model) << model.error;
    ExpectBodies(model.value, Expected("assembly_features").at(1).at("bodies"));
}

TEST(SavedBySpark3d, CopiesAreCalledAsTheirPart) {
    const auto model = ReadSparkModel(kFiles / "review14" / "assembly_features.SPARK");
    ASSERT_TRUE(model) << model.error;
    for (int i = 1; i <= 7; ++i) {
        const auto* screw = FindNode(model.value, "feat_15_copy" + std::to_string(i));
        ASSERT_NE(screw, nullptr);
        EXPECT_TRUE(instructor::core::IsFastenerName(screw->name)) << screw->name;
    }
}

/// The finished program changed and saved them. The parts of the assembly are the changed ones.
TEST(SavedBySpark3d, FilesOfReview14AreRight) {
    const auto folder = kFiles / "review14";
    std::ifstream file(folder / "expected.json", std::ios::binary);
    const auto expected = json::parse(file);
    EXPECT_EQ(expected.size(), 6U);
    for (const auto& each : expected) {
        const auto name = each.at("file").get<std::string>();
        SCOPED_TRACE(name);
        const auto model = ReadSparkModel(folder / name);
        ASSERT_TRUE(model) << model.error;
        ExpectBodies(model.value, each.at("bodies"));
    }
}

/// The text in the file for each kind of note or media
std::string NameOf(instructor::core::NoteKind kind) {
    using instructor::core::NoteKind;
    return kind == NoteKind::Caution ? "caution" : kind == NoteKind::Warning ? "warning" : kind == NoteKind::Check ? "check" : "info";
}

std::string NameOf(instructor::core::MediaKind kind) {
    using instructor::core::MediaKind;
    return kind == MediaKind::Video ? "video" : kind == MediaKind::Audio ? "audio" : kind == MediaKind::Drawing ? "drawing" : "picture";
}

/// Writes a step as Spark3D does, without empty lists.
json AsJson(const instructor::core::Step& step) {
    json out{{"id", step.id}, {"title", step.title}, {"text", step.text}, {"bodies", step.parts}};
    for (const auto& each : step.fasteners) {
        out["fasteners"].push_back({{"name", each.name}, {"size", each.size}, {"torque", each.torque}, {"count", each.count}});
    }
    for (const auto& each : step.tools) {
        json tool{{"name", each.name}, {"setting", each.setting}, {"count", each.count}};
        if (!each.picture.empty()) {
            tool["picture"] = each.picture;
        }
        out["tools"].push_back(tool);
    }
    for (const auto& each : step.notes) {
        out["notes"].push_back({{"kind", NameOf(each.kind)}, {"text", each.text}});
    }
    for (const auto& each : step.attachments) {
        out["attachments"].push_back({{"kind", NameOf(each.kind)}, {"media", each.media}, {"caption", each.caption}, {"page", each.page}});
    }
    return out;
}

TEST(SavedBySpark3d, InstructionsComeWithTheirMedia) {
    const auto expected = Expected("cover_instructions");
    const auto project = instructor::spark::ReadSparkProject(kExamples / "cover_instructions.SPARK");
    ASSERT_TRUE(project) << project.error;
    ExpectBodies(project.value.model, expected.at("bodies"));

    auto steps = expected.at("presentation").at("steps");
    ASSERT_EQ(project.value.steps.size(), steps.size());
    for (std::size_t i = 0; i < steps.size(); ++i) {
        steps[i].erase("exampleOfAnUnknownValue"); // Spark Assembler has no place for it, and does not write presentations.
        for (auto& attachment : steps[i].at("attachments")) {
            attachment.emplace("page", 1); // Spark3D leaves it out.
        }
        EXPECT_EQ(AsJson(project.value.steps[i]).dump(1), steps[i].dump(1));
    }

    std::map<std::string, std::size_t> sizes;
    for (const auto& [name, bytes] : project.value.media) {
        sizes["media/" + name] = bytes.size();
    }
    EXPECT_EQ(sizes, (expected.at("presentation").at("mediaBytes").get<std::map<std::string, std::size_t>>()));
}

} // namespace
