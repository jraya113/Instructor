#include "media_list.hpp"

#include "audio_converter.hpp"
#include "clip_dialog.hpp"
#include "instructor/media/media_type.hpp"

#include <QBuffer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QImageReader>
#include <QListWidget>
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
constexpr qint64 kMegabyte = 1024 * 1024;
constexpr qint64 kLargestPicture = 50 * kMegabyte;
constexpr qint64 kLargestClip = 500 * kMegabyte; // The whole project is in memory.
constexpr int kLongestRecording = 30 * 60;       // Seconds. Somebody may forget to stop it.
constexpr auto kFolderSetting = "lastPictureFolder";

QByteArray BytesOf(const std::string& bytes) {
    return {bytes.data(), static_cast<qsizetype>(bytes.size())};
}

QImage Thumbnail(const std::string& bytes) {
    QByteArray data = BytesOf(bytes);
    QBuffer buffer(&data);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true); // Photos say which side is up.
    const QSize size = reader.size();
    if (size.isValid()) {
        reader.setScaledSize(size.scaled(kThumbnail, Qt::KeepAspectRatio));
    }
    return reader.read();
}

bool IsWholePicture(const std::string& bytes) {
    QByteArray data = BytesOf(bytes);
    QBuffer buffer(&data);
    return !QImageReader(&buffer).read().isNull();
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
    add->setToolTip(tr("Adds pictures, video clips and sounds"));
    auto* take = new QPushButton(tr("Picture of view"), this);
    take->setObjectName(QStringLiteral("takePicture"));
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

    connect(add, &QPushButton::clicked, this, &MediaList::ChooseFiles);
    connect(take, &QPushButton::clicked, this, &MediaList::TakeFromView);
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

void MediaList::Fill() {
    const QSignalBlocker quiet(list_);
    list_->clear();
    if (step_) {
        for (const auto& attachment : step_->attachments) {
            const auto file = project_->media.find(attachment.media);
            QIcon icon;
            if (attachment.kind == MediaKind::Video) {
                icon = style()->standardIcon(QStyle::SP_MediaPlay);
            } else if (attachment.kind == MediaKind::Audio) {
                icon = style()->standardIcon(QStyle::SP_MediaVolume);
            } else if (file != project_->media.end()) {
                icon = QIcon(QPixmap::fromImage(Thumbnail(file->second)));
            }
            auto* item = new QListWidgetItem(icon, QString::fromStdString(attachment.caption), list_);
            item->setToolTip(QString::fromStdString(attachment.media));
            item->setFlags(item->flags() | Qt::ItemIsEditable);
        }
    }
    UpdateButtons();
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

QString MediaList::AddFile(const QString& path) {
    if (!step_) {
        return tr("Choose a step first.");
    }
    const QFileInfo info(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return tr("%1 cannot be opened.").arg(info.fileName());
    }
    constexpr qint64 kStart = 64; // Enough to tell what it is
    const auto type = media::TypeOf(file.peek(kStart).toStdString());
    if (!type) {
        return tr("%1 is not a picture, video or sound of a known kind.").arg(info.fileName());
    }
    const qint64 largest = type->kind == MediaKind::Picture ? kLargestPicture : kLargestClip;
    if (file.size() > largest) {
        return tr("%1 is larger than %2 MB.").arg(info.fileName()).arg(largest / kMegabyte);
    }
    std::string bytes = file.readAll().toStdString();
    if (type->kind == MediaKind::Picture && !IsWholePicture(bytes)) {
        return tr("The picture %1 is damaged.").arg(info.fileName());
    }
    const auto ending = QString::fromUtf8(type->ending.data(), static_cast<qsizetype>(type->ending.size()));
    Add(*step_, type->kind, info.completeBaseName() + ending, std::move(bytes), info.completeBaseName());
    return {};
}

void MediaList::ChooseFiles() {
    QSettings settings;
    const auto paths = QFileDialog::getOpenFileNames(
        this, tr("Add files"), settings.value(kFolderSetting).toString(),
        tr("Pictures, videos and sounds (*.png *.jpg *.jpeg *.mp4 *.mov *.mkv *.webm *.avi *.wmv *.wav *.mp3 *.m4a *.aac *.flac *.ogg);;All files (*)"));
    QStringList problems;
    for (const auto& path : paths) {
        settings.setValue(kFolderSetting, QFileInfo(path).absolutePath());
        if (const QString problem = AddFile(path); !problem.isEmpty()) {
            problems << problem;
        }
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
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    picture.save(&buffer, "PNG");
    Add(*step_, MediaKind::Picture, QStringLiteral("view.png"), bytes.toStdString(), {});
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
    auto& steps = project_->steps;
    const auto step = std::find_if(steps.begin(), steps.end(), [this](const auto& each) { return each.id == recordingStep_; });
    if (file && step != steps.end()) {
        Add(*step, MediaKind::Audio, QStringLiteral("recording.wav"), std::move(file.value), tr("Recording"));
    } else if (!file) {
        QMessageBox::warning(this, tr("Nothing was recorded"), QString::fromStdString(file.error).toHtmlEscaped());
    }
    UpdateButtons();
}

void MediaList::PlayCurrent() {
    const auto* attachment = Current();
    const auto* file = CurrentFile();
    if (!attachment || !file || attachment->kind == MediaKind::Picture) {
        return;
    }
    ClipDialog dialog(BytesOf(*file), QString::fromStdString(attachment->media), attachment->kind == MediaKind::Video, this);
    dialog.exec();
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
    play_->setEnabled(attachment && (attachment->kind == MediaKind::Video || attachment->kind == MediaKind::Audio));
    export_->setEnabled(attachment != nullptr);
    remove_->setEnabled(attachment != nullptr);
}

} // namespace instructor::desktop
