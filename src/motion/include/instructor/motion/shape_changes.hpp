#pragma once

#include "instructor/core/project.hpp"
#include "instructor/flexible/bending.hpp"

#include <cstddef>
#include <map>
#include <optional>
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

    /// How far the new parts have arrived, from 0 to 1, for ModelView::SetArrival
    [[nodiscard]] double ArrivalAt(double progress) const;

    /// The shapes of all parts that do not have the shape of the model all the time, by their IDs
    [[nodiscard]] std::map<std::string, flexible::BentShape> ShapesAt(double progress) const;

private:
    struct Stage {
        flexible::BentShape shape;
        double held = 0.0;
    };
    struct Changes {
        std::vector<Stage> stages; // At least one
        bool closed = false;
    };

    std::map<std::string, Changes> parts_;
    int legs_ = 0;
    bool hasArrivals_ = false;
};

} // namespace instructor::motion
