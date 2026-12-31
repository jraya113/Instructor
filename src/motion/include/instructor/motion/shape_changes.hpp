#pragma once

#include "instructor/core/project.hpp"
#include "instructor/flexible/bending.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace instructor::motion {

/// The parts of a project that can bend, by their IDs, ready for the 3D view. Leaves out a part whose line makes no
/// sense.
[[nodiscard]] std::map<std::string, flexible::Bendable> BendableParts(const core::Project& project);

/// One shape of a part, ready for the 3D view. `rest` is what BendableParts gives for the part. Nothing when no line
/// goes through the points of the shape.
[[nodiscard]] std::optional<flexible::BentShape> BentShapeOf(const core::PartShape& shape, const core::FlexiblePart& part, const flexible::Bendable& rest);

/// How flexible parts change their shapes in one step. New parts arrive first, all together, and then the shapes
/// change. One progress from 0 to 1 runs all of it, in legs of the same length.
class ShapeChanges {
public:
    ShapeChanges(const core::Project& project, std::size_t step);

    /// How many legs the step has. Each should take as long as an arrival. 0 when nothing moves.
    [[nodiscard]] int Legs() const { return legs_; }

    /// Whether the part has more than one shape during the step. A part that only arrives has one.
    [[nodiscard]] bool Changes(const std::string& part) const;

    /// The parts that change their shape during the step, and the connectors that go with them
    [[nodiscard]] std::set<std::string> Moving() const;

    /// How far the new parts have arrived, from 0 to 1, for ModelView::SetArrival
    [[nodiscard]] double ArrivalAt(double progress) const;

    /// The shapes of all parts that do not have the shape of the model all the time, by their IDs
    [[nodiscard]] std::map<std::string, flexible::BentShape> ShapesAt(double progress) const;

private:
    struct Stage {
        flexible::BentShape shape;
        double held = 0.0;
    };
    struct PartChanges {
        std::vector<Stage> stages; // At least one
        bool closed = false;
        std::map<std::string, double> carries{}; // As in flexible::Bendable
    };

    std::map<std::string, PartChanges> parts_;
    int legs_ = 0;
    bool hasArrivals_ = false;
};

} // namespace instructor::motion
