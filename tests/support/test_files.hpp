#pragma once

#include "instructor/core/model.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/mesh_shape.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace instructor::test {

/// A folder of its own for each test, which is gone afterwards.
class TestFolder {
public:
    TestFolder() {
        const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
        path_ = std::filesystem::temp_directory_path() / (std::string("instructor_") + test->test_suite_name() + "_" + test->name());
        std::filesystem::remove_all(path_);
        std::filesystem::create_directories(path_);
    }
    ~TestFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    TestFolder(const TestFolder&) = delete;
    TestFolder& operator=(const TestFolder&) = delete;

    [[nodiscard]] std::filesystem::path operator/(const std::string& name) const { return path_ / name; }

private:
    std::filesystem::path path_;
};

/// A box with one corner at `corner`.
inline core::Shape Box(double x, double y, double z, const core::Vec3& corner = {}) {
    const auto box = spark3d::kernel::KernelAdapter::MakeBox(x, y, z, corner);
    EXPECT_TRUE(box) << box.error;
    return box.value;
}

/// The same shape as a mesh file has it: triangles that share their points
inline core::Shape AsMesh(const core::Shape& shape) {
    const auto triangles = spark3d::kernel::MeshFromShape(shape);
    EXPECT_TRUE(triangles) << triangles.error;
    const auto mesh = spark3d::kernel::MakeMeshShape(spark3d::kernel::JoinCorners(triangles.value));
    EXPECT_TRUE(mesh) << mesh.error;
    return mesh.value;
}

inline spark3d::kernel::BoundingBox BoundsOf(const core::Shape& shape) {
    const auto bounds = spark3d::kernel::KernelAdapter::ComputeBoundingBox(shape);
    EXPECT_TRUE(bounds) << bounds.error;
    return bounds.value;
}

} // namespace instructor::test
