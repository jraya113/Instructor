#pragma once

#include <QToolBar>

class QLabel;

namespace instructor::shared {
class VoiceControl;
}

namespace instructor::desktop {

/// Switches the microphone on and off, and shows what was heard.
class VoiceBar final : public QToolBar {
    Q_OBJECT

public:
    VoiceBar(shared::VoiceControl& voice, QWidget* parent);

    /// Shows all that can be said.
    void ShowHelp();

private:
    void ShowState();

    shared::VoiceControl& voice_;
    QAction* listen_ = nullptr;
    QLabel* status_ = nullptr;
};

} // namespace instructor::desktop
