#include "audio_recorder.hpp"

#include "instructor/media/wav.hpp"
#include "samples.hpp"

#include <QAudioDevice>
#include <QAudioSource>
#include <QIODevice>
#include <QMediaDevices>

#include <algorithm>

namespace instructor::shared {

AudioRecorder::AudioRecorder(QObject* parent) : QObject(parent) {}

AudioRecorder::~AudioRecorder() = default;

QString AudioRecorder::Start() {
    const QAudioDevice microphone = QMediaDevices::defaultAudioInput();
    if (microphone.isNull()) {
        return tr("No microphone was found.");
    }
    format_.setSampleRate(48000);
    format_.setChannelCount(1);
    format_.setSampleFormat(QAudioFormat::Int16);
    if (!microphone.isFormatSupported(format_)) {
        format_ = microphone.preferredFormat();
    }
    samples_.clear();
    source_ = std::make_unique<QAudioSource>(microphone, format_);
    QIODevice* sound = source_->start();
    if (!sound || source_->error() != QtAudio::NoError) {
        source_.reset();
        return tr("The microphone cannot be used. Check whether the system lets this app use it.");
    }
    connect(sound, &QIODevice::readyRead, this, [this, sound] { AppendSamples(samples_, sound->readAll(), format_); });
    return {};
}

core::Result<std::string> AudioRecorder::Stop() {
    if (source_) {
        source_->stop();
        source_.reset();
    }
    auto file = media::MakeWav(samples_, format_.sampleRate(), format_.channelCount());
    samples_ = {};
    return file;
}

int AudioRecorder::Seconds() const {
    const auto perSecond = static_cast<std::size_t>(std::max(1, format_.sampleRate() * format_.channelCount()));
    return static_cast<int>(samples_.size() / perSecond);
}

} // namespace instructor::shared
