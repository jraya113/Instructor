#include "presentation_steps.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace instructor::spark {

namespace {

using nlohmann::json;

/// The view whose steps count. Null when no view has steps.
const json* ViewWithSteps(const json& presentation) {
    const auto hasSteps = [](const json& view) { return view.contains("steps") && !view.at("steps").empty(); };
    const json* first = nullptr;
    for (const auto& view : presentation.at("views")) {
        if (hasSteps(view)) {
            if (view.value("id", json()) == presentation.value("shown", json())) {
                return &view;
            }
            first = first ? first : &view;
        }
    }
    return first;
}

} // namespace

void AddSteps(const json& presentation, core::Project& project) {
    const auto* view = ViewWithSteps(presentation);
    if (!view) {
        return;
    }
    for (const auto& from : view->at("steps")) {
        auto& step = project.AddStep(project.steps.size());
        step.title = from.at("title").get<std::string>();
        step.parts = from.at("bodies").get<std::vector<std::string>>();
        if (step.title.empty() && !step.parts.empty()) {
            const auto* part = FindNode(project.model, step.parts.front());
            step.title = part ? part->name : std::string();
        }
    }
}

} // namespace instructor::spark
