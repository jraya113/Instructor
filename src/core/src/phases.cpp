// The functions of Project that group the steps into phases.
#include "instructor/core/project.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace instructor::core {

namespace {

/// The place of a phase in the order, from 1. 0 for a step without one, because those come first.
std::size_t RankOf(const std::vector<Phase>& phases, const std::string& id) {
    const auto found = std::ranges::find(phases, id, &Phase::id);
    return id.empty() || found == phases.end() ? 0 : static_cast<std::size_t>(found - phases.begin()) + 1;
}

} // namespace

void Project::MoveStep(std::size_t from, std::size_t to) {
    if (from >= steps.size() || to >= steps.size() || from == to) {
        return;
    }
    // It keeps its phase as long as it is among the steps of that. Otherwise, it joins the step whose place it takes.
    MoveStep(from, to, steps[to].phase);
}

std::size_t Project::MoveStep(std::size_t from, std::size_t to, const std::string& phase) {
    if (from >= steps.size() || to >= steps.size()) {
        return from;
    }
    const std::string id = steps[from].id;
    steps[from].phase = phase;
    const auto begin = steps.begin();
    const auto a = static_cast<std::ptrdiff_t>(from);
    const auto b = static_cast<std::ptrdiff_t>(to);
    if (a < b) {
        std::rotate(begin + a, begin + a + 1, begin + b + 1);
    } else {
        std::rotate(begin + b, begin + a, begin + a + 1);
    }
    OrderByPhases();
    return static_cast<std::size_t>(std::ranges::find(steps, id, &Step::id) - steps.begin());
}

std::string Project::StartPhase(std::size_t position, std::string name) {
    Phase phase{RandomId(), std::move(name)};
    if (position >= steps.size()) {
        phases.push_back(phase);
        return phase.id;
    }
    const std::string old = steps[position].phase;
    phases.insert(phases.begin() + static_cast<std::ptrdiff_t>(RankOf(phases, old)), phase);
    for (std::size_t i = position; i < steps.size() && steps[i].phase == old; ++i) {
        steps[i].phase = phase.id;
    }
    return phase.id;
}

void Project::SetPhases(std::vector<Phase> wanted) {
    std::map<std::string, std::string> joins; // Where the steps of each phase go
    std::string before;
    for (const auto& phase : phases) {
        if (RankOf(wanted, phase.id) > 0) {
            before = phase.id;
        }
        joins[phase.id] = before;
    }
    phases = std::move(wanted);
    for (auto& step : steps) {
        const auto found = joins.find(step.phase);
        step.phase = found == joins.end() ? std::string() : found->second;
    }
    OrderByPhases();
}

const Phase* Project::PhaseOf(const Step& step) const {
    const auto rank = RankOf(phases, step.phase);
    return rank == 0 ? nullptr : &phases[rank - 1];
}

std::string Project::PhaseStartingAt(const std::vector<std::size_t>& own, std::size_t position) const {
    const auto here = std::ranges::find(own, position);
    if (here == own.end() || position >= steps.size()) {
        return {};
    }
    const bool goesOn = here != own.begin() && steps[*std::prev(here)].phase == steps[position].phase;
    const auto* phase = PhaseOf(steps[position]);
    return goesOn || !phase ? std::string() : phase->name;
}

void Project::OrderByPhases() {
    for (auto& step : steps) {
        if (RankOf(phases, step.phase) == 0) {
            step.phase.clear();
        }
    }
    std::ranges::stable_sort(steps, {}, [this](const Step& step) { return RankOf(phases, step.phase); });
}

} // namespace instructor::core
