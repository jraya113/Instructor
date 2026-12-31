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

QImage ViewWidget::Picture() {
    Redraw();
    return grabFramebuffer().convertToFormat(QImage::Format_RGB888); // Without the transparency of the frame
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
        dragged_ = points_.At(at.x(), at.y(), kReach * devicePixelRatioF());
        if (dragged_) {
            return; // The model must not turn.
        }
    }
    QVTKOpenGLNativeWidget::mousePressEvent(event);
}

void ViewWidget::mouseMoveEvent(QMouseEvent* event) {
    if (dragged_) {
        const QPointF at = InPixels(*event);
        emit pointDragged(*dragged_, points_.Dragged(*dragged_, at.x(), at.y()), event->modifiers().testFlag(Qt::ShiftModifier));
        return;
    }
    QVTKOpenGLNativeWidget::mouseMoveEvent(event);
}

void ViewWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (dragged_ && event->button() == Qt::LeftButton) {
        dragged_.reset();
        emit pointDropped();
        return;
    }
    QVTKOpenGLNativeWidget::mouseReleaseEvent(event);
    const QPoint at = event->position().toPoint();
    if (event->button() != Qt::LeftButton || (at - pressedAt_).manhattanLength() >= QApplication::startDragDistance()) {
        return; // The model was turned.
    }
    const QPointF pixels = InPixels(*event);
    emit partClicked(QString::fromStdString(view_.PartAt(pixels.x(), pixels.y())));
}

} // namespace instructor::desktop
