#include "voice_input.hpp"

namespace instructor::tablet {

using voice::Action;

namespace {

constexpr double kTurn = 0.15;
constexpr double kZoom = 1.3;

} // namespace

VoiceInput::VoiceInput(QObject* parent) : shared::VoiceControl(shared::MakeRecognizer(voice::App::Operator), parent) {
    connect(this, &shared::VoiceControl::commanded, this, &VoiceInput::Obey);
}

QStringList VoiceInput::Examples() const {
    QStringList all;
    for (const auto& example : voice::Examples(voice::App::Operator)) {
        all << QString::fromStdString(example);
    }
    return all;
}

void VoiceInput::Obey(const voice::Command& command) {
    if (onlyStop_ && command.action != Action::Stop) {
        return;
    }
    switch (command.action) {
    case Action::NextStep: emit nextWanted(); break;
    case Action::PreviousStep: emit previousWanted(); break;
    case Action::FirstStep: emit stepWanted(1); break;
    case Action::LastStep: emit stepWanted(0); break;
    case Action::GoToStep: emit stepWanted(command.number); break;
    case Action::PlayStep: emit playWanted(); break;
    case Action::Stop: emit stopWanted(); break;
    case Action::WholeModel: emit fitWanted(); break;
    case Action::ZoomIn: emit zoomWanted(kZoom); break;
    case Action::ZoomOut: emit zoomWanted(1.0 / kZoom); break;
    case Action::TurnLeft: emit turnWanted(-kTurn, 0.0); break;
    case Action::TurnRight: emit turnWanted(kTurn, 0.0); break;
    case Action::TurnUp: emit turnWanted(0.0, -kTurn); break;
    case Action::TurnDown: emit turnWanted(0.0, kTurn); break;
    case Action::ShowTools: emit panelWanted(QStringLiteral("tools")); break;
    case Action::ShowInstruction: emit panelWanted(QStringLiteral("instruction")); break;
    case Action::ShowDrawing: emit panelWanted(QStringLiteral("drawing")); break;
    case Action::ClosePanel: emit panelWanted({}); break;
    case Action::CheckDone: emit checkDone(); break;
    case Action::Help: emit helpWanted(); break;
    default: SetStatus(tr("This command works only in the app for authors.")); break;
    }
}

} // namespace instructor::tablet
