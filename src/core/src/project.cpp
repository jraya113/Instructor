#include "instructor/core/project.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <utility>

namespace instructor::core {

namespace {

std::string Lower(std::string_view text) {
    std::string lower(text);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower;
}

/// Only letters, digits and a few signs that every system allows in file names. Others become "_".
std::string SafeName(std::string_view wanted) {
    std::string name;
    for (const char c : wanted) {
        const bool isFine = std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_' || c == '.';
        name += isFine ? c : '_';
    }
    const auto start = name.find_first_not_of('.');
    return start == std::string::npos ? "file" : name.substr(start);
}

} // namespace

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

std::string Project::AddMedia(std::string_view wanted, std::string bytes) {
    for (const auto& [name, known] : media) {
        if (known == bytes) {
            return name;
        }
    }
    const std::string safe = SafeName(wanted);
    const auto dot = std::min(safe.rfind('.'), safe.size());
    // Windows takes names that differ only in capital letters for the same.
    const auto isTaken = [this](const std::string& name) {
        return std::any_of(media.begin(), media.end(), [lower = Lower(name)](const auto& entry) { return Lower(entry.first) == lower; });
    };
    std::string name = safe;
    for (int number = 2; isTaken(name); ++number) {
        name = safe.substr(0, dot) + "-" + std::to_string(number) + safe.substr(dot);
    }
    media.emplace(name, std::move(bytes));
    return name;
}

void Project::RemoveUnusedMedia() {
    std::set<std::string> used;
    for (const auto& step : steps) {
        for (const auto& attachment : step.attachments) {
            used.insert(attachment.media);
        }
        for (const auto& tool : step.tools) {
            used.insert(tool.picture);
        }
    }
    std::erase_if(media, [&used](const auto& entry) { return !used.contains(entry.first); });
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
