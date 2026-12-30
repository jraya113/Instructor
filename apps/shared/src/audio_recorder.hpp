#pragma once

#include "instructor/core/result.hpp"

#include <QAudioFormat>
#include <QObject>
#include <QString>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class QAudioSource;

namespace instructor::shared {

/// Records from the microphone that the system uses.
class AudioRecorder final : public QObject {
    Q_OBJECT

public:
    explicit AudioRecorder(QObject* parent = nullptr);
    ~AudioRecorder() override;

    /// Gives what went wrong, or nothing.
    [[nodiscard]] QString Start();
    /// Ends the recording, and gives it as a WAV file.
    [[nodiscard]] core::Result<std::string> Stop();
    [[nodiscard]] bool IsRecording() const { return source_ != nullptr; }
    [[nodiscard]] int Seconds() const;

private:
    std::unique_ptr<QAudioSource> source_;
    QAudioFormat format_;
    std::vector<std::int16_t> samples_;
};

} // namespace instructor::shared
