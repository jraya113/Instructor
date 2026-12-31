#include "instructor/motion/shape_changes.hpp"

#include "instructor/core/fixtures.hpp"
#include "instructor/flexible/line.hpp"
#include "instructor/motion/arrival.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <utility>

namespace instructor::motion {

namespace {

using core::PartShape;
using core::Vec3;

Vec3 ToVec3(const core::Point& p) {
    return {p[0], p[1], p[2]};
}

std::vector<Vec3> ToVec3(const std::vector<core::Point>& points) {
    std::vector<Vec3> out;
    out.reserve(points.size());
    for (const auto& p : points) {
        out.push_back(ToVec3(p));
    }
    return out;
}

flexible::FrameOptions FramesOf(const core::FlexiblePart& part) {
    flexible::FrameOptions options;
    if (part.kind == core::FlexibleKind::Sheet && part.across) {
        options.across = ToVec3(*part.across);
    }
    if (part.up) {
        options.up = ToVec3(*part.up);
    }
    options.closed = part.closed;
    return options;
}

/// Nothing when no line goes through the points
std::optional<flexible::Line> LineOf(const PartShape& shape, const core::FlexiblePart& part, const flexible::Line& rest) {
    if (shape.installed) {
        return rest;
    }
    const auto curve = flexible::Smooth(ToVec3(shape.points), part.closed);
    // The ends of a ring have to meet, so it is as long as its curve. All others keep their length, unless they stretch.
    const double length = part.closed ? flexible::LengthOf(curve) : flexible::LengthOf(rest.points) * shape.stretch;
    auto points = flexible::Evenly(curve, static_cast<int>(rest.points.size()) - 1, length);
    if (points.empty()) {
        return std::nullopt;
    }
    if (part.closed) {
        points.back() = points.front();
    }
    auto options = FramesOf(part);
    if (shape.up) {
        options.up = ToVec3(*shape.up);
    }
    return flexible::WithFrames(std::move(points), options);
}

/// The shapes that a step gives a part. Null when it gives none.
const std::vector<PartShape>* ShapesIn(const core::Step& step, const std::string& part) {
    const auto found = step.shapes.find(part);
    return found == step.shapes.end() || found->second.empty() ? nullptr : &found->second;
}

/// The shape that the part has when the step begins. Null for the shape of the model.
///
/// It is the last one of the steps before. A part that has been there from the start without one already has the shape
/// with which its first change begins. A part that a step adds without a shape comes as in the model.
const PartShape* ShapeBefore(const core::Project& project, std::size_t position, const std::string& part) {
    const auto& steps = project.steps;
    const PartShape* shape = nullptr;
    bool isKnown = false;
    for (std::size_t i = 0; i < position; ++i) {
        if (const auto* shapes = ShapesIn(steps[i], part)) {
            shape = &shapes->back();
            isKnown = true;
        } else {
            isKnown = isKnown || AddsPart(project.model, steps[i], part);
        }
    }
    for (std::size_t i = position; i < steps.size() && !isKnown; ++i) {
        if (AddsPart(project.model, steps[i], part)) {
            break; // It is not there yet.
        }
        if (const auto* shapes = ShapesIn(steps[i], part)) {
            return &shapes->front();
        }
    }
    return shape;
}

/// The first step that adds the part, counted from 1. 0 when it is there from the start.
std::size_t FirstStepWith(const core::Project& project, const std::string& part) {
    const auto step = std::ranges::find_if(project.steps, [&](const auto& each) { return AddsPart(project.model, each, part); });
    return step == project.steps.end() ? 0 : static_cast<std::size_t>(step - project.steps.begin()) + 1;
}

/// The parts that move with this cable. An assembly stands for all of its parts. A part that is there before its cable
/// stays in its place, because then the cable is plugged into it. So does a fixture.
std::map<std::string, double> CarriedParts(const core::Project& project, const std::string& cable, const core::FlexiblePart& part) {
    std::map<std::string, double> carried;
    if (part.carries.empty()) {
        return carried;
    }
    const auto start = FirstStepWith(project, cable);
    for (const auto* node : PartsOf(project.model)) {
        const auto by = std::ranges::find_if(part.carries, [node](const auto& entry) { return core::IsInNode(node->id, entry.first); });
        if (by != part.carries.end() && !IsFixture(project.model, node->id) && FirstStepWith(project, node->id) >= start) {
            carried.emplace(node->id, by->second);
        }
    }
    return carried;
}

} // namespace

std::map<std::string, flexible::Bendable> BendableParts(const core::Project& project) {
    std::map<std::string, flexible::Bendable> parts;
    std::set<std::string> taken; // A part goes with one cable only: the one whose ID comes first.
    for (const auto& [id, part] : project.flexible) {
        const bool lacksSomething = (part.kind == core::FlexibleKind::Sheet && !part.across) || (part.kind == core::FlexibleKind::Plug && !part.neck);
        if (part.line.size() > 1 && !lacksSomething) {
            const auto options = FramesOf(part);
            auto carried = CarriedParts(project, id, part);
            std::erase_if(carried, [&taken](const auto& entry) { return !taken.insert(entry.first).second; });
            parts.emplace(id, flexible::Bendable{flexible::WithFrames(ToVec3(part.line), options), options.across, part.neck, std::move(carried)});
        }
    }
    return parts;
}

std::optional<flexible::BentShape> BentShapeOf(const PartShape& shape, const core::FlexiblePart& part, const flexible::Bendable& rest) {
    auto line = LineOf(shape, part, rest.line);
    if (!line) {
        return std::nullopt;
    }
    const double stretch = shape.installed ? 1.0 : flexible::LengthOf(line->points) / flexible::LengthOf(rest.line.points);
    return flexible::BentShape{std::move(*line), shape.squeeze, {}, flexible::WidthWhenStretched(stretch)};
}

ShapeChanges::ShapeChanges(const core::Project& project, std::size_t position) {
    if (position >= project.steps.size()) {
        return;
    }
    const auto& step = project.steps[position];
    hasArrivals_ = !step.parts.empty();
    legs_ = hasArrivals_ ? 1 : 0;
    for (const auto& [id, rest] : BendableParts(project)) {
        const auto& part = project.flexible.at(id);
        if (part.kind == core::FlexibleKind::Plug) {
            // The 3D view makes it narrow while it arrives, unless it has a shape here.
            if (AddsPart(project.model, step, id) && !GoesThroughItsHole(project, position, id)) {
                parts_.emplace(id, PartChanges{{{{rest.line}}}, false, {}});
            }
            continue;
        }
        std::vector<PartShape> wanted;
        const auto* before = ShapeBefore(project, position, id);
        const auto* shapes = ShapesIn(step, id);
        const bool isInModelShape = !before && !shapes;
        if (isInModelShape) {
            continue;
        }
        if (before) {
            wanted.push_back(*before);
        } else if (!AddsPart(project.model, step, id)) {
            wanted.push_back({.installed = true});
        }
        if (shapes) {
            // The first one can be the shape that the part has already.
            const bool isThere = !wanted.empty() && wanted.back() == shapes->front();
            wanted.insert(wanted.end(), shapes->begin() + (isThere ? 1 : 0), shapes->end());
        }
        PartChanges changes;
        changes.closed = part.closed;
        changes.carries = rest.carries;
        for (const auto& shape : wanted) {
            if (auto bent = BentShapeOf(shape, part, rest)) {
                changes.stages.push_back({std::move(*bent), shape.held});
            }
        }
        if (!changes.stages.empty()) {
            legs_ = std::max(legs_, (hasArrivals_ ? 1 : 0) + static_cast<int>(changes.stages.size()) - 1);
            parts_.emplace(id, std::move(changes));
        }
    }
}

bool ShapeChanges::Changes(const std::string& part) const {
    const auto found = parts_.find(part);
    return found != parts_.end() && found->second.stages.size() > 1;
}

std::set<std::string> ShapeChanges::Moving() const {
    std::set<std::string> moving;
    for (const auto& [id, part] : parts_) {
        if (Changes(id)) {
            moving.insert(id);
            for (const auto& [carried, place] : part.carries) {
                moving.insert(carried);
            }
        }
    }
    return moving;
}

double ShapeChanges::ArrivalAt(double progress) const {
    return hasArrivals_ ? std::clamp(progress * legs_, 0.0, 1.0) : 1.0;
}

std::map<std::string, flexible::BentShape> ShapeChanges::ShapesAt(double progress) const {
    std::map<std::string, flexible::BentShape> shapes;
    const double way = std::max(0.0, std::clamp(progress, 0.0, 1.0) * legs_ - (hasArrivals_ ? 1.0 : 0.0));
    for (const auto& [id, part] : parts_) {
        const auto from = static_cast<std::size_t>(way);
        if (from + 1 >= part.stages.size()) {
            shapes.emplace(id, part.stages.back().shape);
            continue;
        }
        const double share = way - static_cast<double>(from);
        const double eased = share * share * (3.0 - 2.0 * share); // Slow at both ends
        const auto& a = part.stages[from].shape;
        const auto& b = part.stages[from + 1];
        shapes.emplace(id, flexible::BentShape{flexible::Between(a.line, b.shape.line, eased, {b.held, part.closed}),
                                               std::lerp(a.squeeze, b.shape.squeeze, eased), {}, std::lerp(a.width, b.shape.width, eased)});
    }
    return shapes;
}

} // namespace instructor::motion
