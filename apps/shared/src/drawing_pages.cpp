#include "drawing_pages.hpp"

#include "instructor/media/media_type.hpp"

#include <QBuffer>
#include <QImageReader>
#include <QPainter>
#include <QPdfDocument>
#include <QSvgRenderer>

#include <algorithm>

namespace instructor::shared {

namespace {

constexpr int kLargestSide = 8000; // Pixels. More needs too much memory on a tablet.

} // namespace

struct DrawingPages::File {
    QByteArray bytes;
    QBuffer buffer;
    std::unique_ptr<QPdfDocument> pdf; // One of these three is there.
    std::unique_ptr<QSvgRenderer> svg;
    QImage picture;
};

DrawingPages::DrawingPages(const std::string& bytes) : file_(std::make_unique<File>()) {
    file_->bytes = QByteArray(bytes.data(), static_cast<qsizetype>(bytes.size()));
    const auto type = media::TypeOf(bytes);
    if (type && type->ending == ".pdf") {
        file_->buffer.setBuffer(&file_->bytes);
        file_->buffer.open(QIODevice::ReadOnly);
        file_->pdf = std::make_unique<QPdfDocument>();
        file_->pdf->load(&file_->buffer);
    } else if (type && type->ending == ".svg") {
        file_->svg = std::make_unique<QSvgRenderer>(file_->bytes);
    } else {
        file_->buffer.setBuffer(&file_->bytes);
        QImageReader reader(&file_->buffer);
        reader.setAutoTransform(true); // Photos say which side is up.
        file_->picture = reader.read();
    }
}

DrawingPages::~DrawingPages() = default;

int DrawingPages::Count() const {
    if (file_->pdf) {
        return file_->pdf->status() == QPdfDocument::Status::Ready ? file_->pdf->pageCount() : 0;
    }
    return Size(1).isEmpty() ? 0 : 1;
}

QSizeF DrawingPages::Size(int page) const {
    if (file_->pdf) {
        return file_->pdf->pagePointSize(page - 1);
    }
    if (page != 1) {
        return {};
    }
    if (file_->svg) {
        return file_->svg->isValid() ? QSizeF(file_->svg->defaultSize()) : QSizeF();
    }
    return file_->picture.size();
}

QImage DrawingPages::Render(int page, int longerSide) const {
    if (page < 1 || page > Count()) {
        return {};
    }
    const int side = std::clamp(longerSide, 1, kLargestSide);
    const QSize size = Size(page).scaled(side, side, Qt::KeepAspectRatio).toSize().expandedTo({1, 1});
    QImage image(size, QImage::Format_RGB32);
    image.fill(Qt::white); // The paper
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    if (file_->pdf) {
        painter.drawImage(0, 0, file_->pdf->render(page - 1, size));
    } else if (file_->svg) {
        file_->svg->render(&painter, QRectF(QPointF(0, 0), QSizeF(size)));
    } else {
        painter.drawImage(QRect(QPoint(0, 0), size), file_->picture);
    }
    return image;
}

} // namespace instructor::shared
