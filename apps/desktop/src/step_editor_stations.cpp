// The part of the step editor that divides the work between stations and people.

#include "station_dialog.hpp"
#include "step_editor.hpp"

#include <QComboBox>
#include <QListWidget>
#include <QMenu>
#include <QSignalBlocker>
#include <QToolButton>

#include <algorithm>

namespace instructor::desktop {

QString StepEditor::LabelOf(std::size_t position) const {
    const auto& step = project_->steps[position];
    const QString title = step.title.empty() ? tr("Without a title") : QString::fromStdString(step.title);
    const auto where = QString::fromStdString(project_->WhereOf(step));
    const auto label = QStringLiteral("%1. %2").arg(position + 1).arg(title);
    return where.isEmpty() ? label : QStringLiteral("%1  [%2]").arg(label, where);
}

void StepEditor::NameSteps() {
    for (int i = 0; i < steps_->count(); ++i) {
        steps_->item(i)->setText(LabelOf(static_cast<std::size_t>(i)));
    }
}

void StepEditor::ShowPlaces() {
    const QSignalBlocker quiet(where_);
    const auto* step = Current();
    where_->clear();
    where_->addItem(tr("Everyone"), QStringList{{}, {}});
    if (project_) {
        for (const auto& station : project_->stations) {
            const auto id = QString::fromStdString(station.id);
            const auto name = QString::fromStdString(station.name);
            where_->addItem(name, QStringList{id, {}});
            for (const auto& place : station.places) {
                where_->addItem(QStringLiteral("%1, %2").arg(name, QString::fromStdString(place.name)), QStringList{id, QString::fromStdString(place.id)});
            }
        }
    }
    if (step) {
        where_->setCurrentIndex(where_->findData(QStringList{QString::fromStdString(step->station), QString::fromStdString(step->place)}));
    }
    const bool isDivided = project_ && !project_->stations.empty();
    where_->setEnabled(step && isDivided);
    after_->setEnabled(step && isDivided && project_->steps.size() > 1);
    const auto count = step ? project_->StepsBefore(*CurrentStep()).size() : 0;
    after_->setText(count == 0 ? tr("Waits for no other step") : count == 1 ? tr("Waits for 1 step") : tr("Waits for %1 steps").arg(count));
}

void StepEditor::ChoosePlace() {
    auto* step = Current();
    const auto ids = where_->currentData().toStringList();
    if (!step || ids.size() != 2) {
        return;
    }
    step->station = ids[0].toStdString();
    step->place = ids[1].toStdString();
    NameSteps();
    emit edited();
}

void StepEditor::FillAfterMenu() {
    auto* menu = after_->menu();
    menu->clear();
    const auto position = CurrentStep();
    if (!position) {
        return;
    }
    for (std::size_t i = 0; i < *position; ++i) { // Only earlier ones, so that no two steps can wait for each other
        const auto& id = project_->steps[i].id;
        auto* action = menu->addAction(LabelOf(i));
        action->setCheckable(true);
        action->setChecked(std::ranges::find(Current()->after, id) != Current()->after.end());
        connect(action, &QAction::toggled, this, [this, id](bool waits) { SetWaitsFor(id, waits); });
    }
    if (menu->isEmpty()) {
        menu->addAction(tr("There is no earlier step."))->setEnabled(false);
    }
}

void StepEditor::SetWaitsFor(const std::string& id, bool waits) {
    if (auto* step = Current()) {
        std::erase(step->after, id);
        if (waits) {
            step->after.push_back(id);
        }
        ShowPlaces();
        emit edited();
    }
}

void StepEditor::DropLaterWaits() {
    std::set<std::string> earlier;
    for (auto& step : project_->steps) {
        std::erase_if(step.after, [&earlier](const auto& id) { return !earlier.contains(id); });
        earlier.insert(step.id);
    }
}

void StepEditor::SetStations(std::vector<core::Station> stations) {
    if (!project_ || project_->stations == stations) {
        return;
    }
    project_->SetStations(std::move(stations));
    if (project_->stations.empty()) {
        for (auto& step : project_->steps) {
            step.after.clear(); // Nobody else works on it.
        }
    }
    NameSteps();
    ShowPlaces();
    emit edited();
}

void StepEditor::EditStations() {
    if (!project_) {
        return;
    }
    StationDialog dialog(project_->stations, this);
    if (dialog.exec() == QDialog::Accepted) {
        SetStations(dialog.Stations());
    }
}

} // namespace instructor::desktop
