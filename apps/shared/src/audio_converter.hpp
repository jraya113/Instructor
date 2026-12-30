#pragma once

#include <QAudioDecoder>
#include <QAudioFormat>
#include <QBuffer>
#include <QByteArray>
#include <QObject>
#include <QString>

#include <cstdint>
#include <vector>

namespace instructor::shared {

/// Turns a sound of any format, or the sound of a video, into a WAV file. For one use.
class AudioConverter final : public QObject {
    Q_OBJECT

public:
    explicit AudioConverter(const QByteArray& bytes, QObject* parent = nullptr);
    ~AudioConverter() override;

    /// Either `converted` or `failed` comes later, once.
    void Start();

signals:
    void converted(const QByteArray& wav);
    void failed(const QString& problem);

private:
    void Finish(const QString& problem);

    QBuffer buffer_;
    QAudioDecoder decoder_; // After the buffer, so that it goes first
    QAudioFormat format_;
    std::vector<std::int16_t> samples_;
    bool finished_ = false;
};

} // namespace instructor::shared
