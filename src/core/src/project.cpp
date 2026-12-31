#include "instructor/core/project.hpp"

#include "instructor/core/fixtures.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <random>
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

std::vector<const Node*> WithoutFixtures(const Model& model, const std::vector<Node>& nodes) {
    std::vector<const Node*> others;
    for (const auto& node : nodes) {
        if (!IsFixture(model, node.id)) {
            others.push_back(&node);
        }
    }
    return others;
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
        const std::string id = steps[position].id;
        steps.erase(steps.begin() + static_cast<std::ptrdiff_t>(position));
        for (auto& step : steps) {
            std::erase(step.after, id);
        }
    }
}

void Project::SetStations(std::vector<Station> wanted) {
    stations = std::move(wanted);
    for (auto& step : steps) {
        const auto station = std::ranges::find(stations, step.station, &Station::id);
        if (station == stations.end()) {
            step.station.clear();
            step.place.clear();
        } else if (std::ranges::find(station->places, step.place, &Place::id) == station->places.end()) {
            step.place.clear();
        }
    }
    for (auto& checklist : checklists) {
        std::erase_if(checklist.stations, [this](const auto& id) { return std::ranges::find(stations, id, &Station::id) == stations.end(); });
    }
}

std::vector<std::size_t> Project::StepsAt(std::string_view station, std::string_view place) const {
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const auto& step = steps[i];
        const bool isHere = station.empty() || step.station.empty() ||
                            (step.station == station && (place.empty() || step.place.empty() || step.place == place));
        if (isHere) {
            found.push_back(i);
        }
    }
    return found;
}

std::vector<std::size_t> Project::StepsBefore(std::size_t position) const {
    std::vector<std::size_t> found;
    for (std::size_t i = 0; position < steps.size() && i < steps.size(); ++i) {
        if (i != position && std::ranges::find(steps[position].after, steps[i].id) != steps[position].after.end()) {
            found.push_back(i);
        }
    }
    return found;
}

bool Project::MayRunTogether(std::size_t one, std::size_t other) const {
    const std::size_t first = std::min(one, other);
    const std::size_t last = std::max(one, other);
    if (first == last || last >= steps.size()) {
        return false;
    }
    // A step without a station or a place is for everyone there.
    const auto isForBoth = [](const std::string& a, const std::string& b) { return a.empty() || b.empty() || a == b; };
    const auto haveSamePerson = [&](const Step& a, const Step& b) {
        return a.station.empty() || b.station.empty() || (a.station == b.station && isForBoth(a.place, b.place));
    };
    std::vector<std::size_t> waiting{first}; // The steps that cannot begin before `first` is finished
    for (std::size_t i = first + 1; i <= last; ++i) {
        const bool waits = std::ranges::any_of(waiting, [&](std::size_t before) {
            return haveSamePerson(steps[before], steps[i]) || std::ranges::find(steps[i].after, steps[before].id) != steps[i].after.end();
        });
        if (waits) {
            waiting.push_back(i);
        }
    }
    return waiting.back() != last;
}

std::string Project::WhereOf(const Step& step) const {
    const auto station = std::ranges::find(stations, step.station, &Station::id);
    if (step.station.empty() || station == stations.end()) {
        return {};
    }
    const auto place = std::ranges::find(station->places, step.place, &Place::id);
    return place == station->places.end() ? station->name : station->name + ", " + place->name;
}

std::string RandomId() {
    constexpr std::string_view kDigits = "0123456789abcdef";
    std::random_device random;
    std::string id;
    for (int i = 0; i < 16; ++i) {
        id += kDigits[random() % kDigits.size()];
    }
    return id;
}

std::string Project::AddMedia(std::string_view wanted, std::string bytes) {
    for (const auto& [name, known] : media) {
        if (known == bytes) {
            return name;
        }
    }
    for (auto file = removedMedia.begin(); file != removedMedia.end(); ++file) {
        if (file->second == bytes) {
            return media.insert(removedMedia.extract(file)).position->first;
        }
    }
    const std::string safe = SafeName(wanted);
    const auto dot = std::min(safe.rfind('.'), safe.size());
    // Windows takes names that differ only in capital letters for the same.
    const auto isTaken = [this](const std::string& name) {
        const auto isSame = [lower = Lower(name)](const auto& entry) { return Lower(entry.first) == lower; };
        return std::ranges::any_of(media, isSame) || std::ranges::any_of(removedMedia, isSame);
    };
    std::string name = safe;
    for (int number = 2; isTaken(name); ++number) {
        name = safe.substr(0, dot) + "-" + std::to_string(number) + safe.substr(dot);
    }
    media.emplace(name, std::move(bytes));
    return name;
}

std::set<std::string> MediaOf(const std::vector<Step>& steps) {
    std::set<std::string> used;
    for (const auto& step : steps) {
        for (const auto& attachment : step.attachments) {
            used.insert(attachment.media);
        }
        for (const auto& tool : step.tools) {
            used.insert(tool.picture);
        }
    }
    return used;
}

void Project::RemoveUnusedMedia() {
    const auto used = MediaOf(steps);
    for (auto file = media.begin(); file != media.end();) {
        const auto next = std::next(file);
        if (!used.contains(file->first)) {
            removedMedia.insert(media.extract(file));
        }
        file = next;
    }
}

std::set<std::string> Project::PartsStillMissing(std::size_t position) const {
    std::set<std::string> missing;
    for (const auto* part : PartsOf(model)) {
        const auto adds = [&](const Step& step) { return AddsPart(model, step, part->id); };
        const auto first = std::find_if(steps.begin(), steps.end(), adds);
        if (first != steps.end() && static_cast<std::size_t>(std::distance(steps.begin(), first)) > position) {
            missing.insert(part->id);
        }
    }
    return missing;
}

std::vector<Step> PlaceholderSteps(const Model& model) {
    auto nodes = WithoutFixtures(model, model.roots);
    while (nodes.size() == 1 && nodes.front()->IsAssembly()) {
        nodes = WithoutFixtures(model, nodes.front()->children); // One unit around everything is no step.
    }
    std::vector<Step> steps;
    for (const auto* node : nodes) {
        Step step;
        step.id = "step-" + std::to_string(steps.size() + 1);
        step.title = node->name;
        step.parts = {node->id};
        steps.push_back(std::move(step));
    }
    return steps;
}

bool IsInNode(std::string_view part, std::string_view id) {
    return part == id || (part.size() > id.size() && part.starts_with(id) && part[id.size()] == '/');
}

} // namespace instructor::core
