#pragma once

#include <QCameraDevice>
#include <QDialog>
#include <QImage>
#include <QList>
#include <QMediaCaptureSession>
#include <QMediaRecorder>
#include <QString>
#include <QTemporaryDir>

#include <memory>

class QAudioInput;
class QCamera;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QVideoFrameInput;
class QVideoWidget;

namespace instructor::desktop {

/// Shows what a camera of this computer or tablet sees, and takes pictures and videos with it. It stays open for more of
/// them. The camera is on only while the window is open, and the microphone only while a video with sound is recorded.
class CameraDialog final : public QDialog {
    Q_OBJECT

public:
    CameraDialog(const QList<QCameraDevice>& cameras, QWidget* parent);
    ~CameraDialog() override;

    /// Shows made-up frames instead of a camera. For tests, which may not turn on a real one.
    void ShowFrom(QVideoFrameInput& frames);

    void done(int result) override; // Finishes the video first

signals:
    void pictureTaken(const QImage& picture);
    /// An MP4 file, or WebM on Linux. It is gone when the window closes
    void videoTaken(const QString& path);

private:
    void ChooseCamera(int index);
    void TakePicture();
    void Record(); // Starts or ends a video
    void StartVideo();
    void ShowRecorderState();
    void Say(const QString& text);
    void UpdateButtons();
    [[nodiscard]] bool IsRecording() const { return recorder_.recorderState() != QMediaRecorder::StoppedState; }

    QList<QCameraDevice> cameras_;
    QTemporaryDir folder_;
    int videos_ = 0;
    int taken_ = 0;          // Pictures and videos
    bool isClosing_ = false;  // As soon as the video is finished
    bool hasFailed_ = false;  // The video that is recorded
    std::unique_ptr<QCamera> camera_;
    std::unique_ptr<QAudioInput> microphone_;
    QMediaRecorder recorder_;
    QMediaCaptureSession session_; // Last, so that it lets go of the others first
    QComboBox* choice_ = nullptr;
    QVideoWidget* view_ = nullptr;
    QLabel* state_ = nullptr;
    QCheckBox* withSound_ = nullptr;
    QPushButton* picture_ = nullptr;
    QPushButton* video_ = nullptr;
};

} // namespace instructor::desktop
