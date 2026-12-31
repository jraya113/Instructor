#include "voice_control.hpp"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QCoreApplication>
#include <QIODevice>
#include <QMediaDevices>
#include <QThread>

#include <filesystem>
#include <utility>

namespace instructor::shared {

namespace {

using spark3d::services::voice::SampleFormat;

constexpr int kStack = 8 * 1024 * 1024; // The recognizer needs more than a thread normally has.

SampleFormat FormatOf(QAudioFormat::SampleFormat format) {
    switch (format) {
    case QAudioFormat::UInt8: return SampleFormat::UInt8;
    case QAudioFormat::Int32: return SampleFormat::Int32;
    case QAudioFormat::Float: return SampleFormat::Float;
    default: return SampleFormat::Int16;
    }
}

} // namespace

std::unique_ptr<Recognizer> MakeRecognizer(voice::App app) {
    const QString model = QCoreApplication::applicationDirPath() + QStringLiteral("/speech/ggml-small.en-q5_1.bin");
    return std::make_unique<spark3d::services::voice::WhisperCppProvider>(std::filesystem::path(model.toStdU16String()), voice::Hint(app));
}

VoiceControl::VoiceControl(std::unique_ptr<Recognizer> recognizer, QObject* parent)
    : QObject(parent), recognizer_(std::move(recognizer)), thread_(std::make_unique<QThread>()), worker_(std::make_unique<QObject>()) {
    thread_->setObjectName(QStringLiteral("speech"));
    thread_->setStackSize(kStack);
    worker_->moveToThread(thread_.get());
}

VoiceControl::~VoiceControl() {
    source_.reset();
    thread_->quit();
    thread_->wait();
}

void VoiceControl::start() {
    if (IsListening()) {
        return;
    }
    if (!recognizer_->IsAvailable()) {
        SetStatus(tr("Speech recognition does not work on this computer."));
        return;
    }
    const QAudioDevice microphone = QMediaDevices::defaultAudioInput();
    if (microphone.isNull()) {
        SetStatus(tr("No microphone was found."));
        return;
    }
    // The microphone always works with the format that it likes best.
    const QAudioFormat format = microphone.preferredFormat();
    converter_.emplace(format.sampleRate(), format.channelCount(), FormatOf(format.sampleFormat()));
    source_ = std::make_unique<QAudioSource>(microphone, format);
    sound_ = source_->start();
    if (!sound_ || source_->error() != QtAudio::NoError) {
        source_.reset();
        SetStatus(tr("The microphone cannot be used. Check whether the system lets this app use it."));
        return;
    }
    detector_ = {};
    conversation_.Reset();
    connect(sound_, &QIODevice::readyRead, this, [this] {
        const QByteArray bytes = sound_->readAll();
        Add(converter_->Convert(bytes.constData(), static_cast<std::size_t>(bytes.size())));
    });
    SetStatus(tr("Listening. Say \"What can I say\" for help."));
}

void VoiceControl::stop() {
    if (!IsListening()) {
        return;
    }
    source_->stop();
    source_.release()->deleteLater(); // This can be called while sound arrives.
    sound_ = nullptr;
    SetStatus({});
    if (auto phrase = detector_.Finish()) { // The last words still count.
        Recognize(std::move(*phrase));
    }
}

void VoiceControl::toggle() {
    if (IsListening()) {
        stop();
    } else {
        start();
    }
}

void VoiceControl::SetStatus(const QString& status) {
    status_ = status;
    emit stateChanged();
}

void VoiceControl::Add(const std::vector<std::int16_t>& samples) {
    if (auto phrase = detector_.Add(samples)) {
        Recognize(std::move(*phrase));
    }
}

void VoiceControl::Recognize(std::vector<std::int16_t> phrase) {
    if (!thread_->isRunning()) {
        thread_->start();
    }
    QMetaObject::invokeMethod(worker_.get(), [this, phrase = std::move(phrase)] {
        const auto result = recognizer_->Transcribe(phrase);
        // The destructor waits for this thread, so `this` is still there.
        QMetaObject::invokeMethod(this, [this, result] {
            if (result.ok) {
                Hear(result.text);
            } else {
                SetStatus(tr("The words could not be recognized."));
            }
        });
    });
}

void VoiceControl::Hear(const std::string& words) {
    const auto command = conversation_.Hear(words);
    const QString heard = QString::fromStdString(words).trimmed();
    if (heard.isEmpty()) {
        return;
    }
    if (command.action == voice::Action::None) {
        SetStatus(tr("Not a command: %1").arg(heard));
        return;
    }
    SetStatus(heard);
    if (command.action == voice::Action::StopListening) {
        stop();
        return;
    }
    emit commanded(command);
}

} // namespace instructor::shared
