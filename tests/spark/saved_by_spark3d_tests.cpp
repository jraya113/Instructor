// Files that Spark3D saved itself. The other tests make their files from its description of the format.
#include "instructor/spark/spark_model.hpp"

#include "spark_files.hpp"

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
} // namespace
