#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace instructor::tablet {

/// The user manual in pages for the screen. A page is a chapter or one of its sections, with all that is below it.
class ManualPages : public QObject {
    Q_OBJECT
    QML_ELEMENT
    /// Each with id, title and isChapter
    Q_PROPERTY(QVariantList pages READ Pages CONSTANT)

public:
    using QObject::QObject;

    [[nodiscard]] QVariantList Pages() const;
    /// The page that has this topic, as its place in the list. -1 without one
    Q_INVOKABLE int pageOf(const QString& topic) const;
    /// The page as HTML. The pictures get at most the width. Links have the color of the element that shows them.
    Q_INVOKABLE QString text(int page, double width, const QString& family, int pixelSize, const QColor& lines) const;
};

} // namespace instructor::tablet
