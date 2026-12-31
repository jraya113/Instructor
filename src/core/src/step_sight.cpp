#include "instructor/core/step_sight.hpp"

#include "instructor/core/fixtures.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace instructor::core {

namespace {

constexpr std::size_t kMostNames = 6;

bool IsAmong(const std::set<std::string>& ids, std::string_view part) {
    return std::ranges::any_of(ids, [part](const auto& id) { return IsInNode(part, id); });
}

/// Takes a node out of the choices. An assembly around it is replaced by what else is in it.
void TakeOut(std::set<std::string>& ids, const std::vector<Node>& nodes, const std::string& id) {
    for (const auto& node : nodes) {
        if (node.id != id && IsInNode(id, node.id)) {
            if (ids.erase(node.id) > 0) {
                for (const auto& child : node.children) {
                    ids.insert(child.id);
                }
            }
            TakeOut(ids, node.children, id);
        }
    }
    std::erase_if(ids, [&id](const auto& other) { return IsInNode(other, id); });
}

/// Names an assembly instead of its parts when all of them are hidden.
void AddNames(const std::vector<Node>& nodes, const std::set<std::string>& hidden, std::vector<Added>& names) {
    for (const auto& node : nodes) {
        std::vector<const Node*> open{&node};
        bool hasPart = false;
        bool isHidden = true;
        while (!open.empty()) {
            const auto* each = open.back();
            open.pop_back();
            if (!each->shape.IsNull()) {
                hasPart = true;
                isHidden = isHidden && hidden.contains(each->id);
            }
            for (const auto& child : each->children) {
                open.push_back(&child);
            }
        }
        if (!hasPart || !isHidden) {
            AddNames(node.children, hidden, names);
        } else if (const auto same = std::ranges::find(names, node.name, &Added::name); same != names.end()) {
            ++same->count;
        } else {
            names.push_back({node.name});
        }
    }
}

} // namespace

StepSight SightIn(const Project& project, std::size_t position) {
    StepSight sight;
    if (position >= project.steps.size()) {
        return sight;
    }
    const auto& step = project.steps[position];
    if (step.hidden.empty() && step.seeThrough.empty()) {
        return sight; // The usual case, and fast in large models
    }
    const auto missing = project.PartsStillMissing(position);
    for (const auto* part : PartsOf(project.model)) {
        if (missing.contains(part->id)) {
            continue;
        }
        if (IsAmong(step.hidden, part->id) && !AddsPart(project.model, step, part->id)) {
            sight.hidden.insert(part->id);
        } else if (IsAmong(step.seeThrough, part->id)) {
            sight.seeThrough.insert(part->id);
        }
    }
    return sight;
}

Sight SightOf(const Step& step, std::string_view id) {
    return IsAmong(step.hidden, id) ? Sight::Hidden : IsAmong(step.seeThrough, id) ? Sight::SeeThrough : Sight::Normal;
}

void SetSight(const Model& model, Step& step, const std::string& id, Sight sight) {
    if (!FindNode(model, id)) {
        return;
    }
    TakeOut(step.hidden, model.roots, id);
    TakeOut(step.seeThrough, model.roots, id);
    if (sight == Sight::Hidden) {
        step.hidden.insert(id);
    } else if (sight == Sight::SeeThrough) {
        step.seeThrough.insert(id);
    }
}

std::string HiddenText(const Project& project, std::size_t position) {
    const auto hidden = SightIn(project, position).hidden;
    if (hidden.empty()) {
        return {};
    }
    std::vector<Added> names;
    AddNames(project.model.roots, hidden, names);
    std::string text = "In place, but not shown in this step: ";
    for (std::size_t i = 0; i < names.size() && i < kMostNames; ++i) {
        text += (i > 0 ? ", " : "") + (names[i].count > 1 ? std::to_string(names[i].count) + " x " : std::string()) + names[i].name;
    }
    if (names.size() > kMostNames) {
        text += " and " + std::to_string(names.size() - kMostNames) + " more";
    }
    return text;
}

} // namespace instructor::core
