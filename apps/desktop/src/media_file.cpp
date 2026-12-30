#include "media_file.hpp"

#include "instructor/media/media_type.hpp"

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>

namespace instructor::desktop {

namespace {

constexpr qint64 kMegabyte = 1024 * 1024;
constexpr qint64 kLargestPicture = 50 * kMegabyte;
constexpr qint64 kLargestClip = 500 * kMegabyte; // The whole project is in memory.

QString Tr(const char* text) {
    return QCoreApplication::translate("MediaFile", text);
}

} // namespace

QByteArray BytesOf(const std::string& bytes) {
    return {bytes.data(), static_cast<qsizetype>(bytes.size())};
}

QImage PictureFrom(const std::string& bytes, const QSize& within) {
    QByteArray data = BytesOf(bytes);
    QBuffer buffer(&data);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true); // Photos say which side is up.
    if (const QSize size = reader.size(); within.isValid() && size.isValid()) {
        reader.setScaledSize(size.scaled(within, Qt::KeepAspectRatio));
    }
    return reader.read();
}

QString ReadMediaFile(const QString& path, MediaFile& file) {
    const QFileInfo info(path);
    QFile from(path);
    if (!from.open(QIODevice::ReadOnly)) {
        return Tr("%1 cannot be opened.").arg(info.fileName());
    }
    constexpr qint64 kStart = 64; // Enough to tell what it is
    const auto type = media::TypeOf(from.peek(kStart).toStdString());
    if (!type) {
        return Tr("%1 is not a picture, video or sound of a known kind.").arg(info.fileName());
    }
    const qint64 largest = type->kind == core::MediaKind::Picture ? kLargestPicture : kLargestClip;
    if (from.size() > largest) {
        return Tr("%1 is larger than %2 MB.").arg(info.fileName()).arg(largest / kMegabyte);
    }
    file.kind = type->kind;
    file.bytes = from.readAll().toStdString();
    if (file.kind == core::MediaKind::Picture && PictureFrom(file.bytes).isNull()) {
        return Tr("The picture %1 is damaged.").arg(info.fileName());
    }
    file.name = info.completeBaseName() + QString::fromUtf8(type->ending.data(), static_cast<qsizetype>(type->ending.size()));
    return {};
}

} // namespace instructor::desktop
