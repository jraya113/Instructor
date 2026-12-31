#include "instructor/tools/tool_library.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/shape_placement.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using instructor::core::Model;
using instructor::core::PartsOf;
using instructor::tools::MakeTool;
using instructor::tools::ToolKinds;
using spark3d::kernel::BooleanOp;
using spark3d::kernel::KernelAdapter;

constexpr double kGramsPerCubicMillimeter = 7.85e-3;

double VolumeOf(const instructor::core::Shape& shape) {
    return KernelAdapter::ComputeVolume(shape).value;
}

spark3d::kernel::BoundingBox BoxOf(const Model& model) {
    return KernelAdapter::ComputeBoundingBox(PartsOf(model).at(0)->shape).value;
}

/// The volume that a tool shares with a screw head or nut of this size, which stands on the origin
double SharedWithNut(const Model& tool, double flats) {
    std::vector<spark3d::kernel::Vec2> corners;
    for (int i = 0; i < 6; ++i) {
        const double angle = i * std::numbers::pi / 3.0;
        corners.push_back({flats / std::numbers::sqrt3 * std::cos(angle), flats / std::numbers::sqrt3 * std::sin(angle)});
    }
    const auto face = KernelAdapter::MakePolygonFace(corners, {{0, 0, 0}, {0, 0, 1}, {1, 0, 0}});
    const auto nut = KernelAdapter::Extrude(face.value, {0, 0, 1}, 3.0);
    const auto shared = KernelAdapter::Boolean(PartsOf(tool).at(0)->shape, nut.value, BooleanOp::Common);
    return shared ? VolumeOf(shared.value) : 0.0;
}

TEST(ToolLibrary, MakesEveryToolInEverySize) {
    std::set<std::string> ids;
    for (const auto& kind : ToolKinds()) {
        EXPECT_TRUE(ids.insert(kind.id).second) << kind.id;
        ASSERT_FALSE(kind.sizes.empty());
        for (const auto& size : kind.sizes) {
            const auto tool = MakeTool(kind.id, size);
            ASSERT_TRUE(tool) << kind.id << ' ' << size << ": " << tool.error;
            for (const auto* part : PartsOf(tool.value)) {
                EXPECT_TRUE(KernelAdapter::Validate(part->shape).isValid) << kind.id << ' ' << size << ' ' << part->name;
                EXPECT_GT(VolumeOf(part->shape), 1.0) << kind.id << ' ' << size << ' ' << part->name;
                EXPECT_TRUE(part->color.has_value());
            }
        }
    }
    EXPECT_GE(ids.size(), 10U);
}

TEST(ToolLibrary, HasStandardSizesWhereToolsTouchScrews) {
    const auto key = MakeTool("hex_key", "5 mm").value;
    EXPECT_NEAR(BoxOf(key).SizeY(), 5.0, 0.01) << "Across the flats";
    EXPECT_NEAR(BoxOf(key).SizeZ(), 33.0, 0.5) << "The short arm of ISO 2936";
    EXPECT_NEAR(BoxOf(key).SizeX(), 85.0, 0.5) << "The long arm";
    EXPECT_NEAR(BoxOf(MakeTool("hex_bit", "5 mm").value).SizeZ(), 25.0, 0.01);

    const auto socket = MakeTool("socket_1_2", "17 mm").value;
    EXPECT_NEAR(SharedWithNut(socket, 17.0), 0.0, 0.01) << "The nut fits";
    EXPECT_GT(SharedWithNut(socket, 17.2), 1.0) << "But not a larger one";
    EXPECT_NEAR(BoxOf(MakeTool("combination_wrench", "13 mm").value).SizeX(), 170.0, 1.0);

    const auto inchKey = MakeTool("hex_key", "1/4 inch").value;
    EXPECT_NEAR(BoxOf(inchKey).SizeY(), 6.35, 0.01);
    EXPECT_NEAR(BoxOf(inchKey).SizeX(), 3.344 * 25.4, 0.5) << "The long arm of ASME B18.3";
    const auto deep = MakeTool("deep_socket_1_2", "17 mm").value;
    EXPECT_NEAR(SharedWithNut(deep, 17.0), 0.0, 0.01);
    EXPECT_GT(BoxOf(deep).SizeZ(), 1.5 * BoxOf(socket).SizeZ());
    const auto impact = MakeTool("impact_socket_1_2", "17 mm").value;
    EXPECT_NEAR(SharedWithNut(impact, 17.0), 0.0, 0.01);
    EXPECT_GT(BoxOf(impact).SizeX(), BoxOf(socket).SizeX() + 1.0) << "Its wall is thicker";

    const auto inchSocket = MakeTool("socket_1_4", "1/2 inch").value;
    EXPECT_NEAR(SharedWithNut(inchSocket, 12.7), 0.0, 0.01);
    EXPECT_GT(SharedWithNut(inchSocket, 13.0), 1.0) << "A nut of 13 mm does not fit";
}

TEST(ToolLibrary, TheSquareOfARatchetFitsItsSockets) {
    for (const auto& [drive, socket] : {std::pair{"1/4 inch", "socket_1_4"}, {"3/8 inch", "socket_3_8"}, {"1/2 inch", "socket_1_2"}, {"3/4 inch", "socket_3_4"}}) {
        const auto ratchet = MakeTool("ratchet", drive).value;
        for (const auto& kind : ToolKinds()) {
            if (!kind.id.ends_with(socket)) { // Also the deep ones and those for impact wrenches
                continue;
            }
            for (const auto& size : {kind.sizes.front(), kind.sizes.back()}) {
                // The end of the square is at the origin, so the socket goes up to 0.8 of the square on it.
                const auto tool = MakeTool(kind.id, size).value;
                const auto part = PartsOf(tool).at(0)->shape;
                const double square = BoxOf(ratchet).SizeX();
                const double top = KernelAdapter::ComputeBoundingBox(part).value.max.z;
                const auto moved = spark3d::kernel::TranslateShape(part, {0, 0, 0.8 * square - top});
                const auto shared = KernelAdapter::Boolean(PartsOf(ratchet).at(0)->shape, moved.value, BooleanOp::Common);
                EXPECT_LT(shared ? VolumeOf(shared.value) : 0.0, 0.01) << kind.id << ' ' << size;
            }
        }
    }
}

TEST(ToolLibrary, HammersHaveTheirWeight) {
    for (const auto& [size, grams] : {std::pair{"300 g", 300.0}, std::pair{"500 g", 500.0}}) {
        const auto hammer = MakeTool("hammer", size).value;
        EXPECT_NEAR(VolumeOf(PartsOf(hammer).at(0)->shape) * kGramsPerCubicMillimeter, grams, 0.15 * grams) << size;
    }
}

TEST(ToolLibrary, FindsWhatTheAuthorWrote) {
    using instructor::tools::FindTool;
    using instructor::tools::ToolChoice;
    EXPECT_EQ(FindTool("hex key", "5mm"), (ToolChoice{"hex_key", "5 mm"}));
    EXPECT_EQ(FindTool("Ratchet", "3/8\""), (ToolChoice{"ratchet", "3/8 inch"}));
    EXPECT_EQ(FindTool("Socket, 1/2 inch drive", "13 mm"), (ToolChoice{"socket_1_2", "13 mm"}));
    EXPECT_EQ(FindTool("Socket", "13 mm"), (ToolChoice{"socket_1_4", "13 mm"}));
    EXPECT_EQ(FindTool("Deep impact socket, 3/4 inch drive", "2 inch"), (ToolChoice{"deep_impact_socket_3_4", "2 inch"}));
    EXPECT_EQ(FindTool("Socket", "2 inch"), (ToolChoice{"socket_3_4", "2 inch"}));
    EXPECT_EQ(FindTool("Torque wrench", "25 Nm"), (ToolChoice{"torque_wrench", "5 to 25 Nm"}));
    EXPECT_EQ(FindTool("Torque wrench", "26 Nm"), (ToolChoice{"torque_wrench", "20 to 100 Nm"}));
    EXPECT_FALSE(FindTool("Torque wrench", "900 Nm"));
    EXPECT_EQ(FindTool("Torque wrench", "18 ft-lb"), (ToolChoice{"torque_wrench", "5 to 25 Nm"})) << "24.4 Nm";
    EXPECT_EQ(FindTool("Torque wrench", "19 ft-lb"), (ToolChoice{"torque_wrench", "20 to 100 Nm"})) << "25.8 Nm";
    EXPECT_EQ(FindTool("Torque wrench", "200 in-lb"), (ToolChoice{"torque_wrench", "5 to 25 Nm"}));
    for (const char* size : {"1/4 inch", "1/4\"", "1/4 in", "1/4 in.", "1/4 inches"}) {
        EXPECT_EQ(FindTool("Hex key", size), (ToolChoice{"hex_key", "1/4 inch"})) << size;
    }
    EXPECT_FALSE(FindTool("Hex key", "")) << "The size is not known";
    EXPECT_FALSE(FindTool("Glue gun", ""));
}

TEST(ToolLibrary, SaysWhatItDoesNotHave) {
    EXPECT_FALSE(MakeTool("chainsaw", "1 mm"));
    EXPECT_FALSE(MakeTool("hex_key", "5.1 mm"));
}

} // namespace
