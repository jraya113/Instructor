#include "audio_converter.hpp"

#include "instructor/media/wav.hpp"
#include "samples.hpp"

#include <QAudioBuffer>

namespace instructor::shared {

AudioConverter::AudioConverter(const QByteArray& bytes, QObject* parent) : QObject(parent) {
    buffer_.setData(bytes);
    buffer_.open(QIODevice::ReadOnly);
    connect(&decoder_, &QAudioDecoder::bufferReady, this, [this] {
        const QAudioBuffer part = decoder_.read();
        if (part.isValid()) {
            format_ = part.format();
            AppendSamples(samples_, QByteArrayView(part.constData<char>(), part.byteCount()), format_);
        }
    });
    connect(&decoder_, &QAudioDecoder::finished, this, [this] { Finish({}); });
    connect(&decoder_, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error), this, [this] { Finish(decoder_.errorString()); });
}

AudioConverter::~AudioConverter() {
    decoder_.disconnect(this);
    decoder_.stop();
}

void AudioConverter::Start() {
    decoder_.setSourceDevice(&buffer_);
    decoder_.start();
}

void AudioConverter::Finish(const QString& problem) {
    if (finished_) {
        return;
    }
    finished_ = true;
    if (!problem.isEmpty()) {
        emit failed(tr("The sound cannot be read. %1").arg(problem));
        return;
    }
    const auto file = media::MakeWav(samples_, format_.sampleRate(), format_.channelCount());
    if (file) {
        emit converted(QByteArray::fromStdString(file.value));
    } else {
        emit failed(QString::fromStdString(file.error));
    }
}

} // namespace instructor::shared
