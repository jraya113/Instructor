#include "instructor/core/sharp_edges.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace {

using instructor::core::SharpEdgesOf;
using instructor::core::SplitAtSharpEdges;
using Point = std::array<float, 3>;
using Triangle = std::array<std::uint32_t, 3>;

struct Mesh {
    std::vector<Point> points;
    std::vector<Point> normals;
    std::vector<Triangle> triangles;

    void Split() { SplitAtSharpEdges(points, normals, triangles); }
};

/// A pipe without ends along Z, with this many flat sides, in which each point has one normal
Mesh Pipe(std::uint32_t sides) {
    Mesh mesh;
    for (std::uint32_t i = 0; i < sides; ++i) {
        const auto angle = 2.0F * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(sides);
        const Point outward{std::cos(angle), std::sin(angle), 0.0F};
        for (const float z : {0.0F, 1.0F}) {
            mesh.points.push_back({outward[0], outward[1], z});
            mesh.normals.push_back(outward);
        }
        const std::uint32_t a = 2 * i;
        const std::uint32_t b = 2 * ((i + 1) % sides);
        mesh.triangles.push_back({a, b, b + 1});
        mesh.triangles.push_back({a, b + 1, a + 1});
    }
    return mesh;
}

TEST(SharpEdges, GiveEachSideOfASquarePipeItsOwnNormals) {
    auto pipe = Pipe(4);
    const auto before = pipe;
    pipe.Split();
    EXPECT_EQ(pipe.points.size(), 16U) << "Four sides with four corners each";
    ASSERT_EQ(pipe.normals.size(), pipe.points.size());
    for (std::size_t t = 0; t < pipe.triangles.size(); ++t) {
        const auto& normal = pipe.normals[pipe.triangles[t][0]];
        EXPECT_NEAR(std::abs(normal[0]), std::sqrt(0.5F), 1e-5F) << "Straight away from the side";
        for (std::size_t k = 0; k < 3; ++k) {
            EXPECT_EQ(pipe.normals[pipe.triangles[t][k]], normal) << "The side is flat";
            EXPECT_EQ(pipe.points[pipe.triangles[t][k]], before.points[before.triangles[t][k]]) << "Nothing has moved";
        }
    }
}

TEST(SharpEdges, LeaveARoundPipeSmooth) {
    for (const std::uint32_t sides : {12U, 48U}) {
        auto pipe = Pipe(sides);
        const auto before = pipe;
        pipe.Split();
        EXPECT_EQ(pipe.points.size(), before.points.size()) << sides << " sides";
    }
}

TEST(SharpEdges, SurviveATriangleWithoutAnArea) {
    auto pipe = Pipe(4);
    pipe.triangles.push_back({0, 0, 1});
    pipe.Split();
    for (const auto& normal : pipe.normals) {
        EXPECT_NEAR(std::hypot(normal[0], normal[1], normal[2]), 1.0F, 1e-5F);
    }
    EXPECT_EQ(pipe.triangles.size(), 9U);
}

TEST(SharpEdges, AreFoundOnceEach) {
    auto square = Pipe(4);
    square.Split();
    EXPECT_EQ(SharpEdgesOf(square.points, square.normals, square.triangles).lines.size(), 12U) << "Four along the pipe, and four at each end";
    const auto round = Pipe(48);
    EXPECT_EQ(SharpEdgesOf(round.points, round.normals, round.triangles).lines.size(), 96U) << "Only its ends";
    EXPECT_FALSE(SharpEdgesOf(round.points, round.normals, round.triangles).isClosed) << "The pipe has no wall";
}

TEST(SharpEdges, FacesWithPointsOfTheirOwnMeet) {
    auto square = Pipe(4);
    square.Split();
    ASSERT_EQ(square.points.size(), 16U);
    EXPECT_EQ(SharpEdgesOf(square.points, square.normals, square.triangles).lines.size(), 12U);
}

/// As the triangles on the narrow fillet of a flange, which are too coarse for it
TEST(SharpEdges, AreNotInsideASmoothFace) {
    const auto smooth = Pipe(4); // Its triangles turn by 90 degrees, but both sides have the same normal.
    EXPECT_EQ(SharpEdgesOf(smooth.points, smooth.normals, smooth.triangles).lines.size(), 8U) << "Only its ends";
    EXPECT_EQ(SharpEdgesOf(smooth.points, {}, smooth.triangles).lines.size(), 12U) << "Nothing says that it is smooth";
}

} // namespace
