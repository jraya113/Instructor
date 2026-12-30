#include "media_images.hpp"

#include <QBuffer>
#include <QImageReader>
#include <QMutexLocker>
#include <QUrl>

#include <utility>

namespace instructor::tablet {

void MediaImages::SetProject(std::shared_ptr<const core::Project> project) {
    const QMutexLocker lock(&mutex_);
    project_ = std::move(project);
}

QImage MediaImages::requestImage(const QString& id, QSize* size, const QSize& wanted) {
    std::shared_ptr<const core::Project> project;
    {
        const QMutexLocker lock(&mutex_);
        project = project_;
    }
    const auto name = QUrl::fromPercentEncoding(id.section(QLatin1Char('/'), 1).toUtf8()).toStdString();
    if (!project || !project->media.contains(name)) {
        return {};
    }
    const auto& bytes = project->media.at(name);
    QByteArray data = QByteArray::fromRawData(bytes.data(), static_cast<qsizetype>(bytes.size()));
    QBuffer buffer(&data);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true); // Photos say which side is up.
    QImage picture = reader.read();
    if (size) {
        *size = picture.size();
    }
    if (wanted.width() > 0 && wanted.width() < picture.width()) {
        picture = picture.scaledToWidth(wanted.width(), Qt::SmoothTransformation);
    }
    return picture;
}

} // namespace instructor::tablet
