#include "media_list.hpp"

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

namespace instructor::desktop {

namespace {

constexpr QSize kThumbnail{120, 90};
constexpr qint64 kLargestPicture = 50 * 1024 * 1024;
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

} // namespace

MediaList::MediaList(QWidget* parent) : QWidget(parent) {
    auto* grid = new QGridLayout(this);
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("pictures"));
    list_->setViewMode(QListView::IconMode);
    list_->setIconSize(kThumbnail);
    list_->setMovement(QListView::Static);
    list_->setResizeMode(QListView::Adjust);
    list_->setSpacing(6);
    grid->addWidget(list_, 0, 0, 1, 2);

    auto* add = new QPushButton(tr("Add picture..."), this);
    auto* take = new QPushButton(tr("Picture of the view"), this);
    take->setObjectName(QStringLiteral("takePicture"));
    export_ = new QPushButton(tr("Export..."), this);
    remove_ = new QPushButton(tr("Remove"), this);
    remove_->setObjectName(QStringLiteral("removePicture"));
    grid->addWidget(add, 1, 0);
    grid->addWidget(take, 1, 1);
    grid->addWidget(export_, 2, 0);
    grid->addWidget(remove_, 2, 1);

    connect(add, &QPushButton::clicked, this, &MediaList::ChooseFiles);
    connect(take, &QPushButton::clicked, this, &MediaList::TakeFromView);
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
    UpdateButtons();
}

void MediaList::Show(core::Project* project, core::Step* step) {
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
            const QImage picture = file == project_->media.end() ? QImage() : Thumbnail(file->second);
            auto* item = new QListWidgetItem(QIcon(QPixmap::fromImage(picture)), QString::fromStdString(attachment.caption), list_);
            item->setToolTip(QString::fromStdString(attachment.media));
            item->setFlags(item->flags() | Qt::ItemIsEditable);
        }
    }
    UpdateButtons();
}

void MediaList::Add(const QString& name, const QByteArray& bytes, const QString& caption) {
    const auto media = project_->AddMedia(name.toStdString(), bytes.toStdString());
    step_->attachments.push_back({core::MediaKind::Picture, media, caption.toStdString()});
    Fill();
    list_->setCurrentRow(list_->count() - 1);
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
    if (file.size() > kLargestPicture) {
        return tr("%1 is larger than 50 MB.").arg(info.fileName());
    }
    QByteArray bytes = file.readAll();
    QBuffer buffer(&bytes);
    QImageReader reader(&buffer);
    const QByteArray format = reader.format(); // From the content, not from the name
    if ((format != "png" && format != "jpeg") || reader.read().isNull()) {
        return tr("%1 is not a PNG or JPEG picture, or it is damaged.").arg(info.fileName());
    }
    Add(info.completeBaseName() + (format == "png" ? QStringLiteral(".png") : QStringLiteral(".jpg")), bytes, info.completeBaseName());
    return {};
}

void MediaList::ChooseFiles() {
    QSettings settings;
    const auto paths = QFileDialog::getOpenFileNames(this, tr("Add pictures"), settings.value(kFolderSetting).toString(),
                                                     tr("Pictures (*.png *.jpg *.jpeg)"));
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
    Add(QStringLiteral("view.png"), bytes, {});
}

void MediaList::ExportCurrent() {
    const auto* attachment = Current();
    const auto file = attachment ? project_->media.find(attachment->media) : project_->media.end();
    if (file == project_->media.end()) {
        return;
    }
    QSettings settings;
    const QString name = QFileInfo(QString::fromStdString(attachment->media)).fileName(); // A project of someone else could name a folder.
    const QString path = QFileDialog::getSaveFileName(this, tr("Export picture"), settings.value(kFolderSetting).toString() + QLatin1Char('/') + name);
    if (path.isEmpty()) {
        return;
    }
    settings.setValue(kFolderSetting, QFileInfo(path).absolutePath());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(BytesOf(file->second)) < 0 || !out.commit()) {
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

void MediaList::UpdateButtons() {
    const bool has = Current() != nullptr;
    export_->setEnabled(has);
    remove_->setEnabled(has);
}

} // namespace instructor::desktop
