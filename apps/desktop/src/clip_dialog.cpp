#include "clip_dialog.hpp"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVideoWidget>

namespace instructor::desktop {

ClipDialog::ClipDialog(const QByteArray& bytes, const QString& name, bool isVideo, QWidget* parent) : QDialog(parent) {
    setWindowTitle(name);
    auto* rows = new QVBoxLayout(this);
    QVideoWidget* screen = nullptr;
    if (isVideo) {
        screen = new QVideoWidget(this);
        screen->setMinimumSize(640, 360);
        rows->addWidget(screen, 1);
    }
    auto* problem = new QLabel(this);
    problem->setTextFormat(Qt::PlainText);
    problem->setWordWrap(true);
    problem->hide();
    rows->addWidget(problem);
    auto* button = new QPushButton(tr("Stop"), this);
    rows->addWidget(button);

    const auto play = [this, bytes, name, screen, problem] {
        problem->hide();
        player_.Play(bytes, name, screen);
    };
    connect(button, &QPushButton::clicked, this, [this, play] {
        if (player_.IsPlaying()) {
            player_.Stop();
        } else {
            play();
        }
    });
    connect(&player_, &shared::ClipPlayer::playingChanged, this,
            [this, button] { button->setText(player_.IsPlaying() ? tr("Stop") : tr("Play again")); });
    connect(&player_, &shared::ClipPlayer::failed, this, [problem](const QString& reason) {
        problem->setText(reason);
        problem->show();
    });
    play();
}

} // namespace instructor::desktop
