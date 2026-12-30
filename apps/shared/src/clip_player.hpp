#pragma once

#include <QBuffer>
#include <QByteArray>
#include <QObject>
#include <QString>

class QAudioOutput;
class QMediaPlayer;

namespace instructor::shared {

/// Plays one video clip or sound at a time, from memory.
class ClipPlayer final : public QObject {
    Q_OBJECT

public:
    explicit ClipPlayer(QObject* parent = nullptr) : QObject(parent) {}
    ~ClipPlayer() override;

    /// The name helps to tell the format. `screen` shows the video: a QVideoWidget or a VideoOutput of Qt Quick.
    void Play(const QByteArray& bytes, const QString& name, QObject* screen = nullptr);
    void Stop();
    [[nodiscard]] bool IsPlaying() const { return playing_; }

signals:
    void playingChanged();
    void failed(const QString& problem);

private:
    void SetPlaying(bool playing);

    QMediaPlayer* player_ = nullptr; // Made at the first use, because that loads the whole media library
    QAudioOutput* sound_ = nullptr;
    QByteArray bytes_;
    QBuffer buffer_;
    bool playing_ = false;
};

} // namespace instructor::shared
