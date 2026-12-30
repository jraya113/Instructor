#include "clip_player.hpp"

#include <QAudioOutput>
#include <QMediaPlayer>
#include <QUrl>

namespace instructor::shared {

ClipPlayer::~ClipPlayer() {
    if (player_) { // It must let go of the buffer first.
        player_->disconnect(this);
        delete player_;
    }
}

void ClipPlayer::Play(const QByteArray& bytes, const QString& name, QObject* screen) {
    if (!player_) {
        player_ = new QMediaPlayer(this);
        sound_ = new QAudioOutput(this);
        player_->setAudioOutput(sound_);
        connect(player_, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
            SetPlaying(state == QMediaPlayer::PlayingState);
        });
        connect(player_, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error error, const QString& reason) {
            if (error != QMediaPlayer::NoError) {
                SetPlaying(false);
                emit failed(tr("This clip cannot be played. %1").arg(reason));
            }
        });
    }
    Stop();
    bytes_ = bytes;
    buffer_.setData(bytes_);
    buffer_.open(QIODevice::ReadOnly);
    player_->setVideoOutput(screen);
    player_->setSourceDevice(&buffer_, QUrl(name));
    player_->play();
}

void ClipPlayer::Stop() {
    if (!player_) {
        return;
    }
    player_->stop();
    player_->setSourceDevice(nullptr);
    buffer_.close();
}

void ClipPlayer::SetPlaying(bool playing) {
    if (playing_ != playing) {
        playing_ = playing;
        emit playingChanged();
    }
}

} // namespace instructor::shared
