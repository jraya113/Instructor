#include "color_button.hpp"

#include <QColorDialog>
#include <QPainter>
#include <QPixmap>

namespace instructor::desktop {

ColorButton::ColorButton(const QString& name, QWidget* parent) : QPushButton(parent) {
    setAccessibleName(name);
    setAutoDefault(false);
    setIconSize({40, 18});
    connect(this, &QPushButton::clicked, this, &ColorButton::Choose);
}

void ColorButton::Show(const core::ColorCode& color) {
    color_ = color;
    const QString code = QString::fromStdString(color);
    QPixmap swatch(iconSize());
    QPainter painter(&swatch);
    painter.setBrush(QColor(code));
    painter.setPen(Qt::gray); // Shows where a color ends that is like that of the button
    painter.drawRect(swatch.rect().adjusted(0, 0, -1, -1));
    painter.end();
    setIcon(swatch);
    setText(code);
}

void ColorButton::Choose() {
    const QColor wanted = QColorDialog::getColor(QColor(QString::fromStdString(color_)), this, accessibleName());
    if (wanted.isValid()) {
        emit chosen(wanted.name().toStdString());
    }
}

} // namespace instructor::desktop
