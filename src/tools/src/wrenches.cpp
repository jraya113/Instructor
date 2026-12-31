#include "building.hpp"
#include "designs.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace instructor::tools {

namespace {

constexpr double kInch = 25.4;

/// What the sizes of a drive have in common
struct DriveSize {
    double square;
    double wall;        // The outer diameter of a socket is this and 1.2 times the opening.
    double body;        // Smallest outer diameter at the drive
    double shortest;    // Length of a small socket
    double longest;     // Length of the largest one, for an opening of `largest`
    double largest;
    double deep;        // Length of a small deep socket. Large ones are longer in the same way.
    double impactWall;  // The same as `wall` and `body` for impact sockets
    double impactBody;
    double ratchet;     // From the middle of the square to the end of the grip
    double grip;        // Its length
    double gripDiameter;
};

DriveSize SizeOf(Drive drive) {
    switch (drive) {
    case Drive::Quarter: return {0.25 * kInch, 2.1, 12.0, 25.0, 25.0, 14.3, 50.0, 3.2, 13.0, 140.0, 75.0, 21.0};
    case Drive::ThreeEighths: return {0.375 * kInch, 2.4, 17.5, 28.0, 34.0, 25.4, 63.0, 4.5, 19.0, 200.0, 95.0, 26.0};
    case Drive::Half: return {0.5 * kInch, 3.5, 22.0, 38.0, 48.0, 38.1, 78.0, 6.5, 28.0, 255.0, 115.0, 30.0};
    case Drive::ThreeQuarters: return {0.75 * kInch, 4.0, 36.0, 50.0, 72.0, 50.8, 85.0, 9.6, 41.0, 500.0, 150.0, 34.0};
    }
    throw std::logic_error("Unknown drive");
}

std::vector<Vec2> Square(double side) {
    const double r = side / 2.0;
    return {{-r, -r}, {r, -r}, {r, r}, {-r, r}};
}

/// The head of a ratchet with its square, which points down and ends at the origin.
Parts RatchetHead(double square) {
    const double drive = 0.85 * square;
    const double r = 1.35 * square;
    const double thick = 1.75 * square;
    return {Part("Drive", Prism(Square(square), {0, 0, 0}, kZ, kX, drive + 1.0), kSteel),
            Part("Head",
                 Turned({{0.0, 0.0}, {0.0, 0.85 * r}, {0.15 * thick, r}, {0.85 * thick, r}, {thick, 0.85 * r}, {thick, 0.0}}, {0, 0, drive}, kZ, kX), kSteel),
            Part("Selector", Join({Cylinder(0.9 * r, {0, 0, drive + thick}, kZ, 2.0), Box({-0.2 * r, -0.2 * r, drive + thick}, {1.1 * r, 0.4 * r, 5.0})}),
                 kAccent)};
}

double MiddleOfHead(double square) {
    return 0.85 * square + 0.875 * square;
}

} // namespace

Parts Socket(Drive drive, const SocketStyle& style, double flats) {
    const auto size = SizeOf(drive);
    const double outer = (style.isImpact ? size.impactWall : size.wall) + 1.2 * flats; // Follows the sockets that are sold: thin enough to fit beside other parts
    const double share = std::clamp((flats - 0.5 * size.largest) / (0.5 * size.largest), 0.0, 1.0);
    const double length = (style.isDeep ? size.deep : size.shortest) + share * (size.longest - size.shortest);
    const double top = std::max(style.isImpact ? size.impactBody : size.body, outer - 2.0);
    const double low = style.isDeep ? length - 1.6 * size.square : 0.45 * length;
    auto body = Turned({{0.0, 0.0}, {0.0, outer / 2.0 - 0.6}, {0.6, outer / 2.0}, {low, outer / 2.0}, {low + 3.0, top / 2.0}, {length - 0.6, top / 2.0},
                        {length, top / 2.0 - 0.6}, {length, 0.0}},
                       {0, 0, 0}, kZ, kX);
    const double driveDepth = 1.2 * size.square;
    const double deepest = length - driveDepth - 0.15 * size.square;
    const double depth = style.isDeep ? deepest : std::min(2.0 + 0.7 * flats, deepest);
    if (style.isImpact) {
        body = Cut(std::move(body), {Cylinder(0.25 * size.square, {-top, 0, length - 0.6 * driveDepth}, kX, 2.0 * top)});
    }
    return {Part("Socket", Cut(std::move(body), {Prism(Hexagon(flats), {0, 0, -1}, kZ, kX, depth + 1.0),
                                                 Prism(Square(size.square + 0.2), {0, 0, length - driveDepth}, kZ, kX, driveDepth + 1.0)}),
                 style.isImpact ? kDarkSteel : kSteel)};
}

Parts Ratchet(Drive drive) {
    const auto size = SizeOf(drive);
    const double q = size.square;
    auto parts = RatchetHead(q);
    const double z = MiddleOfHead(q);
    const double end = size.ratchet - size.grip + 4.0; // A little inside of the grip
    parts.push_back(Part("Shaft", Turned({{0.95 * q, 0.0}, {0.95 * q, 0.71 * q}, {3.15 * q, 0.51 * q}, {end, 0.51 * q}, {end, 0.0}}, {0, 0, z}, kX, kZ), kSteel));
    parts.push_back(Part("Grip", Grip({size.ratchet - size.grip, 0, z}, kX, kZ, size.gripDiameter, size.grip), kGrip));
    return parts;
}

Parts TorqueWrench(const TorqueWrenchSize& size) {
    const double tube = 0.75 * size.square + 11.0;
    const double grip = 120.0;
    const double scale = 28.0; // The sleeve where the torque is set
    const double begin = size.length - grip;
    const double z = MiddleOfHead(size.square);
    auto parts = RatchetHead(size.square);
    parts.push_back(Part("Tube", Turned({{size.square, 0.0},
                                         {size.square, 0.36 * tube},
                                         {0.16 * size.length, 0.36 * tube},
                                         {0.20 * size.length, 0.5 * tube},
                                         {begin, 0.5 * tube},
                                         {begin, 0.0}},
                                        {0, 0, z}, kX, kZ), kSteel));
    parts.push_back(Part("Scale", Cylinder(1.12 * tube, {begin - scale, 0, z}, kX, scale), kAccent));
    parts.push_back(Part("Grip", Grip({begin, 0, z}, kX, kZ, 1.55 * tube, grip), kGrip));
    return parts;
}

Parts CombinationWrench(double flats, double length) {
    constexpr double kTilt = std::numbers::pi / 12.0; // The jaw stands at 15 degrees to the shaft.
    const double jawThickness = 2.0 + 0.25 * flats;
    const double ringThickness = 2.0 + 0.5 * flats;
    const double jaw = 1.07 * flats + 1.0; // Radius of the head
    const double jawMiddle = 0.2 * flats;  // The head is stronger behind the nut.
    const double ring = 0.74 * flats + 1.2;
    const double ringMiddle = length - ring - (jaw - jawMiddle);
    const double shaftWidth = 0.75 * flats + 2.0;
    const double shaftThickness = 0.75 * jawThickness;
    const auto disc = [](double x, double radius, double thickness) { return Cylinder(2.0 * radius, {x, 0, -thickness / 2.0}, kZ, thickness); };

    const Vec3 across{-std::sin(kTilt), std::cos(kTilt), 0.0};
    const Vec3 outward{-std::cos(kTilt), -std::sin(kTilt), 0.0}; // Where the jaw opens
    const Vec3 below{0, 0, -ringThickness};
    const double opening = flats / 2.0;
    const auto jawSpace = Prism({{0.0, -opening}, {3.0 * jaw, -opening}, {3.0 * jaw, opening}, {0.0, opening}}, below, kZ, outward, 2.0 * ringThickness);
    // A corner of the nut points into the jaw, so its flats touch the two sides.
    const auto nut = Prism(Hexagon(flats), below, kZ, outward, 2.0 * ringThickness);
    const auto ringSpace = Prism(Hexagon(flats), {ringMiddle, 0, -ringThickness}, kZ, across, 2.0 * ringThickness);

    const auto body = Join({disc(jawMiddle, jaw, jawThickness), Box({jawMiddle, -shaftWidth / 2.0, -shaftThickness / 2.0}, {ringMiddle - jawMiddle, shaftWidth, shaftThickness}),
                            disc(ringMiddle, ring, ringThickness)});
    return {Part("Combination wrench", Cut(body, {jawSpace, nut, ringSpace}), kSteel)};
}

Parts Hammer(const HammerSize& size) {
    const double r = size.side / 2.0;
    const double eye = 0.45 * size.head; // Where the handle goes through, seen from the face
    // Seen from the side: a square face, and a wedge at the other end. The face looks down to the work.
    const std::vector<Vec2> side{{-r, 0.0}, {r, 0.0}, {r, 0.60 * size.head}, {0.15 * r, size.head}, {-0.15 * r, size.head}, {-r, 0.60 * size.head}};
    const auto head = Prism(side, {0, r, 0}, {0, -1, 0}, kX, size.side);
    const double thick = 0.75 * size.side;
    const auto handle = Turned({{-r - 2.0, 0.0},
                                {-r - 2.0, 0.40 * thick},
                                {r + 30.0, 0.40 * thick},
                                {0.55 * size.handle, 0.50 * thick},
                                {0.85 * size.handle, 0.62 * thick},
                                {size.handle, 0.55 * thick},
                                {size.handle, 0.0}},
                               {0, 0, eye}, kX, kZ);
    return {Part("Head", Cut(head, {handle}), kDarkSteel), Part("Handle", handle, kWood)};
}

} // namespace instructor::tools
