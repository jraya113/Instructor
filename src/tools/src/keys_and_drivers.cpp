#include "building.hpp"
#include "designs.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace instructor::tools {

namespace {

using spark3d::kernel::KernelAdapter;

constexpr double kBitShank = 6.35;
constexpr double kBitLength = 25.0;
constexpr double kBitTip = 9.0;

/// The part of a bit that sits in the holder. Its corners are rounded off at both ends, and it has a neck.
Shape Shank() {
    constexpr double kCorner = 0.58 * kBitShank; // Radius over the corners
    constexpr double kNeck = 0.40 * kBitShank;
    const double length = kBitLength - kBitTip;
    const auto round = Turned({{0.0, 0.0}, {0.0, kNeck}, {1.2, kCorner}, {4.0, kCorner}, {4.8, kNeck}, {6.6, kNeck}, {7.4, kCorner}, {length - 0.7, kCorner},
                               {length, 0.49 * kBitShank}, {length, 0.0}},
                              {0, 0, kBitTip}, kZ, kX);
    return Common(Prism(Hexagon(kBitShank), {0, 0, kBitTip}, kZ, kX, length), round);
}

/// A handle on the blade of a screwdriver
Parts WithHandle(Shape blade, double shaft, double length) {
    const double diameter = 18.0 + 2.0 * shaft;
    const double handle = 75.0 + 5.0 * shaft;
    constexpr double kCollar = 4.0;
    return {Part("Blade", std::move(blade), kSteel), Part("Collar", Cylinder(diameter * 0.62, {0, 0, length}, kZ, kCollar), kAccent),
            Part("Handle", Grip({0, 0, length + kCollar}, kZ, kX, diameter, handle), kGrip)};
}

} // namespace

Parts HexKey(const HexKeySize& size) {
    const double bend = 1.5 * size.flats;                    // Radius in the middle of the rod
    const double height = size.shortArm - size.flats / 2.0;  // Of the middle of the long arm. The arm is measured outside.
    const double straight = height - bend;
    const auto section = Hexagon(size.flats);
    auto face = KernelAdapter::MakePolygonFace(section, {{0, 0, straight}, kZ, kX});
    if (!face) {
        throw std::runtime_error(face.error);
    }
    auto corner = KernelAdapter::Revolve(face.value, {{bend, 0, straight}, kY}, std::numbers::pi / 2.0);
    if (!corner) {
        throw std::runtime_error(corner.error);
    }
    const double arm = size.longArm - size.flats / 2.0 - bend;
    return {Part("Hex key", Join({Prism(section, {0, 0, 0}, kZ, kX, straight), corner.value, Prism(section, {bend, 0, height}, kX, {0, 0, -1}, arm)}),
                 kDarkSteel)};
}

Parts HexBit(double flats) {
    return {Part("Hex bit", Join({Prism(Hexagon(flats), {0, 0, 0}, kZ, kX, kBitTip), Shank()}), kSteel)};
}

Parts LobeBit(double outer, double inner) {
    constexpr int kPoints = 72;
    std::vector<Vec2> section;
    for (int i = 0; i < kPoints; ++i) {
        const double angle = i * 2.0 * std::numbers::pi / kPoints;
        const double radius = (outer + inner) / 4.0 + (outer - inner) / 4.0 * std::cos(6.0 * angle);
        section.push_back({radius * std::cos(angle), radius * std::sin(angle)});
    }
    return {Part("TX bit", Join({Prism(section, {0, 0, 0}, kZ, kX, kBitTip), Shank()}), kSteel)};
}

Parts SlottedScrewdriver(double thickness, double width, double blade) {
    const double taper = 2.0 * width;
    const double r = width / 2.0;
    // Seen from the side: thin at the tip, and as thick as the shaft further up
    const std::vector<Vec2> side{{-thickness / 2.0, 0.0}, {thickness / 2.0, 0.0}, {r, taper}, {r, blade}, {-r, blade}, {-r, taper}};
    const auto wedge = Prism(side, {0, width, 0}, {0, -1, 0}, kX, 2.0 * width);
    return WithHandle(Common(Cylinder(width, {0, 0, 0}, kZ, blade), wedge), width, blade);
}

Parts CrossScrewdriver(double point, double shaft, double blade) {
    constexpr double kSlope = 2.006; // Height for each millimeter of radius: 26.5 degrees to the axis
    const double cone = (shaft - point) / 2.0 * kSlope;
    auto rod = Turned({{0.0, 0.0}, {0.0, point / 2.0}, {cone, shaft / 2.0}, {blade, shaft / 2.0}, {blade, 0.0}}, {0, 0, 0}, kZ, kX);
    // Four grooves between the wings
    const double web = 0.22 * shaft;
    std::vector<Shape> grooves;
    for (const double x : {-1.0, 1.0}) {
        for (const double y : {-1.0, 1.0}) {
            grooves.push_back(Box({x > 0 ? web / 2.0 : -web / 2.0 - shaft, y > 0 ? web / 2.0 : -web / 2.0 - shaft, -1.0}, {shaft, shaft, cone + 2.0}));
        }
    }
    return WithHandle(Cut(std::move(rod), grooves), shaft, blade);
}

} // namespace instructor::tools
