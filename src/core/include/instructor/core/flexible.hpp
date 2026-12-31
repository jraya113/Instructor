#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

// Parts that change their shape while they are installed. docs/flexible_parts.md has the design. src/flexible bends them.
namespace instructor::core {

/// A place or a direction in the model, in millimeters
using Point = std::array<double, 3>;

enum class FlexibleKind {
    Cable, // Cables, hoses, tubes. Bends along its middle, and keeps its length
    Sheet, // Insulation, foam, film. Bends across its width
    Seal,  // Gaskets, O-rings, cords. Can also be squeezed
    Plug,  // Plugs and grommets. Gets narrow where it is in its hole while it arrives
};

/// A cable that the author drew, because the model leaves it out
struct DrawnCable {
    std::vector<Point> route{}; // From one end to the other. A smooth curve goes through the points
    double diameter = 0.0;

    friend bool operator==(const DrawnCable&, const DrawnCable&) = default;
};

/// The narrow place of a plug, which sits in the hole. `from` and `to` are places along its line: 0 is the start, and 1
/// the end.
struct Neck {
    double from = 0.0;
    double to = 0.0;
    double diameter = 0.0;

    friend bool operator==(const Neck&, const Neck&) = default;
};

/// How a part can bend
struct FlexiblePart {
    FlexibleKind kind = FlexibleKind::Cable;
    std::vector<Point> line{};    // Through the part, in the shape that the model has. The points are at equal distances
    std::optional<Point> across{}; // Of a sheet: the direction that stays straight
    std::optional<Point> up{};     // Of a seal: from the side that it lies on to the side that is pressed
    bool closed = false;         // A ring. The last point of the line is the first one again
    double smallestRadius = 0.0; // The tightest bend that is allowed. 0 when nobody has said
    std::optional<Neck> neck{};        // Only for a plug. Its line is its axis, and ends at its wider end
    std::optional<DrawnCable> drawn{}; // Only for a cable that Author made. `line` follows from it
    /// Stiff parts or assemblies that move with a cable, such as its connectors, by their IDs. The numbers say where
    /// along the cable each of them sits: 0 is its start, and 1 its end.
    std::map<std::string, double> carries{};

    friend bool operator==(const FlexiblePart&, const FlexiblePart&) = default;
};

/// One shape that a flexible part has during a step
struct PartShape {
    std::string name{};          // "First plug in". Can be empty
    bool installed = false;      // The shape that the model has. `points` and `up` are not used then
    std::vector<Point> points{}; // A smooth curve goes through them. A part that is not a ring keeps its own length
    std::optional<Point> up{};   // Which side of the part is up at its start
    double squeeze = 1.0;        // The height compared with the model. Above 0
    double stretch = 1.0;        // The length compared with the model. Above 0. Not for a ring, which is as long as its points say
    double held = 0.0;           // The place along the part that leads the way here: 0 is its start, and 1 its end

    friend bool operator==(const PartShape&, const PartShape&) = default;
};

} // namespace instructor::core
