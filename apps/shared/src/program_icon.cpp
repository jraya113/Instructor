#include "program_icon.hpp"

#include <QImage>
#include <QPainter>
#include <QSvgRenderer>

namespace instructor::shared {

QIcon ProgramIcon(const QString& name) {
    constexpr int kSmallest = 56; // The fine lines of the large drawing blur below this size.
    QSvgRenderer small(QStringLiteral(":/icons/%1-small.svg").arg(name));
    QSvgRenderer large(QStringLiteral(":/icons/%1.svg").arg(name));
    QIcon icon;
    if (!small.isValid() || !large.isValid()) {
        return icon;
    }
    for (const int pixels : {16, 20, 24, 32, 40, 48, 64, 96, 128, 256}) {
        QImage image(pixels, pixels, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        (pixels < kSmallest ? small : large).render(&painter);
        painter.end();
        icon.addPixmap(QPixmap::fromImage(image));
    }
    return icon;
}

QPixmap ProgramLogo(int height, qreal scale) {
    QSvgRenderer logo(QStringLiteral(":/icons/logo.svg"));
    if (!logo.isValid()) {
        return {};
    }
    const QSizeF size = logo.defaultSize().toSizeF() * (height * scale / logo.defaultSize().height());
    QPixmap picture(size.toSize());
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    logo.render(&painter);
    painter.end();
    picture.setDevicePixelRatio(scale);
    return picture;
}

} // namespace instructor::shared
