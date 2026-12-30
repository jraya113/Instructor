#pragma once

#include "audio_recorder.hpp"
#include "instructor/core/project.hpp"

#include <QImage>
#include <QTimer>
#include <QWidget>

#include <functional>
#include <string>
#include <utility>

class QListWidget;
class QPushButton;

namespace instructor::desktop {

/// The pictures, video clips and sounds of a step. A double click changes a caption.
class MediaList final : public QWidget {
    Q_OBJECT

public:
    explicit MediaList(QWidget* parent = nullptr);

    /// Shows this step of the project, or nothing for null. Call it again after steps were added or moved.
    /// A recording ends then, and goes to the step in which it began. The project shown before must still exist.
    void Show(core::Project* project, core::Step* step);
    /// Where "Picture of view" gets its picture.
    void SetPictureSource(std::function<QImage()> source) { source_ = std::move(source); }
    /// Gives what went wrong, or nothing.
    QString AddFile(const QString& path);

signals:
    void edited();

private:
    void Add(core::Step& step, core::MediaKind kind, const QString& name, std::string bytes, const QString& caption);
    void ChooseFiles();
    void TakeFromView();
    void Record(); // Starts or ends a recording
    void FinishRecording();
    void PlayCurrent();
    void ExportCurrent();
    void ExportAsWav(const QByteArray& bytes, const QString& path);
    void Save(const QByteArray& bytes, const QString& path);
    void RemoveCurrent();
    void Fill();
    void UpdateButtons();
    [[nodiscard]] core::Attachment* Current();
    [[nodiscard]] const std::string* CurrentFile(); // Its bytes, or null

    core::Project* project_ = nullptr;
    core::Step* step_ = nullptr;
    std::function<QImage()> source_;
    shared::AudioRecorder recorder_;
    std::string recordingStep_; // The ID of the step in which the recording began
    QTimer recordingTime_;
    QListWidget* list_ = nullptr;
    QPushButton* record_ = nullptr;
    QPushButton* play_ = nullptr;
    QPushButton* export_ = nullptr;
    QPushButton* remove_ = nullptr;
};

} // namespace instructor::desktop
