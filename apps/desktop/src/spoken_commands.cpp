// What the window does with spoken commands

#include "main_window.hpp"

#include "step_display.hpp"
#include "step_editor.hpp"
#include "view_widget.hpp"
#include "voice_bar.hpp"

#include <QAction>

namespace instructor::desktop {

using voice::Action;

namespace {

constexpr double kTurn = 0.15; // Shares of the height of the view, which is a turn of about 30 degrees
constexpr double kZoom = 1.3;

bool NeedsStep(Action action) {
    switch (action) {
    case Action::SetTitle:
    case Action::AddTool:
    case Action::AddInfo:
    case Action::AddCaution:
    case Action::AddWarning:
    case Action::AddCheck:
    case Action::Write:
    case Action::StartDictation:
    case Action::PlayStep: return true;
    default: return false;
    }
}

} // namespace

QString MainWindow::Obey(const voice::Command& command) {
    if (!steps_->isEnabled()) {
        return tr("Open a model or a project first.");
    }
    if (NeedsStep(command.action) && !steps_->CurrentStep()) {
        return tr("Add a step first.");
    }
    if (ObeyInView(command.action) || ObeyInSteps(command)) {
        return {};
    }
    const auto text = QString::fromStdString(command.text);
    switch (command.action) {
    case Action::AddStep: steps_->AddStep(text); return {};
    case Action::SetTitle: steps_->SetTitle(text); return {};
    case Action::AddTool: steps_->AddTool({command.text, command.setting, 1, {}}); return {};
    case Action::AddInfo: steps_->AddNote({core::NoteKind::Info, command.text}); return {};
    case Action::AddCaution: steps_->AddNote({core::NoteKind::Caution, command.text}); return {};
    case Action::AddWarning: steps_->AddNote({core::NoteKind::Warning, command.text}); return {};
    case Action::AddCheck: steps_->AddNote({core::NoteKind::Check, command.text}); return {};
    case Action::Write: steps_->Write(text); return {};
    case Action::StartDictation: return tr("Say the text. \"Stop dictation\" ends it.");
    case Action::StopDictation: return tr("The dictation has ended.");
    case Action::Save: save_->isEnabled() ? save_->trigger() : saveAs_->trigger(); return {};
    case Action::Help: voiceBar_->ShowHelp(); return {};
    default: return tr("This command works only in the app for operators.");
    }
}

bool MainWindow::ObeyInSteps(const voice::Command& command) {
    const auto count = project_.steps.size();
    const auto current = steps_->CurrentStep();
    switch (command.action) {
    case Action::NextStep: steps_->GoTo(current ? *current + 1 : 0); return true;
    case Action::PreviousStep:
        if (current && *current > 0) {
            steps_->GoTo(*current - 1);
        }
        return true;
    case Action::FirstStep: steps_->GoTo(0); return true;
    case Action::LastStep:
        if (count > 0) {
            steps_->GoTo(count - 1);
        }
        return true;
    case Action::GoToStep: steps_->GoTo(static_cast<std::size_t>(command.number) - 1); return true; // From 1
    case Action::PlayStep: PlayStep(); return true;
    case Action::Stop:
        display_->Stop();
        UpdateShownParts();
        return true;
    default: return false;
    }
}

bool MainWindow::ObeyInView(Action action) {
    auto& view = view_->View();
    switch (action) {
    case Action::WholeModel: view.Fit(); break;
    case Action::ZoomIn: view.Zoom(kZoom); break;
    case Action::ZoomOut: view.Zoom(1.0 / kZoom); break;
    case Action::TurnLeft: view.Turn(-kTurn, 0.0); break;
    case Action::TurnRight: view.Turn(kTurn, 0.0); break;
    case Action::TurnUp: view.Turn(0.0, -kTurn); break;
    case Action::TurnDown: view.Turn(0.0, kTurn); break;
    default: return false;
    }
    view_->Redraw();
    return true;
}

} // namespace instructor::desktop
