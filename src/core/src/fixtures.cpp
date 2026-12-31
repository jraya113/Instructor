#include "instructor/core/fixtures.hpp"

#include <algorithm>

namespace instructor::core {

bool IsFixture(const Model& model, std::string_view id) {
    return std::ranges::any_of(model.fixtures, [id](const auto& fixture) { return IsInNode(id, fixture); });
}

const std::string* AdderOf(const Model& model, const Step& step, std::string_view part) {
    const auto adder = std::ranges::find_if(step.parts, [part](const auto& id) { return IsInNode(part, id); });
    return adder == step.parts.end() || IsFixture(model, part) ? nullptr : &*adder;
}

bool AddsPart(const Model& model, const Step& step, std::string_view part) {
    return AdderOf(model, step, part) != nullptr;
}

std::set<std::string> PartsAddedBy(const Model& model, const Step& step) {
    std::set<std::string> added;
    for (const auto* part : PartsOf(model)) {
        if (AddsPart(model, step, part->id)) {
            added.insert(part->id);
        }
    }
    return added;
}

std::vector<Added> NamesAddedBy(const Model& model, const Step& step) {
    std::vector<Added> all;
    std::set<std::string_view> seen;
    for (const auto& id : step.parts) {
        const bool isInAnother = std::ranges::any_of(step.parts, [&id](const auto& other) { return other != id && IsInNode(id, other); });
        const auto* node = FindNode(model, id);
        if (!node || isInAnother || IsFixture(model, id) || !seen.insert(id).second) {
            continue;
        }
        const auto same = std::ranges::find(all, node->name, &Added::name);
        if (same == all.end()) {
            all.push_back({node->name});
        } else {
            ++same->count;
        }
    }
    return all;
}

std::size_t MarkAsFixture(Project& project, const std::string& id) {
    if (IsFixture(project.model, id) || !FindNode(project.model, id)) {
        return 0;
    }
    const auto isInside = [&id](const auto& other) { return IsInNode(other, id); };
    std::erase_if(project.model.fixtures, isInside);
    project.model.fixtures.insert(id);
    std::size_t changed = 0;
    for (auto& step : project.steps) {
        changed += std::erase_if(step.parts, isInside) > 0 ? 1 : 0;
        std::erase_if(step.arrivals, [&isInside](const auto& arrival) { return isInside(arrival.first); });
    }
    return changed;
}

void UnmarkFixture(Project& project, const std::string& id) {
    std::erase_if(project.model.fixtures, [&id](const auto& fixture) { return IsInNode(id, fixture); });
}

std::vector<std::string> FixtureNames(const Model& model) {
    std::vector<std::string> names;
    ForEachNode(model, [&](const Node& node) {
        if (model.fixtures.contains(node.id)) {
            names.push_back(node.name);
        }
    });
    return names;
}

} // namespace instructor::core
