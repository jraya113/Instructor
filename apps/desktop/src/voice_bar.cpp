#include "voice_bar.hpp"

#include "voice_control.hpp"

#include <QAction>
#include <QLabel>
#include <QMessageBox>

namespace instructor::desktop {

VoiceBar::VoiceBar(shared::VoiceControl& voice, QWidget* parent) : QToolBar(tr("Voice"), parent), voice_(voice) {
    setObjectName(QStringLiteral("voiceBar"));
    listen_ = addAction(tr("&Listen"));
    listen_->setObjectName(QStringLiteral("listen"));
    listen_->setCheckable(true);
    listen_->setShortcut(QKeySequence(Qt::Key_F8));
    listen_->setToolTip(tr("Takes spoken commands. The sound stays on this computer (F8)"));
    status_ = new QLabel(this);
    status_->setTextFormat(Qt::PlainText);
    status_->setContentsMargins(8, 0, 8, 0);
    addWidget(status_);
    connect(listen_, &QAction::triggered, &voice_, &shared::VoiceControl::toggle);
    connect(&voice_, &shared::VoiceControl::stateChanged, this, &VoiceBar::ShowState);
}

void VoiceBar::ShowState() {
    constexpr int kLongest = 80; // Letters. A dictated text can be long.
    listen_->setChecked(voice_.IsListening());
    listen_->setText(voice_.IsDictating() ? tr("Dictating") : voice_.IsListening() ? tr("Listening") : tr("&Listen"));
    const QString all = voice_.Status();
    status_->setText(all.size() > kLongest ? QStringLiteral("...") + all.right(kLongest) : all);
    status_->setToolTip(all.toHtmlEscaped());
}

void VoiceBar::ShowHelp() {
    QString text = tr("Say one of these, then pause for a moment:");
    text += QStringLiteral("\n");
    for (const auto& example : voice::Examples(voice::App::Author)) {
        text += QStringLiteral("\n") + QString::fromStdString(example);
    }
    auto* box = new QMessageBox(QMessageBox::NoIcon, tr("What you can say"), text, QMessageBox::Close, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setModal(false); // It can stay open while the user speaks.
    box->show();
}

} // namespace instructor::desktop
