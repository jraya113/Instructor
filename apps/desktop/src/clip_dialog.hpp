#pragma once

#include "clip_player.hpp"

#include <QDialog>

namespace instructor::desktop {

/// Plays one video clip or sound.
class ClipDialog final : public QDialog {
    Q_OBJECT

public:
    ClipDialog(const QByteArray& bytes, const QString& name, bool isVideo, QWidget* parent = nullptr);

private:
    shared::ClipPlayer player_;
};

} // namespace instructor::desktop
