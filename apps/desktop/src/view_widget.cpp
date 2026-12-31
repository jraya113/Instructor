#include "view_widget.hpp"

#include <QApplication>
#include <QMouseEvent>

#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkNew.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>

#include <algorithm>
#include <utility>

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

bool ViewWidget::event(QEvent* event) {
    // VTK turns the model from its own event(), before Qt calls mousePressEvent() and the others. So a drag of a point
    // has to be caught here.
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::MouseButtonRelease:
        if (MovesPoint(*static_cast<QMouseEvent*>(event))) {
            event->accept();
            return true;
        }
        break;
    case QEvent::DevicePixelRatioChange: view_.SetPixelRatio(devicePixelRatioF()); break;
    default: break;
    }
    return QVTKOpenGLNativeWidget::event(event);
}

bool ViewWidget::MovesPoint(const QMouseEvent& event) {
    const QPointF at = InPixels(event);
    if (!pressed_) {
        if (event.button() != Qt::LeftButton || event.type() == QEvent::MouseButtonRelease) {
            return false;
        }
        constexpr double kReach = 10.0;
        pressed_ = points_.At(at.x(), at.y(), kReach * devicePixelRatioF());
        pressedAt_ = event.position().toPoint();
        isDragged_ = false;
        if (pressed_) {
            emit pointPressed(*pressed_);
        }
        return pressed_.has_value();
    }
    if (event.type() == QEvent::MouseMove) {
        isDragged_ = isDragged_ || (event.position().toPoint() - pressedAt_).manhattanLength() >= QApplication::startDragDistance();
        if (isDragged_) {
            emit pointDragged(*pressed_, points_.Dragged(*pressed_, at.x(), at.y()), event.modifiers().testFlag(Qt::ShiftModifier));
        }
    } else if (event.type() == QEvent::MouseButtonRelease && event.button() == Qt::LeftButton) {
        pressed_.reset();
        if (isDragged_) {
            emit pointDropped();
        }
    }
    return true; // Another button must not turn the model meanwhile.
}

void ViewWidget::resizeEvent(QResizeEvent* event) {
    QVTKOpenGLNativeWidget::resizeEvent(event);
    view_.SetPixelRatio(devicePixelRatioF());
    if (width() <= 0 || height() <= 0) {
        return;
    }
    // VTK keeps the height of what is seen. In a view that is higher than wide, a panel beside it would cut off the sides
    // of the model. So the camera goes back as far as the view gets narrower, and comes back afterwards.
    const double before = std::exchange(narrowness_, std::min(1.0, static_cast<double>(width()) / height()));
    if (before != narrowness_) {
        view_.Zoom(narrowness_ / before);
    }
}

void ViewWidget::mousePressEvent(QMouseEvent* event) {
    pressedAt_ = event->position().toPoint();
    QVTKOpenGLNativeWidget::mousePressEvent(event);
}

void ViewWidget::mouseReleaseEvent(QMouseEvent* event) {
    QVTKOpenGLNativeWidget::mouseReleaseEvent(event);
    const QPoint at = event->position().toPoint();
    if (event->button() != Qt::LeftButton || (at - pressedAt_).manhattanLength() >= QApplication::startDragDistance()) {
        return; // The model was turned.
    }
    Click(InPixels(*event));
}

} // namespace instructor::desktop
