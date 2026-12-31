#include "marked_picture.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPen>

#include <algorithm>
#include <utility>

namespace instructor::tablet {

namespace {

// In shares of the width of the picture
constexpr double kLine = 0.005;
constexpr double kRing = 0.03;  // The radius of the ring around a tap
constexpr double kTap = 0.012;  // A line that stays in here is a tap.

} // namespace

MarkedPicture::MarkedPicture(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton);
    setAntialiasing(true);
}

void MarkedPicture::SetPicture(const QImage& picture) {
    picture_ = picture;
    marks_.clear();
    current_.clear();
    emit pictureChanged();
    emit marksChanged();
    update();
}

void MarkedPicture::undo() {
    if (!marks_.empty()) {
        marks_.pop_back();
        emit marksChanged();
        update();
    }
}

QRectF MarkedPicture::Shown() const {
    const auto size = QSizeF(picture_.size()).scaled(this->size(), Qt::KeepAspectRatio);
    return {QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size};
}

QPointF MarkedPicture::InPicture(const QPointF& place) const {
    const auto shown = Shown();
    return {std::clamp((place.x() - shown.x()) / shown.width(), 0.0, 1.0), std::clamp((place.y() - shown.y()) / shown.height(), 0.0, 1.0)};
}

void MarkedPicture::PaintMarks(QPainter& painter, const QRectF& area) const {
    auto lines = marks_;
    if (!current_.isEmpty()) {
        lines.push_back(current_);
    }
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(Qt::NoBrush);
    // Red with a white border can be seen on everything.
    for (const auto& [color, width] : {std::pair{QColor(Qt::white), 2.0}, std::pair{QColor(0xe0, 0x1b, 0x24), 1.0}}) {
        painter.setPen(QPen(color, std::max(2.0, area.width() * kLine) * width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (const auto& line : lines) {
            QPolygonF placed;
            for (const auto& point : line) {
                placed << QPointF(area.x() + point.x() * area.width(), area.y() + point.y() * area.height());
            }
            if (placed.size() == 1) {
                painter.drawEllipse(placed.front(), area.width() * kRing, area.width() * kRing);
            } else {
                painter.drawPolyline(placed);
            }
        }
    }
}

void MarkedPicture::paint(QPainter* painter) {
    if (!picture_.isNull()) {
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        painter->drawImage(Shown(), picture_);
        PaintMarks(*painter, Shown());
    }
}

QImage MarkedPicture::Drawn() const {
    auto drawn = picture_.convertToFormat(QImage::Format_RGB32);
    drawn.setDevicePixelRatio(1.0);
    if (!drawn.isNull()) {
        QPainter painter(&drawn);
        PaintMarks(painter, QRectF(drawn.rect()));
    }
    return drawn;
}

void MarkedPicture::mousePressEvent(QMouseEvent* event) {
    if (picture_.isNull() || !Shown().contains(event->position())) {
        event->ignore();
        return;
    }
    setKeepMouseGrab(true); // A list around this must not begin to scroll.
    current_ = {InPicture(event->position())};
    update();
}

void MarkedPicture::mouseMoveEvent(QMouseEvent* event) {
    if (!current_.isEmpty()) {
        current_ << InPicture(event->position());
        update();
    }
}

void MarkedPicture::mouseReleaseEvent(QMouseEvent*) {
    if (current_.isEmpty()) {
        return;
    }
    const auto area = current_.boundingRect();
    const double shape = static_cast<double>(picture_.height()) / picture_.width();
    if (area.width() < kTap && area.height() * shape < kTap) {
        current_ = {area.center()};
    }
    marks_.push_back(current_);
    Drop();
    emit marksChanged();
    emit marked(area.center().x(), area.center().y());
}

void MarkedPicture::mouseUngrabEvent() { Drop(); }

void MarkedPicture::Drop() {
    current_.clear();
    setKeepMouseGrab(false);
    update();
}

} // namespace instructor::tablet
