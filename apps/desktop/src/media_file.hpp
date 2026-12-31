#pragma once

#include "instructor/core/project.hpp"

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

#include <string>

namespace instructor::desktop {

struct MediaFile {
    core::MediaKind kind = core::MediaKind::Picture;
    QString name; // With the ending that fits its content
    std::string bytes;
    QString remark; // What the user has to know about it. Mostly empty
};

/// Reads a picture, video clip, sound or drawing. Gives what went wrong, or nothing. A picture can be a drawing too,
/// when that is wanted.
[[nodiscard]] QString ReadMediaFile(const QString& path, MediaFile& file, bool asDrawing = false);

/// Empty when the bytes are no picture. With a size, it is made to fit into that.
[[nodiscard]] QImage PictureFrom(const std::string& bytes, const QSize& within = {});

[[nodiscard]] QByteArray BytesOf(const std::string& bytes);

} // namespace instructor::desktop
