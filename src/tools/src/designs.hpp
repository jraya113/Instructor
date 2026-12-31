#pragma once

#include "instructor/core/model.hpp"

#include <vector>

// The designs of the tools. All lengths are in millimeters.
namespace instructor::tools {

using Parts = std::vector<core::Node>;

struct HexKeySize {
    double flats;
    double shortArm;
    double longArm;
};
[[nodiscard]] Parts HexKey(const HexKeySize& size);

/// The tips fit a holder for 6.3 mm (1/4 inch) bits.
[[nodiscard]] Parts HexBit(double flats);
/// Six rounded lobes. `outer` and `inner` are the diameters over and between them.
[[nodiscard]] Parts LobeBit(double outer, double inner);
[[nodiscard]] Parts SlottedScrewdriver(double thickness, double width, double blade);
/// `point` is the diameter of the flat end of the tip.
[[nodiscard]] Parts CrossScrewdriver(double point, double shaft, double blade);

/// The square drives of sockets and ratchets
enum class Drive { Quarter, ThreeEighths, Half, ThreeQuarters };
struct SocketStyle {
    bool isDeep = false;   // Long enough for a nut on a long bolt
    bool isImpact = false; // For impact wrenches: thicker and black, with a hole for the pin that holds it
};
[[nodiscard]] Parts Socket(Drive drive, const SocketStyle& style, double flats);
[[nodiscard]] Parts Ratchet(Drive drive);
struct TorqueWrenchSize {
    double square; // Of the drive
    double length;
};
[[nodiscard]] Parts TorqueWrench(const TorqueWrenchSize& size);
[[nodiscard]] Parts CombinationWrench(double flats, double length);

struct HammerSize {
    double side; // Of the square face
    double head;
    double handle;
};
[[nodiscard]] Parts Hammer(const HammerSize& size);

} // namespace instructor::tools
