#include "media_list.hpp"

#include "audio_converter.hpp"
#include "camera_dialog.hpp"
#include "clip_dialog.hpp"
#include "drawing_dialog.hpp"
#include "drawing_pages.hpp"
#include "media_file.hpp"
#include "phone_dialog.hpp"

#include <QBuffer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QListWidget>
#include <QMediaDevices>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QSignalBlocker>
#include <QStyle>

#include <algorithm>

namespace instructor::desktop {

namespace {

using core::MediaKind;

constexpr QSize kThumbnail{120, 90};
constexpr int kLongestRecording = 30 * 60; // Seconds. Somebody may forget to stop it.
constexpr int kPhotoQuality = 90;           // Of 100
constexpr auto kFolderSetting = "lastPictureFolder";

std::string AsFile(const QImage& picture, const char* format, int quality = -1) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    picture.save(&buffer, format, quality);
    return bytes.toStdString();
}

} // namespace

MediaList::MediaList(QWidget* parent) : QWidget(parent) {
    auto* grid = new QGridLayout(this);
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("media"));
    list_->setViewMode(QListView::IconMode);
    list_->setIconSize(kThumbnail);
    list_->setMovement(QListView::Static);
    list_->setResizeMode(QListView::Adjust);
    list_->setSpacing(6);
    grid->addWidget(list_, 0, 0, 1, 3);

    auto* add = new QPushButton(tr("Add file..."), this);
    add->setToolTip(tr("Adds pictures, video clips, sounds and drawings"));
    auto* addDrawing = new QPushButton(tr("Add drawing..."), this);
    addDrawing->setToolTip(tr("Adds a PDF, DXF, SVG or picture that operators see beside the model"));
    auto* take = new QPushButton(tr("Picture of view"), this);
    take->setObjectName(QStringLiteral("takePicture"));
    camera_ = new QPushButton(tr("Camera..."), this);
    camera_->setObjectName(QStringLiteral("camera"));
    camera_->setToolTip(tr("Takes pictures and videos with a camera of this computer or tablet"));
    phone_ = new QPushButton(tr("From phone..."), this);
    phone_->setObjectName(QStringLiteral("phone"));
    phone_->setToolTip(tr("Takes pictures and videos with a phone, which needs no app"));
    record_ = new QPushButton(this);
    record_->setToolTip(tr("Records from the microphone"));
    play_ = new QPushButton(tr("Play"), this);
    export_ = new QPushButton(tr("Export..."), this);
    remove_ = new QPushButton(tr("Remove"), this);
    remove_->setObjectName(QStringLiteral("removeMedia"));
    grid->addWidget(add, 1, 0);
    grid->addWidget(take, 1, 1);
    grid->addWidget(record_, 1, 2);
    grid->addWidget(play_, 2, 0);
    grid->addWidget(export_, 2, 1);
    grid->addWidget(remove_, 2, 2);
    grid->addWidget(addDrawing, 3, 0);
    grid->addWidget(camera_, 3, 1);
    grid->addWidget(phone_, 3, 2);

    connect(add, &QPushButton::clicked, this, [this] { ChooseFiles(false); });
    connect(addDrawing, &QPushButton::clicked, this, [this] { ChooseFiles(true); });
    connect(take, &QPushButton::clicked, this, &MediaList::TakeFromView);
    connect(camera_, &QPushButton::clicked, this, &MediaList::TakeWithCamera);
    connect(phone_, &QPushButton::clicked, this, &MediaList::TakeWithPhone);
    connect(record_, &QPushButton::clicked, this, &MediaList::Record);
    connect(play_, &QPushButton::clicked, this, &MediaList::PlayCurrent);
    connect(export_, &QPushButton::clicked, this, &MediaList::ExportCurrent);
    connect(remove_, &QPushButton::clicked, this, &MediaList::RemoveCurrent);
    connect(list_, &QListWidget::currentRowChanged, this, &MediaList::UpdateButtons);
    connect(list_, &QListWidget::itemChanged, this, [this](const QListWidgetItem* item) {
        const auto row = static_cast<std::size_t>(list_->row(item));
        if (step_ && row < step_->attachments.size()) {
            step_->attachments[row].caption = item->text().toStdString();
            emit edited();
        }
    });
    recordingTime_.setInterval(500);
    connect(&recordingTime_, &QTimer::timeout, this, [this] {
        UpdateButtons();
        if (recorder_.Seconds() >= kLongestRecording) {
            FinishRecording();
        }
    });
    UpdateButtons();
}

void MediaList::Show(core::Project* project, core::Step* step) {
    if (recorder_.IsRecording()) {
        step_ = nullptr; // It may have moved in memory.
        FinishRecording();
    }
    project_ = project;
    step_ = step;
    Fill();
}

void MediaList::EndRecording() {
    if (recorder_.IsRecording()) {
        FinishRecording();
    }
}

void MediaList::Fill() {
    const QSignalBlocker quiet(list_);
    list_->clear();
    if (step_) {
        for (const auto& attachment : step_->attachments) {
            auto* item = new QListWidgetItem(IconOf(attachment), QString::fromStdString(attachment.caption), list_);
            item->setToolTip(QString::fromStdString(attachment.media));
            item->setFlags(item->flags() | Qt::ItemIsEditable);
        }
    }
    UpdateButtons();
}

QIcon MediaList::IconOf(const core::Attachment& attachment) const {
    const auto file = project_->media.find(attachment.media);
    if (attachment.kind == MediaKind::Video) {
        return style()->standardIcon(QStyle::SP_MediaPlay);
    }
    if (attachment.kind == MediaKind::Audio) {
        return style()->standardIcon(QStyle::SP_MediaVolume);
    }
    if (file == project_->media.end()) {
        return {};
    }
    const QImage picture = attachment.kind == MediaKind::Drawing ? shared::DrawingPages(file->second).Render(attachment.page, kThumbnail.width())
                                                                 : PictureFrom(file->second, kThumbnail);
    return QIcon(QPixmap::fromImage(picture));
}

void MediaList::Add(core::Step& step, MediaKind kind, const QString& name, std::string bytes, const QString& caption) {
    const auto media = project_->AddMedia(name.toStdString(), std::move(bytes));
    step.attachments.push_back({kind, media, caption.toStdString()});
    if (&step == step_) {
        Fill();
        list_->setCurrentRow(list_->count() - 1);
    }
    emit edited();
}

QString MediaList::AddFile(const QString& path, bool asDrawing, QString* remark) {
    if (!step_) {
        return tr("Choose a step first.");
    }
    MediaFile file;
    if (const QString problem = ReadMediaFile(path, file, asDrawing); !problem.isEmpty()) {
        return problem;
    }
    if (remark) {
        *remark = file.remark;
    }
    Add(*step_, file.kind, file.name, std::move(file.bytes), QFileInfo(path).completeBaseName());
    return {};
}

QString MediaList::AddTaken(const std::string& stepId, const QString& path, QString* remark) {
    auto* step = StepWith(stepId);
    if (!step) {
        return tr("This step is not there any more.");
    }
    MediaFile file;
    if (const QString problem = ReadMediaFile(path, file); !problem.isEmpty()) {
        return problem;
    }
    if (remark) {
        *remark = file.remark;
    }
    Add(*step, file.kind, file.name, std::move(file.bytes), {});
    return {};
}

void MediaList::ChooseFiles(bool drawings) {
    QSettings settings;
    const QString kinds = drawings ? tr("Drawings (*.pdf *.dxf *.svg *.png *.jpg *.jpeg)")
                                   : tr("Pictures, videos, sounds and drawings (*.png *.jpg *.jpeg *.mp4 *.mov *.mkv *.webm *.avi *.wmv *.wav *.mp3 *.m4a "
                                        "*.aac *.flac *.ogg *.pdf *.dxf *.svg)");
    const auto paths = QFileDialog::getOpenFileNames(this, drawings ? tr("Add drawings") : tr("Add files"), settings.value(kFolderSetting).toString(),
                                                     kinds + QStringLiteral(";;") + tr("All files (*)"));
    QStringList problems;
    QStringList remarks;
    for (const auto& path : paths) {
        settings.setValue(kFolderSetting, QFileInfo(path).absolutePath());
        QString remark;
        if (const QString problem = AddFile(path, drawings, &remark); !problem.isEmpty()) {
            problems << problem;
        } else if (!remark.isEmpty()) {
            remarks << remark;
        }
    }
    if (!remarks.isEmpty()) {
        QMessageBox::information(this, tr("Please note"), remarks.join(QLatin1Char('\n')).toHtmlEscaped());
    }
    if (!problems.isEmpty()) {
        QMessageBox::warning(this, tr("Not added"), problems.join(QLatin1Char('\n')).toHtmlEscaped());
    }
}

void MediaList::TakeFromView() {
    const QImage picture = source_ && step_ ? source_() : QImage();
    if (picture.isNull()) {
        return;
    }
    Add(*step_, MediaKind::Picture, QStringLiteral("view.png"), AsFile(picture, "PNG"), {});
}

void MediaList::TakeWithCamera() {
    if (!step_) {
        return;
    }
    const std::string id = step_->id; // Spoken commands can still change the steps.
    CameraDialog dialog(QMediaDevices::videoInputs(), this);
    connect(&dialog, &CameraDialog::pictureTaken, this, [this, id](const QImage& picture) {
        if (auto* step = StepWith(id)) {
            Add(*step, MediaKind::Picture, QStringLiteral("photo.jpg"), AsFile(picture, "JPG", kPhotoQuality), {});
        }
    });
    connect(&dialog, &CameraDialog::videoTaken, this, [this, id, &dialog](const QString& path) {
        if (const QString problem = AddTaken(id, path); !problem.isEmpty()) {
            QMessageBox::warning(&dialog, tr("Not added"), problem.toHtmlEscaped());
        }
    });
    dialog.exec();
}

void MediaList::TakeWithPhone() {
    if (!step_) {
        return;
    }
    share::PhonePage page;
    page.title = name_.toStdString();
    page.chosen = step_->id;
    for (std::size_t i = 0; i < project_->steps.size(); ++i) {
        page.steps.push_back({project_->steps[i].id, std::to_string(i + 1) + ". " + project_->steps[i].title});
    }
    QStringList remarks;
    const auto add = [this, &remarks](const QString& stepId, const QString& path) {
        QString remark;
        const QString problem = AddTaken(stepId.toStdString(), path, &remark);
        if (!remark.isEmpty()) {
            remarks << remark;
        }
        return problem;
    };
    PhoneDialog dialog(std::move(page), add, PrivateNetworks(), this);
    dialog.exec();
    if (!remarks.isEmpty()) {
        QMessageBox::information(this, tr("Please note"), remarks.join(QLatin1Char('\n')).toHtmlEscaped());
    }
}

core::Step* MediaList::StepWith(const std::string& id) {
    auto& steps = project_->steps;
    const auto step = std::ranges::find(steps, id, &core::Step::id);
    return step == steps.end() ? nullptr : &*step;
}

void MediaList::Record() {
    if (recorder_.IsRecording()) {
        FinishRecording();
        return;
    }
    if (!step_) {
        return;
    }
    if (const QString problem = recorder_.Start(); !problem.isEmpty()) {
        QMessageBox::warning(this, tr("Not recording"), problem.toHtmlEscaped());
        return;
    }
    recordingStep_ = step_->id;
    recordingTime_.start();
    UpdateButtons();
    emit edited(); // So that closing the window asks first
}

void MediaList::FinishRecording() {
    recordingTime_.stop();
    auto file = recorder_.Stop();
    auto* step = StepWith(recordingStep_);
    if (file && step) {
        Add(*step, MediaKind::Audio, QStringLiteral("recording.wav"), std::move(file.value), tr("Recording"));
    } else if (!file) {
        QMessageBox::warning(this, tr("Nothing was recorded"), QString::fromStdString(file.error).toHtmlEscaped());
    }
    UpdateButtons();
}

void MediaList::PlayCurrent() {
    auto* attachment = Current();
    const auto* file = CurrentFile();
    if (!attachment || !file || attachment->kind == MediaKind::Picture) {
        return;
    }
    if (attachment->kind == MediaKind::Drawing) {
        ShowDrawing(*attachment, *file);
        return;
    }
    ClipDialog dialog(BytesOf(*file), QString::fromStdString(attachment->media), attachment->kind == MediaKind::Video, this);
    dialog.exec();
}

void MediaList::ShowDrawing(core::Attachment& attachment, const std::string& file) {
    DrawingDialog dialog(file, attachment.page, this);
    if (dialog.exec() == QDialog::Accepted && dialog.Page() != attachment.page) {
        attachment.page = dialog.Page();
        const int row = list_->currentRow();
        Fill(); // Its little picture shows the page.
        list_->setCurrentRow(row);
        emit edited();
    }
}

void MediaList::ExportCurrent() {
    const auto* attachment = Current();
    const auto* file = CurrentFile();
    if (!attachment || !file) {
        return;
    }
    const QByteArray bytes = BytesOf(*file);
    const bool isSound = attachment->kind == MediaKind::Audio;
    const QFileInfo name(QFileInfo(QString::fromStdString(attachment->media)).fileName()); // A project of someone else could name a folder.
    const bool canConvert = isSound && name.suffix() != QLatin1String("wav");
    QString kinds = tr("%1 file (*.%2)").arg(name.suffix().toUpper(), name.suffix());
    if (canConvert) {
        kinds += QStringLiteral(";;") + tr("WAV file (*.wav)");
    }
    QSettings settings;
    const QString suggested = settings.value(kFolderSetting).toString() + QLatin1Char('/') + name.fileName();
    const QString path = QFileDialog::getSaveFileName(this, tr("Export"), suggested, kinds);
    if (path.isEmpty()) {
        return;
    }
    settings.setValue(kFolderSetting, QFileInfo(path).absolutePath());
    if (canConvert && path.endsWith(QLatin1String(".wav"), Qt::CaseInsensitive)) {
        ExportAsWav(bytes, path);
    } else {
        Save(bytes, path);
    }
}

void MediaList::ExportAsWav(const QByteArray& bytes, const QString& path) {
    auto* converter = new shared::AudioConverter(bytes, this);
    connect(converter, &shared::AudioConverter::converted, this, [this, converter, path](const QByteArray& wav) {
        converter->deleteLater();
        Save(wav, path);
    });
    connect(converter, &shared::AudioConverter::failed, this, [this, converter](const QString& problem) {
        converter->deleteLater();
        QMessageBox::warning(this, tr("Not exported"), problem.toHtmlEscaped());
    });
    converter->Start();
}

void MediaList::Save(const QByteArray& bytes, const QString& path) {
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) {
        QMessageBox::warning(this, tr("Not exported"), out.errorString().toHtmlEscaped());
    }
}

void MediaList::RemoveCurrent() {
    if (!Current()) {
        return;
    }
    step_->attachments.erase(step_->attachments.begin() + list_->currentRow());
    project_->RemoveUnusedMedia();
    Fill();
    emit edited();
}

core::Attachment* MediaList::Current() {
    const int row = list_->currentRow();
    if (!step_ || row < 0 || static_cast<std::size_t>(row) >= step_->attachments.size()) {
        return nullptr;
    }
    return &step_->attachments[static_cast<std::size_t>(row)];
}

const std::string* MediaList::CurrentFile() {
    const auto* attachment = Current();
    if (!attachment) {
        return nullptr;
    }
    const auto file = project_->media.find(attachment->media);
    return file == project_->media.end() ? nullptr : &file->second;
}

void MediaList::UpdateButtons() {
    const auto* attachment = Current();
    const int seconds = recorder_.Seconds();
    record_->setText(recorder_.IsRecording() ? tr("Stop (%1:%2)").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0')) : tr("Record"));
    play_->setText(attachment && attachment->kind == MediaKind::Drawing ? tr("Show...") : tr("Play"));
    play_->setEnabled(attachment && attachment->kind != MediaKind::Picture);
    export_->setEnabled(attachment != nullptr);
    remove_->setEnabled(attachment != nullptr);
}

} // namespace instructor::desktop
