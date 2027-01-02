#include "camera_dialog.hpp"

#include <QAudioDevice>
#include <QAudioInput>
#include <QCamera>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaDevices>
#include <QMediaFormat>
#include <QMimeType>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoFrameInput>
#include <QVideoSink>
#include <QVideoWidget>

#include <algorithm>
#include <tuple>

namespace instructor::desktop {

namespace {

constexpr int kMostPixels = 1920 * 1080; // More makes videos large, and slow computers cannot keep up.
constexpr float kSmooth = 24.0F;         // Frames per second
constexpr int kBitsPerSecond = 5'000'000;
constexpr qint64 kLongestVideo = 10LL * 60 * 1000;    // Milliseconds
constexpr qint64 kLargestVideo = 450LL * 1024 * 1024; // Bytes. Author imports 500 MB, and not every encoder keeps to the bits above.

/// The sharpest one that is still smooth and not too large
QCameraFormat BestFormat(const QList<QCameraFormat>& formats) {
    const auto worth = [](const QCameraFormat& format) {
        const int pixels = format.resolution().width() * format.resolution().height();
        const bool isSmall = pixels <= kMostPixels;
        return std::tuple(isSmall, format.maxFrameRate() >= kSmooth, isSmall ? pixels : -pixels, format.maxFrameRate());
    };
    const auto best = std::ranges::max_element(formats, {}, worth);
    return best == formats.end() ? QCameraFormat() : *best;
}

/// A tablet has one at its back, which points at the work.
int FirstChoice(const QList<QCameraDevice>& cameras) {
    const auto back = std::ranges::find(cameras, QCameraDevice::BackFace, &QCameraDevice::position);
    const auto usual = std::ranges::find_if(cameras, &QCameraDevice::isDefault);
    const auto chosen = back != cameras.end() ? back : usual;
    return chosen == cameras.end() ? 0 : static_cast<int>(chosen - cameras.begin());
}

/// Current browsers play both kinds. Windows brings an encoder for H.264, which older ones play too. On Linux we would have
/// to bring one, and H.264 has patents (see docs/THIRD_PARTY.md). WebM with VP8 is free of fees.
QMediaFormat VideoFormat() {
#ifdef Q_OS_WIN
    QMediaFormat format(QMediaFormat::MPEG4);
    format.setVideoCodec(QMediaFormat::VideoCodec::H264);
    format.setAudioCodec(QMediaFormat::AudioCodec::AAC);
#else
    QMediaFormat format(QMediaFormat::WebM);
    format.setVideoCodec(QMediaFormat::VideoCodec::VP8);
    format.setAudioCodec(QMediaFormat::AudioCodec::Opus);
#endif
    return format;
}

} // namespace

CameraDialog::CameraDialog(const QList<QCameraDevice>& cameras, QWidget* parent)
    : QDialog(parent), cameras_(cameras), choice_(new QComboBox(this)), view_(new QVideoWidget(this)), state_(new QLabel(this)),
      withSound_(new QCheckBox(tr("Videos with sound"), this)), picture_(new QPushButton(tr("Take picture"), this)), video_(new QPushButton(this)) {
    setWindowTitle(tr("Camera"));
    for (const auto& camera : cameras_) {
        choice_->addItem(camera.description());
    }
    choice_->setVisible(cameras_.size() > 1);
    view_->setMinimumSize(640, 360);
    state_->setObjectName(QStringLiteral("state"));
    state_->setTextFormat(Qt::PlainText);
    state_->setWordWrap(true);
    withSound_->setObjectName(QStringLiteral("withSound"));
    withSound_->setChecked(true);
    picture_->setObjectName(QStringLiteral("takePicture"));
    video_->setObjectName(QStringLiteral("takeVideo"));
    auto* close = new QPushButton(tr("Close"), this);
    for (auto* button : {picture_, video_, close}) {
        button->setMinimumHeight(48); // For fingers on a tablet
        button->setAutoDefault(false);
    }
    auto* row = new QHBoxLayout;
    row->addWidget(picture_);
    row->addWidget(video_);
    row->addWidget(withSound_);
    row->addStretch();
    row->addWidget(close);
    auto* all = new QVBoxLayout(this);
    all->addWidget(choice_);
    all->addWidget(view_, 1);
    all->addWidget(state_);
    all->addLayout(row);

    recorder_.setMediaFormat(VideoFormat());
    recorder_.setEncodingMode(QMediaRecorder::AverageBitRateEncoding);
    recorder_.setVideoBitRate(kBitsPerSecond);
    session_.setVideoOutput(view_);
    session_.setRecorder(&recorder_);
    connect(choice_, &QComboBox::activated, this, &CameraDialog::ChooseCamera);
    connect(picture_, &QPushButton::clicked, this, &CameraDialog::TakePicture);
    connect(video_, &QPushButton::clicked, this, &CameraDialog::Record);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(view_->videoSink(), &QVideoSink::videoFrameChanged, this, &CameraDialog::UpdateButtons);
    connect(&recorder_, &QMediaRecorder::recorderStateChanged, this, &CameraDialog::ShowRecorderState);
    connect(&recorder_, &QMediaRecorder::durationChanged, this, [this](qint64 milliseconds) {
        UpdateButtons();
        if (IsRecording() && (milliseconds >= kLongestVideo || QFileInfo(recorder_.actualLocation().toLocalFile()).size() >= kLargestVideo)) {
            recorder_.stop();
        }
    });
    connect(&recorder_, &QMediaRecorder::errorOccurred, this, [this](QMediaRecorder::Error error, const QString& reason) {
        if (error != QMediaRecorder::NoError) {
            hasFailed_ = true;
            Say(tr("The video could not be recorded. %1").arg(reason));
        }
    });
    if (cameras_.isEmpty()) {
        Say(tr("No camera was found."));
    } else {
        choice_->setCurrentIndex(FirstChoice(cameras_));
        ChooseCamera(choice_->currentIndex());
    }
    UpdateButtons();
}

CameraDialog::~CameraDialog() {
    recorder_.disconnect(this);
    view_->videoSink()->disconnect(this);
}

void CameraDialog::ShowFrom(QVideoFrameInput& frames) {
    session_.setCamera(nullptr);
    camera_.reset();
    session_.setVideoFrameInput(&frames);
    Say({});
}

void CameraDialog::ChooseCamera(int index) {
    session_.setCamera(nullptr);
    camera_ = std::make_unique<QCamera>(cameras_.at(index));
    camera_->setCameraFormat(BestFormat(cameras_.at(index).videoFormats()));
    connect(camera_.get(), &QCamera::errorOccurred, this, [this](QCamera::Error error, const QString& reason) {
        if (error != QCamera::NoError) {
            Say(tr("The camera cannot be used. Another program may be using it, or the system does not let this app use it. %1").arg(reason));
        }
    });
    session_.setCamera(camera_.get());
    Say({});
    camera_->start();
}

void CameraDialog::TakePicture() {
    const QImage picture = view_->videoSink()->videoFrame().toImage();
    if (picture.isNull()) {
        Say(tr("The camera has not sent a picture yet. Try again in a moment."));
        return;
    }
    emit pictureTaken(picture);
    Say(tr("Picture added. Added so far: %1").arg(++taken_));
}

void CameraDialog::Record() {
    if (IsRecording()) {
        recorder_.stop();
        video_->setEnabled(false); // Until the file is finished
    } else {
        StartVideo();
    }
}

void CameraDialog::StartVideo() {
    if (!folder_.isValid()) {
        Say(tr("There is no place for temporary files."));
        return;
    }
    microphone_.reset();
    bool isSilent = false;
    if (withSound_->isChecked()) {
        const auto device = QMediaDevices::defaultAudioInput();
        isSilent = device.isNull();
        if (!isSilent) {
            microphone_ = std::make_unique<QAudioInput>(device);
        }
    }
    session_.setAudioInput(microphone_.get());
    hasFailed_ = false;
    recorder_.setOutputLocation(QUrl::fromLocalFile(folder_.filePath(QStringLiteral("video-%1.%2").arg(++videos_).arg(VideoFormat().mimeType().preferredSuffix()))));
    Say(isSilent ? tr("Recording without sound, because no microphone was found.") : tr("Recording. A video can take up to 10 minutes."));
    recorder_.record();
}

void CameraDialog::ShowRecorderState() {
    if (!IsRecording()) {
        session_.setAudioInput(nullptr); // Turns the microphone off
        microphone_.reset();
        if (!hasFailed_) {
            emit videoTaken(recorder_.actualLocation().toLocalFile());
            Say(tr("Video added. Added so far: %1").arg(++taken_));
        }
    }
    UpdateButtons();
    if (isClosing_ && !IsRecording()) {
        QDialog::done(QDialog::Rejected);
    }
}

void CameraDialog::done(int result) {
    if (IsRecording()) {
        isClosing_ = true;
        recorder_.stop();
        return;
    }
    if (camera_) {
        camera_->stop();
    }
    QDialog::done(result);
}

void CameraDialog::Say(const QString& text) {
    state_->setText(text);
}

void CameraDialog::UpdateButtons() {
    const bool hasPicture = view_->videoSink()->videoFrame().isValid();
    const auto seconds = recorder_.duration() / 1000;
    picture_->setEnabled(hasPicture);
    video_->setEnabled(IsRecording() || hasPicture);
    video_->setText(IsRecording() ? tr("Stop (%1:%2)").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0')) : tr("Record video"));
    withSound_->setEnabled(!IsRecording());
    choice_->setEnabled(!IsRecording());
}

} // namespace instructor::desktop
