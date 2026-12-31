#include "media_images.hpp"

#include "drawing_pages.hpp"

#include <QBuffer>
#include <QImageReader>
#include <QMutexLocker>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <utility>

namespace instructor::tablet {

namespace {

/// As wide as wanted
QImage PageOf(const std::string& bytes, int page, int width) {
    constexpr int kUsualWidth = 2000;
    const shared::DrawingPages pages(bytes);
    const QSizeF size = pages.Size(page);
    if (size.isEmpty()) {
        return {};
    }
    const double longer = (width > 0 ? width : kUsualWidth) * std::max(1.0, size.height() / size.width());
    return pages.Render(page, static_cast<int>(std::lround(longer)));
}

} // namespace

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
    const auto name = QUrl::fromPercentEncoding(id.section(QLatin1Char('/'), 1, 1).toUtf8()).toStdString();
    if (!project || !project->media.contains(name)) {
        return {};
    }
    const auto& bytes = project->media.at(name);
    if (const QString page = id.section(QLatin1Char('/'), 2, 2); !page.isEmpty()) {
        const QImage drawing = PageOf(bytes, page.toInt(), wanted.width());
        if (size) {
            *size = drawing.size();
        }
        return drawing;
    }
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
