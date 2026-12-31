#include "view_widget.hpp"

#include <QApplication>
#include <QMouseEvent>

#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkNew.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>

namespace instructor::desktop {

ViewWidget::ViewWidget(QWidget* parent) : QVTKOpenGLNativeWidget(parent) {
    const vtkNew<vtkGenericOpenGLRenderWindow> window;
    setRenderWindow(window.Get());
    window->AddRenderer(view_.Renderer());
    const vtkNew<vtkInteractorStyleTrackballCamera> style;
    interactor()->SetInteractorStyle(style);
}

void ViewWidget::Redraw() {
    view_.Renderer()->ResetCameraClippingRange();
    renderWindow()->Render();
}

void ViewWidget::SetPicksPlaces(bool picks, const QString& without) {
    picksPlaces_ = picks;
    without_ = without.toStdString();
    setCursor(picks ? Qt::CrossCursor : Qt::ArrowCursor);
}

void ViewWidget::Click(const QPointF& pixels) {
    if (!picksPlaces_) {
        emit partClicked(QString::fromStdString(view_.PartAt(pixels.x(), pixels.y())));
    } else if (const auto spot = view_.SpotAt(pixels.x(), pixels.y(), without_)) {
        emit placeClicked(spot->place, spot->outward);
    } else if (!points_.IsEmpty()) {
        emit placeClicked(points_.Dragged(points_.Count() - 1, pixels.x(), pixels.y()), {});
    }
}

QImage ViewWidget::Picture() {
    points_.SetShown(false);
    Redraw();
    const QImage picture = grabFramebuffer().convertToFormat(QImage::Format_RGB888); // Without the transparency of the frame
    if (!points_.IsEmpty()) {
        points_.SetShown(true);
        Redraw();
    }
    return picture;
}

QPointF ViewWidget::InPixels(const QMouseEvent& event) const {
    const double scale = devicePixelRatioF();
    const QPointF at = event.position();
    return {at.x() * scale, (height() - 1 - at.y()) * scale};
}

void ViewWidget::mousePressEvent(QMouseEvent* event) {
    pressedAt_ = event->position().toPoint();
    if (event->button() == Qt::LeftButton) {
        constexpr double kReach = 10.0;
        const QPointF at = InPixels(*event);
        pressed_ = points_.At(at.x(), at.y(), kReach * devicePixelRatioF());
        isDragged_ = false;
        if (pressed_) {
            emit pointPressed(*pressed_);
            return; // The model must not turn.
        }
    }
    QVTKOpenGLNativeWidget::mousePressEvent(event);
}

void ViewWidget::mouseMoveEvent(QMouseEvent* event) {
    if (pressed_) {
        isDragged_ = isDragged_ || (event->position().toPoint() - pressedAt_).manhattanLength() >= QApplication::startDragDistance();
        if (!isDragged_) {
            return;
        }
        const QPointF at = InPixels(*event);
        emit pointDragged(*pressed_, points_.Dragged(*pressed_, at.x(), at.y()), event->modifiers().testFlag(Qt::ShiftModifier));
        return;
    }
    QVTKOpenGLNativeWidget::mouseMoveEvent(event);
}

void ViewWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (pressed_ && event->button() == Qt::LeftButton) {
        pressed_.reset();
        if (isDragged_) {
            emit pointDropped();
        }
        return;
    }
    QVTKOpenGLNativeWidget::mouseReleaseEvent(event);
    const QPoint at = event->position().toPoint();
    if (event->button() != Qt::LeftButton || (at - pressedAt_).manhattanLength() >= QApplication::startDragDistance()) {
        return; // The model was turned.
    }
    Click(InPixels(*event));
}

} // namespace instructor::desktop
