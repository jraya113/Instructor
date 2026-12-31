#pragma once

#include "instructor/voice/conversation.hpp"
#include "spark3d/services/voice/audio.hpp"
#include "spark3d/services/voice/speech_to_text.hpp"

#include <QObject>
#include <QString>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

class QAudioSource;
class QIODevice;
class QThread;

namespace instructor::shared {

using Recognizer = spark3d::services::voice::ISpeechToTextProvider;

/// The one that works on this computer, without internet. Its model lies beside the app.
[[nodiscard]] std::unique_ptr<Recognizer> MakeRecognizer(voice::App app);

/// Listens to the microphone and gives the commands in what it hears. The sound stays on this computer, and
/// is not kept. The recognizer has a thread of its own, so the app does not wait for it.
class VoiceControl : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool listening READ IsListening NOTIFY stateChanged)
    Q_PROPERTY(bool dictating READ IsDictating NOTIFY stateChanged)
    Q_PROPERTY(QString status READ Status NOTIFY stateChanged)

public:
    explicit VoiceControl(std::unique_ptr<Recognizer> recognizer, QObject* parent = nullptr);
    ~VoiceControl() override;

    Q_INVOKABLE void start(); // `Status` says when that is not possible
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle();

    [[nodiscard]] bool IsListening() const { return source_ != nullptr; }
    [[nodiscard]] bool IsDictating() const { return conversation_.IsDictating(); }
    /// What it does now, or the last words that it heard. For the user
    [[nodiscard]] QString Status() const { return status_; }
    void SetStatus(const QString& status);

    /// Takes sound with 16000 samples per second. The microphone is connected to this.
    void Add(const std::vector<std::int16_t>& samples);

signals:
    void stateChanged();
    /// Not for words without a command. `Status` shows those.
    void commanded(const instructor::voice::Command& command);

private:
    void Recognize(std::vector<std::int16_t> phrase);
    void Hear(const std::string& words);

    std::unique_ptr<Recognizer> recognizer_; // Only the thread uses it, once it runs.
    std::unique_ptr<QThread> thread_;
    std::unique_ptr<QObject> worker_; // Lives in the thread
    std::unique_ptr<QAudioSource> source_;
    QIODevice* sound_ = nullptr;
    std::optional<spark3d::services::voice::AudioConverter> converter_;
    spark3d::services::voice::PhraseDetector detector_;
    voice::Conversation conversation_;
    QString status_;
};

} // namespace instructor::shared
