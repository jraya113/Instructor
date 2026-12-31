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

/// The pictures, video clips, sounds and drawings of a step. A double click changes a caption.
class MediaList final : public QWidget {
    Q_OBJECT

public:
    explicit MediaList(QWidget* parent = nullptr);

    /// Shows this step of the project, or nothing for null. Call it again after steps were added or moved.
    /// A recording ends then, and goes to the step in which it began. The project shown before must still exist.
    void Show(core::Project* project, core::Step* step);
    /// Ends a recording, if there is one, and adds it to its step.
    void EndRecording();
    /// Where "Picture of view" gets its picture.
    void SetPictureSource(std::function<QImage()> source) { source_ = std::move(source); }
    /// What the page on a phone calls the instruction
    void SetInstructionName(const QString& name) { name_ = name; }
    /// Gives what went wrong, or nothing. `remark` gets what the user has to know about the file. A picture can be added
    /// as a drawing, which operators see beside the model.
    QString AddFile(const QString& path, bool asDrawing = false, QString* remark = nullptr);
    /// Adds a picture or video that was just taken to the step with this ID, which need not be the one that is shown.
    /// Gives what went wrong, or nothing.
    QString AddTaken(const std::string& stepId, const QString& path, QString* remark = nullptr);

signals:
    void edited();

private:
    void Add(core::Step& step, core::MediaKind kind, const QString& name, std::string bytes, const QString& caption);
    [[nodiscard]] QIcon IconOf(const core::Attachment& attachment) const;
    void ChooseFiles(bool drawings);
    void TakeFromView();
    void TakeWithCamera();
    void TakeWithPhone();
    [[nodiscard]] core::Step* StepWith(const std::string& id); // Or null
    void Record(); // Starts or ends a recording
    void FinishRecording();
    void PlayCurrent(); // Or shows a drawing
    void ShowDrawing(core::Attachment& attachment, const std::string& file);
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
    QString name_; // Of the instruction
    shared::AudioRecorder recorder_;
    std::string recordingStep_; // The ID of the step in which the recording began
    QTimer recordingTime_;
    QListWidget* list_ = nullptr;
    QPushButton* camera_ = nullptr;
    QPushButton* phone_ = nullptr;
    QPushButton* record_ = nullptr;
    QPushButton* play_ = nullptr;
    QPushButton* export_ = nullptr;
    QPushButton* remove_ = nullptr;
};

} // namespace instructor::desktop
