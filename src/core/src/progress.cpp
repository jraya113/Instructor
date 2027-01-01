#include "instructor/core/progress.hpp"

#include <algorithm>
#include <utility>

namespace instructor::core {

Progress::Progress(std::shared_ptr<const Project> project) : project_(std::move(project)) {
    ChoosePlace({}, {});
}

void Progress::ChoosePlace(std::string_view station, std::string_view place) {
    if (!project_) {
        return;
    }
    own_ = project_->StepsAt(station, place);
    if (Number() == 0) {
        GoToFirst();
    }
}

void Progress::GoToFirst() {
    position_ = own_.empty() ? project_->steps.size() : own_.front();
}

void Progress::GoTo(std::size_t position) {
    if (!project_ || position >= project_->steps.size()) {
        return;
    }
    if (position > position_) {
        FinishStep();
    }
    position_ = position;
}

void Progress::StartAt(std::size_t position) {
    if (!project_ || position >= project_->steps.size()) {
        return;
    }
    position_ = position;
    for (std::size_t i = 0; i < position; ++i) {
        doneSteps_.insert(i);
    }
}

void Progress::StartNextUnit() {
    if (project_) {
        doneSteps_.clear();
        doneChecks_.clear();
        GoToFirst();
    }
}

void Progress::FinishStep() {
    if (Current() && !IsHeld()) {
        doneSteps_.insert(position_);
    }
}

void Progress::ConfirmOthers() {
    const auto others = WaitsFor();
    doneSteps_.insert(others.begin(), others.end());
}

bool Progress::Toggle(std::size_t note) {
    const auto* step = Current();
    if (!step || note >= step->notes.size() || step->notes[note].kind != NoteKind::Check || AsksForMore(step->notes[note])) {
        return false;
    }
    auto& done = doneChecks_[position_];
    if (done.erase(note) == 0) {
        done.insert(note);
    }
    return true;
}

bool Progress::TickNext() {
    const auto* step = Current();
    const auto done = DoneChecks();
    for (std::size_t i = 0; step && i < step->notes.size(); ++i) {
        const auto& note = step->notes[i];
        if (note.kind == NoteKind::Check && !AsksForMore(note) && !done.contains(i)) {
            return Toggle(i);
        }
    }
    return false;
}

void Progress::SetAnswered(std::size_t note, bool isAnswered) {
    const auto* step = Current();
    if (!step || note >= step->notes.size() || !AsksForMore(step->notes[note])) {
        return;
    }
    if (isAnswered) {
        doneChecks_[position_].insert(note);
    } else {
        doneChecks_[position_].erase(note);
    }
}

const Step* Progress::Current() const {
    return project_ && position_ < project_->steps.size() ? &project_->steps[position_] : nullptr;
}

std::size_t Progress::Number() const {
    const auto found = std::ranges::find(own_, position_);
    return found == own_.end() ? 0 : static_cast<std::size_t>(found - own_.begin()) + 1;
}

std::vector<std::size_t> Progress::NotDone() const {
    auto open = own_;
    std::erase_if(open, [this](std::size_t position) { return IsDone(position); });
    return open;
}

std::vector<std::size_t> Progress::WaitsFor() const {
    auto others = Current() ? project_->StepsBefore(position_) : std::vector<std::size_t>();
    std::erase_if(others, [this](std::size_t position) { return IsDone(position); });
    return others;
}

std::set<std::size_t> Progress::DoneChecks() const {
    const auto done = doneChecks_.find(position_);
    return done == doneChecks_.end() ? std::set<std::size_t>() : done->second;
}

std::size_t Progress::OpenChecks() const {
    const auto* step = Current();
    const auto all = step ? std::ranges::count(step->notes, NoteKind::Check, &Note::kind) : 0;
    return static_cast<std::size_t>(all) - DoneChecks().size();
}

} // namespace instructor::core
