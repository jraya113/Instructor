#include "instructor/assistant/instruction_check.hpp"

#include "instructor/core/fasteners.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace instructor::assistant {

namespace {

using nlohmann::json;

constexpr std::size_t kMostIds = 100;

json Problem(const std::string& text, const char* what, const std::vector<std::string>& ids) {
    json out{{"problem", text}, {"count", ids.size()}};
    out[what] = std::vector<std::string>(ids.begin(), ids.begin() + static_cast<std::ptrdiff_t>(std::min(ids.size(), kMostIds)));
    return out;
}

bool Adds(const core::Step& step, const std::string& part) {
    return std::ranges::any_of(step.parts, [&part](const auto& id) { return core::IsInNode(part, id); });
}

} // namespace

json CheckInstruction(const core::Project& project) {
    std::vector<std::string> inNoStep;
    std::vector<std::string> inSeveral;
    for (const auto* part : core::PartsOf(project.model)) {
        const auto count = std::ranges::count_if(project.steps, [part](const auto& step) { return Adds(step, part->id); });
        if (count == 0) {
            inNoStep.push_back(part->id);
        } else if (count > 1) {
            inSeveral.push_back(part->id);
        }
    }
    std::vector<std::string> gone;
    std::vector<std::string> withoutText;
    std::vector<std::string> withoutTorque;
    std::vector<std::string> withoutFasteners;
    for (const auto& step : project.steps) {
        std::ranges::copy_if(step.parts, std::back_inserter(gone), [&](const auto& id) { return !core::FindNode(project.model, id); });
        if (step.text.empty()) {
            withoutText.push_back(step.id);
        }
        if (std::ranges::any_of(step.fasteners, [](const auto& fastener) { return fastener.torque.empty(); })) {
            withoutTorque.push_back(step.id);
        }
        if (step.fasteners.empty() && !core::FastenersIn(project.model, step).empty()) {
            withoutFasteners.push_back(step.id);
        }
    }
    json problems = json::array();
    const auto add = [&problems](const std::string& text, const char* what, const std::vector<std::string>& ids) {
        if (!ids.empty()) {
            problems.push_back(Problem(text, what, ids));
        }
    };
    add("No step adds these parts, so they are shown from the first step on.", "parts", inNoStep);
    add("More than one step adds these parts.", "parts", inSeveral);
    add("Steps add these parts, but the model does not have them.", "parts", gone);
    add("These steps do not say what to do.", "steps", withoutText);
    add("Parts in these steps look like fasteners, but the lists of fasteners are empty.", "steps", withoutFasteners);
    add("Fasteners in these steps have no torque. Washers and pins need none. Ask the person for the others, and never make one up.", "steps", withoutTorque);
    return problems;
}

} // namespace instructor::assistant
