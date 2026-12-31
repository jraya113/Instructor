// The list of the steps with its phases: which row is what, and how steps and phases move.

#include "step_editor.hpp"

#include <QFont>
#include <QListWidget>
#include <QPalette>
#include <QSignalBlocker>

#include <algorithm>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kStepRole = Qt::UserRole;      // The ID of the step in this row
constexpr int kPhaseRole = Qt::UserRole + 1; // The ID of the phase, in the row with its name

} // namespace

std::optional<std::string> StepEditor::PhaseIn(int row) const {
    const auto* item = steps_->item(row);
    const auto id = item ? item->data(kPhaseRole).toString() : QString();
    return id.isEmpty() ? std::nullopt : std::optional(id.toStdString());
}

std::optional<std::string> StepEditor::SelectedPhase() const {
    return PhaseIn(steps_->currentRow());
}

std::size_t StepEditor::StepsAbove(int row) const {
    std::size_t steps = 0;
    for (int i = 0; i < row; ++i) {
        steps += PhaseIn(i) ? 0 : 1;
    }
    return steps;
}

int StepEditor::RowOf(std::size_t step) const {
    const auto& all = project_->steps;
    const auto phase = std::ranges::find(project_->phases, all.at(step).phase, &core::Phase::id);
    const auto names = phase == project_->phases.end() ? 0 : phase - project_->phases.begin() + 1; // Also those of empty phases
    return static_cast<int>(step) + static_cast<int>(names);
}

void StepEditor::AddRows() {
    const auto addSteps = [this](const std::string& phase) {
        for (std::size_t i = 0; i < project_->steps.size(); ++i) {
            if (project_->steps[i].phase == phase) {
                auto* item = new QListWidgetItem(LabelOf(i), steps_);
                item->setData(kStepRole, QString::fromStdString(project_->steps[i].id));
            }
        }
    };
    if (!project_) {
        return;
    }
    addSteps({});
    for (const auto& phase : project_->phases) {
        auto* item = new QListWidgetItem(QString::fromStdString(phase.name), steps_);
        item->setData(kPhaseRole, QString::fromStdString(phase.id));
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        item->setBackground(palette().alternateBase());
        QFont font = steps_->font();
        font.setBold(true);
        item->setFont(font);
        addSteps(phase.id);
    }
}

void StepEditor::SelectPhase(const std::string& id) {
    {
        const QSignalBlocker quiet(steps_);
        steps_->clear();
        AddRows();
        for (int row = 0; row < steps_->count(); ++row) {
            if (PhaseIn(row) == id) {
                steps_->setCurrentRow(row);
            }
        }
    }
    ShowCurrent();
    emit currentStepChanged();
}

void StepEditor::AddPhase() {
    if (!project_) {
        return;
    }
    const auto step = CurrentStep();
    const auto selected = PhaseIn(steps_->currentRow());
    const auto id = project_->StartPhase(step.value_or(project_->steps.size()), tr("Phase %1").arg(project_->phases.size() + 1).toStdString());
    if (selected) { // The new one is at the end. It belongs behind the selected one.
        auto phases = project_->phases;
        const auto at = std::ranges::find(phases, *selected, &core::Phase::id);
        std::rotate(at + 1, phases.end() - 1, phases.end());
        project_->SetPhases(std::move(phases));
    }
    SelectPhase(id);
    emit edited();
    steps_->editItem(steps_->currentItem());
}

void StepEditor::PhaseNamed(const QListWidgetItem& item) {
    const auto id = PhaseIn(steps_->row(&item));
    if (!id || !project_) {
        return;
    }
    const auto phase = std::ranges::find(project_->phases, *id, &core::Phase::id);
    const auto name = item.text().trimmed().toStdString();
    if (phase == project_->phases.end() || phase->name == name) {
        return;
    }
    if (name.empty()) { // A phase without a name could not be seen.
        steps_->item(steps_->row(&item))->setText(QString::fromStdString(phase->name));
        return;
    }
    phase->name = name;
    emit edited();
}

void StepEditor::RemoveStep() {
    const int row = steps_->currentRow();
    if (const auto position = CurrentStep()) {
        project_->RemoveStep(*position);
        project_->RemoveUnusedMedia();
        FillSteps(static_cast<int>(*position));
        emit edited();
    } else if (const auto phase = PhaseIn(row)) {
        const int step = static_cast<int>(StepsAbove(row));
        auto phases = project_->phases;
        std::erase_if(phases, [&phase](const auto& each) { return each.id == *phase; });
        project_->SetPhases(std::move(phases));
        FillSteps(step);
        emit edited();
    }
}

void StepEditor::MoveStep(int by) {
    const int row = steps_->currentRow();
    if (const auto phase = PhaseIn(row)) {
        MovePhase(*phase, by);
        return;
    }
    const auto step = CurrentStep();
    if (!step || row + by < 0 || row + by >= steps_->count()) {
        return;
    }
    std::size_t to = by < 0 ? *step - 1 : *step + 1;
    if (const auto passed = PhaseIn(row + by)) { // Only into the phase beside it. It stays between the same steps.
        const auto at = std::ranges::find(project_->phases, *passed, &core::Phase::id);
        const auto joins = by > 0 ? *passed : at == project_->phases.begin() ? std::string() : (at - 1)->id;
        to = project_->MoveStep(*step, *step, joins);
    } else {
        project_->MoveStep(*step, to);
    }
    DropLaterWaits();
    FillSteps(static_cast<int>(to));
    emit edited();
}

void StepEditor::MovePhase(const std::string& id, int by) {
    auto phases = project_->phases;
    const auto from = std::ranges::find(phases, id, &core::Phase::id) - phases.begin();
    const auto to = from + by;
    if (to < 0 || to >= std::ssize(phases)) {
        return;
    }
    std::swap(phases[static_cast<std::size_t>(from)], phases[static_cast<std::size_t>(to)]);
    project_->SetPhases(std::move(phases));
    DropLaterWaits();
    SelectPhase(id);
    emit edited();
}

void StepEditor::RowDragged(int from, int to) {
    if (!project_ || from == to) {
        return;
    }
    if (const auto phase = PhaseIn(to)) {
        std::vector<core::Phase> phases;
        for (int row = 0; row < steps_->count(); ++row) {
            if (const auto id = PhaseIn(row)) {
                phases.push_back(*std::ranges::find(project_->phases, *id, &core::Phase::id));
            }
        }
        const bool isMoved = phases != project_->phases;
        if (isMoved) {
            project_->SetPhases(std::move(phases));
            DropLaterWaits();
            emit edited();
        }
        // Only its name was dragged, and its steps have to follow. The list must not change while it still moves the row.
        QMetaObject::invokeMethod(this, [this, id = *phase] { SelectPhase(id); }, Qt::QueuedConnection);
        return;
    }
    const auto id = steps_->item(to)->data(kStepRole).toString().toStdString();
    const auto step = std::ranges::find(project_->steps, id, &core::Step::id);
    std::string phase; // That of the name above it
    for (int row = to; row >= 0 && phase.empty(); --row) {
        phase = PhaseIn(row).value_or(std::string());
    }
    project_->MoveStep(static_cast<std::size_t>(step - project_->steps.begin()), StepsAbove(to), phase);
    DropLaterWaits();
    NameSteps();
    ShowCurrent();
    emit currentStepChanged();
    emit edited();
}

} // namespace instructor::desktop
