#pragma once

#include "instructor/core/project.hpp"

#include <cstddef>
#include <set>
#include <string>
#include <string_view>

// Parts that would cover the work of a step are hidden or see-through in it. See docs/step_sight.md.
namespace instructor::core {

/// How a step shows a part that is there
enum class Sight { Normal, SeeThrough, Hidden };

/// The IDs of the parts that are not simply drawn in a step, without assemblies. No part is in both.
struct StepSight {
    std::set<std::string> hidden;
    std::set<std::string> seeThrough;
};

/// What everyone who draws the step at `position` has to follow. Parts that are not there yet are not among them. A step
/// never hides a part that it adds. Empty when there is no such step.
[[nodiscard]] StepSight SightIn(const Project& project, std::size_t position);

/// What the author chose for this part or assembly in the step. Normal for an assembly of which only some parts have a choice.
[[nodiscard]] Sight SightOf(const Step& step, std::string_view id);

/// Shows this part or assembly in the step in this way, with everything in it. Choices for something inside it end. When an
/// assembly around it had another choice, its other parts keep that one.
void SetSight(const Model& model, Step& step, const std::string& id, Sight sight);

/// Tells the operator which parts are in place although the step does not show them. Empty when it hides none.
[[nodiscard]] std::string HiddenText(const Project& project, std::size_t position);

} // namespace instructor::core
