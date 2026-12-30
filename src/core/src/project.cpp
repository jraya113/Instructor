#include "instructor/core/project.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace instructor::core {

Step& Project::AddStep(std::size_t position) {
    Step step;
    step.id = "step-" + std::to_string(nextStep++);
    const auto at = steps.begin() + static_cast<std::ptrdiff_t>(std::min(position, steps.size()));
    return *steps.insert(at, std::move(step));
}

void Project::MoveStep(std::size_t from, std::size_t to) {
    if (from >= steps.size() || to >= steps.size()) {
        return;
    }
    const auto begin = steps.begin();
    const auto a = static_cast<std::ptrdiff_t>(from);
    const auto b = static_cast<std::ptrdiff_t>(to);
    if (a < b) {
        std::rotate(begin + a, begin + a + 1, begin + b + 1);
    } else {
        std::rotate(begin + b, begin + a, begin + a + 1);
    }
}

void Project::RemoveStep(std::size_t position) {
    if (position < steps.size()) {
        steps.erase(steps.begin() + static_cast<std::ptrdiff_t>(position));
    }
}

std::set<std::string> Project::PartsStillMissing(std::size_t position) const {
    std::set<std::string> missing;
    for (const auto* part : PartsOf(model)) {
        const auto adds = [part](const Step& step) {
            return std::any_of(step.parts.begin(), step.parts.end(), [part](const auto& id) { return IsInNode(part->id, id); });
        };
        const auto first = std::find_if(steps.begin(), steps.end(), adds);
        if (first != steps.end() && static_cast<std::size_t>(std::distance(steps.begin(), first)) > position) {
            missing.insert(part->id);
        }
    }
    return missing;
}

std::vector<Step> PlaceholderSteps(const Model& model) {
    const auto* nodes = &model.roots;
    while (nodes->size() == 1 && nodes->front().IsAssembly()) {
        nodes = &nodes->front().children; // One unit around everything is no step.
    }
    std::vector<Step> steps;
    for (const auto& node : *nodes) {
        Step step;
        step.id = "step-" + std::to_string(steps.size() + 1);
        step.title = node.name;
        step.parts = {node.id};
        steps.push_back(std::move(step));
    }
    return steps;
}

bool IsInNode(std::string_view part, std::string_view id) {
    return part == id || (part.size() > id.size() && part.starts_with(id) && part[id.size()] == '/');
}

} // namespace instructor::core
