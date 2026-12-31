// What the 3D view of the main window shows of a step: its parts, tools and movement.

#include "main_window.hpp"

#include "instructor/core/step_sight.hpp"
#include "instructor/motion/arrival.hpp"
#include "instructor/motion/tool_places.hpp"
#include "step_editor.hpp"
#include "view_widget.hpp"

#include <algorithm>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kLegTime = 1500; // Milliseconds for one movement, such as the arrival of the parts

} // namespace

void MainWindow::PlayStep() {
    const auto step = steps_->CurrentStep();
    if (!step) {
        return;
    }
    if (!followSteps_->isChecked()) {
        followSteps_->trigger(); // Parts of later steps would be in the way.
    }
    arriving_.stop();
    ShowPartsOf(step); // The step may have been edited since.
    sides_ = motion::SidesOfArrival(project_, *step);
    // The animation reports only changes, so the first time it would not report its start.
    ShowProgress(0.0);
    view_->Redraw();
    view_->Points().Show({}, 0.0); // They belong to the shape that the author edits.
    arriving_.setDuration(kLegTime * std::max(1, changes_->Legs()));
    arriving_.start();
}

void MainWindow::ShowProgress(double progress) {
    progress_ = progress;
    auto& view = view_->View();
    if (changes_) {
        view.SetArrival(sides_, changes_->ArrivalAt(progress));
        view.SetShapes(changes_->ShapesAt(progress));
    } else { // The whole model, as it was designed
        view.SetArrival({}, 1.0);
        view.SetShapes({});
    }
}

void MainWindow::ShowPartsOf(std::optional<std::size_t> step) {
    const auto missing = step ? project_.PartsStillMissing(*step) : std::set<std::string>();
    const auto sight = step ? core::SightIn(project_, *step) : core::StepSight();
    for (const auto* part : PartsOf(project_.model)) {
        view_->View().SetHidden(part->id, hidden_.contains(part->id) || missing.contains(part->id) || sight.hidden.contains(part->id));
    }
    view_->View().SetSeeThrough(sight.seeThrough);
    ShowToolsOf(step);
    changes_.reset();
    if (step) {
        changes_.emplace(project_, *step);
    }
    ShowProgress(progress_);
}

void MainWindow::ShowToolsOf(std::optional<std::size_t> step) {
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
    view_->View().SetTools(tools);
    toolsOf_ = std::move(shown);
}

} // namespace instructor::desktop
