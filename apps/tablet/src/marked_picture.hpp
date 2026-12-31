#pragma once

#include <QImage>
#include <QPointF>
#include <QPolygonF>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

#include <vector>

namespace instructor::tablet {

/// A picture of the screen that the operator draws on with a finger, to show what they mean. A line goes where the
/// finger goes, and a tap makes a ring. The picture is as large as the item allows, and its shape stays.
class MarkedPicture : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage picture READ Picture WRITE SetPicture NOTIFY pictureChanged)
    Q_PROPERTY(int marks READ Marks NOTIFY marksChanged)

public:
    explicit MarkedPicture(QQuickItem* parent = nullptr);

    /// Takes away the last mark.
    Q_INVOKABLE void undo();

    [[nodiscard]] QImage Picture() const { return picture_; }
    void SetPicture(const QImage& picture); // Takes away all marks
    [[nodiscard]] int Marks() const { return static_cast<int>(marks_.size()); }
    /// The picture with the marks in it, as large as it was given
    [[nodiscard]] QImage Drawn() const;

    void paint(QPainter* painter) override;

signals:
    void pictureChanged();
    void marksChanged();
    /// Someone has made a mark around this place. Both go from 0 to 1, from the upper left corner of the picture.
    void marked(double x, double y);

protected:
    void mousePressEvent(QMouseEvent* event) override; // Touch comes here too, because nothing else takes it.
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;

private:
    [[nodiscard]] QRectF Shown() const; // Where the picture is in the item
    [[nodiscard]] QPointF InPicture(const QPointF& place) const;
    void PaintMarks(QPainter& painter, const QRectF& area) const;
    void Drop(); // The mark that is being made

    QImage picture_;
    std::vector<QPolygonF> marks_; // In shares of the picture, so that they fit every size
    QPolygonF current_;
};

} // namespace instructor::tablet
