#include "media_file.hpp"

#include "drawing_pages.hpp"
#include "instructor/drawings/dxf_drawing.hpp"
#include "instructor/media/media_type.hpp"

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>

#include <filesystem>

namespace instructor::desktop {

namespace {

constexpr qint64 kMegabyte = 1024 * 1024;
constexpr qint64 kLargestPicture = 50 * kMegabyte;
constexpr qint64 kLargestDrawing = 100 * kMegabyte;
constexpr qint64 kLargestClip = 500 * kMegabyte; // The whole project is in memory.

QString Tr(const char* text) {
    return QCoreApplication::translate("MediaFile", text);
}

qint64 LargestOf(core::MediaKind kind) {
    switch (kind) {
    case core::MediaKind::Picture: return kLargestPicture;
    case core::MediaKind::Drawing: return kLargestDrawing;
    default: return kLargestClip;
    }
}

QString EndingOf(const media::MediaType& type) {
    return QString::fromUtf8(type.ending.data(), static_cast<qsizetype>(type.ending.size()));
}

/// Puts the SVG picture of a DXF file in its place.
QString Convert(const QString& path, MediaFile& file) {
    auto drawing = drawings::ReadDxf(std::filesystem::path(path.toStdU16String()));
    if (!drawing) {
        return QString::fromStdString(drawing.error);
    }
    file.bytes = std::move(drawing.value.svg);
    if (drawing.value.leftOut > 0) {
        file.remark = Tr("%1 has %2 texts, dimensions or other things that are not shown, only its lines. A PDF file of the drawing shows everything.")
                          .arg(QFileInfo(path).fileName())
                          .arg(drawing.value.leftOut);
    }
    return {};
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

QString ReadMediaFile(const QString& path, MediaFile& file, bool asDrawing) {
    const QFileInfo info(path);
    QFile from(path);
    if (!from.open(QIODevice::ReadOnly)) {
        return Tr("%1 cannot be opened.").arg(info.fileName());
    }
    const auto type = media::TypeOf(from.peek(static_cast<qint64>(media::kStartOfFile)).toStdString());
    if (!type) {
        return Tr("%1 is not a picture, video, sound or drawing of a known kind.").arg(info.fileName());
    }
    if (asDrawing && type->kind != core::MediaKind::Drawing && type->kind != core::MediaKind::Picture) {
        return Tr("%1 is not a drawing.").arg(info.fileName());
    }
    const qint64 largest = LargestOf(type->kind);
    if (from.size() > largest) {
        return Tr("%1 is larger than %2 MB.").arg(info.fileName()).arg(largest / kMegabyte);
    }
    file.kind = type->kind;
    file.bytes = from.readAll().toStdString();
    if (file.kind == core::MediaKind::Picture && PictureFrom(file.bytes).isNull()) {
        return Tr("The picture %1 is damaged.").arg(info.fileName());
    }
    if (media::IsHevc(file.bytes)) {
        file.remark = Tr("%1 is an H.265 video. Operator plays it, but many web browsers do not. For new videos on an iPhone, choose Settings, Camera, "
                         "Formats, Most Compatible.")
                          .arg(info.fileName());
    }
    QString ending = EndingOf(*type);
    if (ending == QLatin1String(".dxf")) {
        if (const QString problem = Convert(path, file); !problem.isEmpty()) {
            return problem;
        }
        ending = QStringLiteral(".svg");
    }
    if (file.kind == core::MediaKind::Drawing && shared::DrawingPages(file.bytes).Count() == 0) {
        return Tr("The drawing %1 cannot be shown. It may be damaged, or need a password.").arg(info.fileName());
    }
    if (asDrawing) {
        file.kind = core::MediaKind::Drawing;
    }
    file.name = info.completeBaseName() + ending;
    return {};
}

} // namespace instructor::desktop
