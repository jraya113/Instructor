#include "project_needs.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>

namespace instructor::core {

namespace {

// What a project can need from version 2 on. A program that does not know a word would lose that when it saves.
constexpr const char* kStations = "stations";
constexpr const char* kChecklists = "checklists";
constexpr const char* kFlexible = "flexible";
constexpr const char* kDrawnCables = "drawn-cables";
constexpr const char* kPlugs = "plugs";
constexpr const char* kConnectors = "connectors";
constexpr const char* kStretching = "stretching";
constexpr const char* kNotShown = "not-shown"; // An older program would show the model as if it were whole.
constexpr const char* kFixtures = "fixtures";  // An older program would lose which parts are no part of the product.
constexpr const char* kOtherDocument = "source-document"; // Trial 8 would compare with the main model of the file.
constexpr const char* kHiddenInStep = "hidden-in-step"; // An older program would cover the work with these parts.
constexpr const char* kSeeThrough = "see-through";     // The same
constexpr const char* kPhases = "phases";
constexpr std::array kKnownNeeds{kStations,   kChecklists, kFlexible, kDrawnCables,  kPlugs,      kConnectors,
                                 kStretching, kNotShown,   kFixtures, kHiddenInStep, kSeeThrough, kPhases, kOtherDocument};

bool AsksForMore(const Note& note) { return note.kind == NoteKind::Check && note.question.has_value(); }

bool Stretches(const Step& step) {
    return std::ranges::any_of(step.shapes, [](const auto& entry) {
        return std::ranges::any_of(entry.second, [](const PartShape& shape) { return shape.stretch != 1.0; });
    });
}

} // namespace

std::vector<std::string> NeedsOf(const Project& project, bool linksToOtherDocument) {
    std::vector<std::string> needs;
    const auto isDivided = [](const Step& step) { return !step.station.empty() || !step.place.empty() || !step.after.empty(); };
    if (!project.stations.empty() || std::ranges::any_of(project.steps, isDivided)) {
        needs.emplace_back(kStations);
    }
    const auto asksForMore = [](const Step& step) { return std::ranges::any_of(step.notes, AsksForMore); };
    if (!project.checklists.empty() || project.shiftChecklists != ShiftChecklists() || std::ranges::any_of(project.steps, asksForMore)) {
        needs.emplace_back(kChecklists);
    }
    if (!project.flexible.empty() || std::ranges::any_of(project.steps, [](const Step& step) { return !step.shapes.empty(); })) {
        needs.emplace_back(kFlexible);
    }
    if (std::ranges::any_of(project.flexible, [](const auto& entry) { return entry.second.drawn.has_value(); })) {
        needs.emplace_back(kDrawnCables); // A word of its own, because Trial 3 knows flexible parts but would drop the routes.
    }
    if (std::ranges::any_of(project.flexible, [](const auto& entry) { return entry.second.kind == FlexibleKind::Plug; })) {
        needs.emplace_back(kPlugs);
    }
    if (std::ranges::any_of(project.flexible, [](const auto& entry) { return !entry.second.carries.empty(); })) {
        needs.emplace_back(kConnectors);
    }
    if (std::ranges::any_of(project.steps, Stretches)) {
        needs.emplace_back(kStretching);
    }
    if (!project.model.notShown.empty()) {
        needs.emplace_back(kNotShown);
    }
    if (!project.model.fixtures.empty()) {
        needs.emplace_back(kFixtures);
    }
    if (std::ranges::any_of(project.steps, [](const Step& step) { return !step.hidden.empty(); })) {
        needs.emplace_back(kHiddenInStep);
    }
    if (std::ranges::any_of(project.steps, [](const Step& step) { return !step.seeThrough.empty(); })) {
        needs.emplace_back(kSeeThrough);
    }
    if (!project.phases.empty()) {
        needs.emplace_back(kPhases);
    }
    if (linksToOtherDocument) {
        needs.emplace_back(kOtherDocument);
    }
    return needs;
}

bool KnowsAll(const nlohmann::json& needs) {
    return std::ranges::all_of(needs, [](const nlohmann::json& need) {
        return std::ranges::any_of(kKnownNeeds, [&need](const char* known) { return need == known; });
    });
}

} // namespace instructor::core
