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
};

/// Reads a picture, video clip or sound. Gives what went wrong, or nothing.
[[nodiscard]] QString ReadMediaFile(const QString& path, MediaFile& file);

/// Empty when the bytes are no picture. With a size, it is made to fit into that.
[[nodiscard]] QImage PictureFrom(const std::string& bytes, const QSize& within = {});

[[nodiscard]] QByteArray BytesOf(const std::string& bytes);

} // namespace instructor::desktop
