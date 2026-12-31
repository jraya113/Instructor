#include "instructor/core/history.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <set>
#include <utility>

namespace instructor::core {

namespace {

constexpr std::size_t kMostStates = 201; // The one now, and 200 to go back to
constexpr auto kPause = std::chrono::seconds(1); // Ends a run of typing

bool IsDrawn(const Project& project, const Node& node) {
    const auto part = project.flexible.find(node.id);
    return part != project.flexible.end() && part->second.drawn.has_value();
}

/// Without looking at names and colors
bool HaveSameParts(const std::vector<Node>& a, const std::vector<Node>& b) {
    return std::ranges::equal(a, b, [](const Node& one, const Node& other) {
        return one.id == other.id && one.shape == other.shape && HaveSameParts(one.children, other.children);
    });
}

/// Those that come from the model file, or the cables that the author drew
std::vector<Node> RootsOf(const Project& project, bool drawn) {
    std::vector<Node> roots;
    std::ranges::copy_if(project.model.roots, std::back_inserter(roots), [&](const Node& node) { return IsDrawn(project, node) == drawn; });
    return roots;
}

ChangeKind KindOfModelChange(const Project& before, const Project& now) {
    if (!HaveSameParts(RootsOf(before, false), RootsOf(now, false))) {
        return ChangeKind::Model;
    }
    if (RootsOf(before, true) != RootsOf(now, true)) {
        return ChangeKind::Cable;
    }
    if (before.model.fixtures != now.model.fixtures) {
        return ChangeKind::Fixtures;
    }
    if (before.model.chosenNames != now.model.chosenNames) {
        return ChangeKind::PartName;
    }
    return before.model.source != now.model.source ? ChangeKind::ModelLink : ChangeKind::Model;
}

struct Field {
    ChangeKind kind;
    void (*copy)(Step& to, const Step& from);
};
/// What the words in the menu tell apart in a step
constexpr std::array kFields{
    Field{ChangeKind::StepTitle, [](Step& to, const Step& from) { to.title = from.title; }},
    Field{ChangeKind::StepText, [](Step& to, const Step& from) { to.text = from.text; }},
    Field{ChangeKind::StepPlace,
          [](Step& to, const Step& from) {
              to.station = from.station;
              to.place = from.place;
              to.after = from.after;
          }},
    Field{ChangeKind::StepMoved, [](Step& to, const Step& from) { to.phase = from.phase; }}, // Into the phase beside it
    Field{ChangeKind::StepParts,
          [](Step& to, const Step& from) {
              to.parts = from.parts;
              to.arrivals = from.arrivals;
          }},
    Field{ChangeKind::StepFasteners, [](Step& to, const Step& from) { to.fasteners = from.fasteners; }},
    Field{ChangeKind::StepTools, [](Step& to, const Step& from) { to.tools = from.tools; }},
    Field{ChangeKind::StepNotes, [](Step& to, const Step& from) { to.notes = from.notes; }},
    Field{ChangeKind::StepMedia, [](Step& to, const Step& from) { to.attachments = from.attachments; }},
    Field{ChangeKind::StepShapes, [](Step& to, const Step& from) { to.shapes = from.shapes; }},
    Field{ChangeKind::StepSight,
          [](Step& to, const Step& from) {
              to.hidden = from.hidden;
              to.seeThrough = from.seeThrough;
          }},
};

ChangeKind KindOfStepChange(const Step& before, const Step& now) {
    for (const auto& field : kFields) {
        Step changed = before;
        field.copy(changed, now);
        if (changed == now) { // Nothing else is different.
            return field.kind;
        }
    }
    return ChangeKind::Step;
}

Change About(ChangeKind kind, const std::vector<Step>& steps, std::size_t position) {
    return {.kind = kind, .step = steps[position].id, .position = position};
}

/// When the same steps are there in the same order
Change DescribeFields(const std::vector<Step>& before, const std::vector<Step>& now) {
    std::vector<std::size_t> changed;
    for (std::size_t i = 0; i < now.size(); ++i) {
        if (before[i] != now[i]) {
            changed.push_back(i);
        }
    }
    if (changed.size() == 1) {
        return About(KindOfStepChange(before[changed[0]], now[changed[0]]), now, changed[0]);
    }
    for (const auto i : changed) { // A part that comes to a step goes from another one.
        const bool isNew = std::ranges::any_of(now[i].parts, [&](const auto& id) { return std::ranges::find(before[i].parts, id) == before[i].parts.end(); });
        if (isNew) {
            return About(ChangeKind::StepParts, now, i);
        }
    }
    return {.kind = ChangeKind::Steps};
}

Change DescribeSteps(const std::vector<Step>& before, const std::vector<Step>& now) {
    const auto first = static_cast<std::size_t>(std::ranges::mismatch(before, now, {}, &Step::id, &Step::id).in1 - before.begin());
    if (now.size() > before.size()) {
        return About(ChangeKind::StepAdded, now, first);
    }
    if (now.size() < before.size()) {
        return About(ChangeKind::StepRemoved, before, first);
    }
    if (first == now.size()) {
        return DescribeFields(before, now);
    }
    std::size_t last = now.size() - 1;
    while (before[last].id == now[last].id) {
        --last;
    }
    const bool wentDown = before[first].id == now[last].id;
    return About(ChangeKind::StepMoved, now, wentDown ? last : first);
}

/// The first ID in `more` that `fewer` does not have. The end when there is none
auto FirstMissing(const std::vector<Phase>& fewer, const std::vector<Phase>& more) {
    return std::ranges::find_if(more, [&fewer](const auto& phase) { return std::ranges::find(fewer, phase.id, &Phase::id) == fewer.end(); });
}

Change AboutPhase(ChangeKind kind, const std::string& phase, const std::vector<Step>& steps) {
    const auto first = std::ranges::find(steps, phase, &Step::phase);
    return {.kind = kind, .step = first == steps.end() ? std::string() : first->id, .phase = phase};
}

Change DescribePhases(const Project& before, const Project& now) {
    const auto& old = before.phases;
    const auto added = FirstMissing(old, now.phases);
    const auto removed = FirstMissing(now.phases, old);
    if (now.phases.size() == old.size() + 1 && removed == old.end()) {
        return AboutPhase(ChangeKind::PhaseAdded, added->id, now.steps);
    }
    if (now.phases.size() + 1 == old.size() && added == now.phases.end()) {
        return AboutPhase(ChangeKind::PhaseRemoved, removed->id, before.steps);
    }
    if (added != now.phases.end() || removed != old.end()) {
        return {.kind = ChangeKind::Phases};
    }
    const auto first = std::ranges::mismatch(old, now.phases, {}, &Phase::id, &Phase::id);
    if (first.in1 != old.end()) {
        std::size_t last = old.size() - 1;
        while (old[last].id == now.phases[last].id) {
            --last;
        }
        const bool wentDown = first.in1->id == now.phases[last].id;
        return AboutPhase(ChangeKind::PhaseMoved, wentDown ? first.in1->id : first.in2->id, now.steps);
    }
    const auto renamed = std::ranges::mismatch(old, now.phases);
    const bool isOnlyOne = std::equal(std::next(renamed.in1), old.end(), std::next(renamed.in2));
    return isOnlyOne ? AboutPhase(ChangeKind::PhaseName, renamed.in2->id, now.steps) : Change{.kind = ChangeKind::Phases};
}

/// All but the model
Change DescribeRest(const Project& before, const Project& now) {
    if (before.stations != now.stations) { // It can also change steps, like the others here.
        return {.kind = ChangeKind::Stations};
    }
    if (before.flexible != now.flexible) {
        return {.kind = ChangeKind::Bending};
    }
    if (before.phases != now.phases) { // Its steps change with it.
        return DescribePhases(before, now);
    }
    if (before.steps != now.steps) {
        return DescribeSteps(before.steps, now.steps);
    }
    if (before.title != now.title) {
        return {.kind = ChangeKind::Title};
    }
    if (before.look != now.look) {
        return {.kind = ChangeKind::Look};
    }
    if (before.checklists != now.checklists || before.shiftChecklists != now.shiftChecklists) {
        return {.kind = ChangeKind::Checklists};
    }
    return {};
}

bool IsTyped(ChangeKind kind) {
    return kind == ChangeKind::Title || kind == ChangeKind::StepTitle || kind == ChangeKind::StepText;
}

} // namespace

Change DescribeChange(const Project& before, const Project& now) {
    return before.model == now.model ? DescribeRest(before, now) : Change{.kind = KindOfModelChange(before, now)};
}

void History::Start(Project& project) {
    project.removedMedia.clear();
    states_.clear();
    states_.push_back(StateOf(project));
    states_.back().model = std::make_shared<const Model>(project.model);
    now_ = 0;
    saved_ = 0;
    isTyping_ = false;
}

History::State History::StateOf(Project& project) {
    // These can be large, and a copy of the rest is enough. So new fields of a project are in the copy without being named here.
    auto model = std::exchange(project.model, {});
    auto media = std::exchange(project.media, {});
    auto removed = std::exchange(project.removedMedia, {});
    State state{.project = project, .model = {}};
    project.model = std::move(model);
    project.media = std::move(media);
    project.removedMedia = std::move(removed);
    state.project.nextStep = 0; // Undo does not give back the number of a step, because its ID stays used.
    return state;
}

bool History::AreSame(const State& a, const State& b) {
    return a.project == b.project && (a.model == b.model || *a.model == *b.model);
}

Change History::Describe(const State& before, const State& now) {
    if (before.model == now.model) {
        return DescribeRest(before.project, now.project);
    }
    Project old = before.project;
    old.model = *before.model;
    Project changed = now.project;
    changed.model = *now.model;
    return DescribeChange(old, changed);
}

bool History::Record(Project& project, bool byAssistant, Clock::time_point now) {
    if (states_.empty()) {
        Start(project);
        return false;
    }
    auto state = StateOf(project);
    const auto& last = states_[now_];
    state.model = project.model == *last.model ? last.model : std::make_shared<const Model>(project.model);
    if (AreSame(state, last)) {
        return false;
    }
    state.change = Describe(last, state);
    state.change.byAssistant = byAssistant;
    state.time = now;
    Add(std::move(state), project);
    return true;
}

void History::Add(State state, Project& project) {
    auto& last = states_[now_];
    const bool goesOn = isTyping_ && !state.change.byAssistant && state.change.kind == last.change.kind && state.change.step == last.change.step &&
                        state.time - last.time < kPause;
    isTyping_ = !state.change.byAssistant && IsTyped(state.change.kind);
    if (goesOn) {
        last = std::move(state);
        if (AreSame(last, states_[now_ - 1])) { // What was typed is deleted again.
            states_.pop_back();
            --now_;
            isTyping_ = false;
        }
        return;
    }
    const bool dropsRedo = now_ + 1 < states_.size();
    states_.erase(states_.begin() + static_cast<std::ptrdiff_t>(now_) + 1, states_.end());
    if (saved_ && *saved_ > now_) {
        saved_.reset(); // Nothing leads there any more.
    }
    states_.push_back(std::move(state));
    ++now_;
    const bool isFull = states_.size() > kMostStates;
    if (isFull) {
        states_.erase(states_.begin());
        --now_;
        saved_ = saved_ && *saved_ > 0 ? std::optional(*saved_ - 1) : std::nullopt;
    }
    if (dropsRedo || isFull) {
        DropFiles(project);
    }
}

void History::DropFiles(Project& project) const {
    std::set<std::string> used;
    for (const auto& state : states_) {
        used.merge(MediaOf(state.project.steps));
    }
    std::erase_if(project.removedMedia, [&used](const auto& file) { return !used.contains(file.first); });
}

std::optional<Change> History::NextUndo() const {
    return now_ > 0 ? std::optional(states_[now_].change) : std::nullopt;
}

std::optional<Change> History::NextRedo() const {
    return now_ + 1 < states_.size() ? std::optional(states_[now_ + 1].change) : std::nullopt;
}

std::optional<Change> History::Undo(Project& project) {
    Record(project);
    const auto change = NextUndo();
    if (change) {
        GoTo(now_ - 1, project);
    }
    return change;
}

std::optional<Change> History::Redo(Project& project) {
    Record(project);
    const auto change = NextRedo();
    if (change) {
        GoTo(now_ + 1, project);
    }
    return change;
}

void History::GoTo(std::size_t state, Project& project) {
    const auto& wanted = states_[state];
    auto model = wanted.model == states_[now_].model ? std::move(project.model) : *wanted.model;
    auto media = std::move(project.media);
    auto removed = std::move(project.removedMedia);
    const int nextStep = project.nextStep;
    project = wanted.project;
    project.model = std::move(model);
    project.media = std::move(media);
    project.removedMedia = std::move(removed);
    project.nextStep = nextStep;
    for (const auto& name : MediaOf(project.steps)) {
        if (auto file = project.removedMedia.extract(name)) {
            project.media.insert(std::move(file));
        }
    }
    project.RemoveUnusedMedia();
    now_ = state;
    isTyping_ = false;
}

bool History::HasChangeOfAssistant() const {
    for (std::size_t i = 1; i <= now_ && i < states_.size(); ++i) {
        if (states_[i].change.byAssistant) {
            return true;
        }
    }
    return false;
}

void History::MarkSaved() {
    saved_ = now_;
    isTyping_ = false;
}

void History::UpdateSource(const ModelSource& before, const ModelSource& now) {
    std::map<const Model*, std::shared_ptr<const Model>> corrected; // So that the states still share them
    for (auto& state : states_) {
        const auto& source = state.model->source;
        if (!source || source->file != before.file) {
            continue;
        }
        auto& model = corrected[state.model.get()];
        if (!model) {
            auto copy = std::make_shared<Model>(*state.model);
            if (copy->source == before) {
                copy->source = now;
            } else {
                copy->source->file = now.file; // Another version of the same file
            }
            model = std::move(copy);
        }
        state.model = model;
    }
}

} // namespace instructor::core
