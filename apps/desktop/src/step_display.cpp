#include "step_display.hpp"

#include "instructor/core/step_sight.hpp"
#include "instructor/motion/arrival.hpp"
#include "instructor/motion/tool_places.hpp"
#include "view_widget.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace instructor::desktop {

namespace {

constexpr int kLegTime = 1500; // Milliseconds for one movement, such as the arrival of the parts

} // namespace

StepDisplay::StepDisplay(const core::Project& project, ViewWidget& view, QObject* parent) : QObject(parent), project_(project), view_(view) {
    arriving_.setStartValue(0.0);
    arriving_.setEndValue(1.0);
    connect(&arriving_, &QVariantAnimation::valueChanged, this, [this](const QVariant& progress) {
        ShowProgress(progress.toDouble());
        view_.Redraw();
    });
}

void StepDisplay::Show(std::optional<std::size_t> step) {
    const auto missing = step ? project_.PartsStillMissing(*step) : std::set<std::string>();
    const auto sight = step ? core::SightIn(project_, *step) : core::StepSight();
    auto& view = view_.View();
    for (const auto* part : PartsOf(project_.model)) {
        view.SetHidden(part->id, hidden_.contains(part->id) || missing.contains(part->id) || sight.hidden.contains(part->id));
    }
    view.SetSeeThrough(sight.seeThrough);
    ShowTools(step);
    changes_.reset();
    if (step) {
        changes_.emplace(project_, *step);
    }
    ShowProgress(progress_);
}

void StepDisplay::Play(std::size_t step) {
    arriving_.stop();
    Show(step); // It may have been edited since.
    sides_ = motion::SidesOfArrival(project_, step);
    // The animation reports only changes, so the first time it would not report its start.
    ShowProgress(0.0);
    view_.Redraw();
    view_.Points().Show({}, 0.0); // They belong to the shape that the author edits.
    arriving_.setDuration(kLegTime * std::max(1, changes_->Legs()));
    arriving_.start();
}

void StepDisplay::Finish() {
    arriving_.stop();
    progress_ = 1.0;
}

void StepDisplay::Forget() {
    Finish();
    hidden_.clear();
    ForgetTools();
}

void StepDisplay::ShowProgress(double progress) {
    progress_ = progress;
    auto& view = view_.View();
    if (changes_) {
        view.SetArrival(sides_, changes_->ArrivalAt(progress));
        view.SetShapes(changes_->ShapesAt(progress));
    } else { // The whole model, as it was designed
        view.SetArrival({}, 1.0);
        view.SetShapes({});
    }
}

std::map<std::string, flexible::BentShape> StepDisplay::ShapesAtEnd() const {
    return changes_ ? changes_->ShapesAt(1.0) : std::map<std::string, flexible::BentShape>();
}

std::set<std::string> StepDisplay::Moving() const {
    return changes_ ? changes_->Moving() : std::set<std::string>();
}

void StepDisplay::ShowShapesBefore() {
    std::map<std::string, flexible::BentShape> before;
    if (changes_) {
        before = changes_->ShapesAt(0.0);
        std::erase_if(before, [this](const auto& entry) { return !changes_->Changes(entry.first); });
    }
    view_.View().SetPale(before);
}

void StepDisplay::ShowTools(std::optional<std::size_t> step) {
    core::Step shown;
    if (step && *step < project_.steps.size()) {
        const auto& now = project_.steps[*step];
        // Only what decides about the tools, so that typing a text does not make them again
        shown.id = now.id;
        shown.parts = now.parts;
        shown.tools = now.tools;
        shown.arrivals = now.arrivals;
    }
    if (toolsOf_ == shown) {
        return;
    }
    std::vector<viewer::ModelView::Tool> tools;
    if (!shown.tools.empty()) {
        for (auto& tool : motion::ToolsAtWork(project_, *step)) {
            tools.push_back({std::move(tool.model), std::move(tool.part), tool.side});
        }
    }
    view_.View().SetTools(tools);
    toolsOf_ = std::move(shown);
}

} // namespace instructor::desktop
