// How AI programs reach the window, and what they change in it

#include "main_window.hpp"

#include "assistant_connection.hpp"
#include "assistant_dialog.hpp"
#include "assistant_tools.hpp"
#include "instructor/assistant/connection_file.hpp"
#include "step_editor.hpp"

#include <QApplication>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>

#include <algorithm>
#include <utility>

namespace instructor::desktop {

namespace {

std::set<std::string> MediaOf(const std::vector<core::Step>& steps) {
    std::set<std::string> names;
    for (const auto& step : steps) {
        for (const auto& attachment : step.attachments) {
            names.insert(attachment.media);
        }
        for (const auto& tool : step.tools) {
            names.insert(tool.picture);
        }
    }
    return names;
}

} // namespace

void MainWindow::MakeAssistant() {
    assistant_ = new AssistantConnection([this] { return WhyBusy(); }, assistant::ConnectionFile(), this);
    assistant_->SetLookOnly(AssistantOnlyLooks());
    assistant_->SetTools(MakeAssistantTools(*this, *assistant_));

    auto* badge = new QLabel(tr("AI connection on"), this);
    badge->setObjectName(QStringLiteral("assistantBadge"));
    badge->hide();
    statusBar()->addPermanentWidget(badge);
    connect(assistant_, &AssistantConnection::stateChanged, badge, [this, badge] { badge->setVisible(assistant_->IsRunning()); });

    auto* connectOne = menuBar()->addMenu(tr("&AI"))->addAction(tr("&Connect an AI program..."), this, [this] {
        if (!assistantDialog_) {
            assistantDialog_ = new AssistantDialog(*assistant_, this);
            connect(assistantDialog_, &AssistantDialog::takeBackWanted, this, [this] {
                const QString problem = TakeBackAssistant();
                statusBar()->showMessage(problem.isEmpty() ? tr("The last change is taken back.") : problem);
            });
        }
        assistantDialog_->show();
        assistantDialog_->raise();
        assistantDialog_->activateWindow();
    });
    connectOne->setObjectName(QStringLiteral("connectAssistant"));
}

QString MainWindow::StartAssistant() {
    return assistant_->Start();
}

void MainWindow::StartAssistantIfWanted() {
    if (StartsWithAssistant()) {
        if (const QString problem = StartAssistant(); !problem.isEmpty()) {
            statusBar()->showMessage(problem);
        }
    }
}

std::string MainWindow::WhyBusy() const {
    if (reading_.isRunning()) {
        return "Author is still opening a file. Try again in a moment.";
    }
    const auto* open = QApplication::activeModalWidget();
    if (open && open->objectName() != kWarningsName) { // That one only tells something.
        return "A window is open in Author: \"" + open->windowTitle().toStdString() + "\". Ask the person to finish there first.";
    }
    return {};
}

void MainWindow::ShowChangedSteps(std::size_t position) {
    arriving_.stop();
    steps_->SetProject(&project_);
    if (position < project_.steps.size()) {
        steps_->GoTo(position);
    }
    ShowFileState(); // It has the title.
    emit steps_->edited();
}

core::Result<std::size_t> MainWindow::ChangeSteps(const std::function<core::Result<std::size_t>(core::Project&)>& change) {
    AssistantChange undo{project_.title, project_.steps, {}, {}, {}, project_.model.fixtures, project_.phases, {}};
    auto first = change(project_);
    if (!first) {
        project_.RemoveUnusedMedia();
        return first;
    }
    const auto used = MediaOf(project_.steps);
    for (const auto& name : MediaOf(undo.steps)) {
        if (const auto file = project_.media.find(name); file != project_.media.end() && !used.contains(name)) {
            undo.media.insert(*file);
        }
    }
    project_.RemoveUnusedMedia();
    undo.titleAfter = project_.title;
    undo.stepsAfter = project_.steps;
    undo.phasesAfter = project_.phases;
    assistantChanges_.push_back(std::move(undo));
    ShowChangedSteps(first.value);
    return first;
}

QString MainWindow::TakeBackAssistant() {
    if (assistantChanges_.empty()) {
        return tr("There is no change to take back.");
    }
    auto& last = assistantChanges_.back();
    if (last.stepsAfter != project_.steps || last.titleAfter != project_.title || last.fixtures != project_.model.fixtures ||
        last.phasesAfter != project_.phases) {
        return tr("The steps were changed by hand since, so this change can no longer be taken back.");
    }
    const auto same = std::ranges::mismatch(last.steps, project_.steps).in1 - last.steps.begin();
    project_.title = std::move(last.title);
    project_.steps = std::move(last.steps);
    project_.phases = std::move(last.phases);
    project_.media.merge(last.media);
    project_.RemoveUnusedMedia();
    assistantChanges_.pop_back();
    ShowChangedSteps(std::min(static_cast<std::size_t>(same), project_.steps.empty() ? 0 : project_.steps.size() - 1));
    return {};
}

void MainWindow::ShowStep(std::size_t position) {
    steps_->GoTo(position);
    PlayStep();
}

} // namespace instructor::desktop
