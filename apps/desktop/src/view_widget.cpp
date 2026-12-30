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
    const double scale = devicePixelRatioF(); // VTK counts the pixels of the screen, from the bottom up.
    emit partClicked(QString::fromStdString(view_.PartAt(at.x() * scale, (height() - 1 - at.y()) * scale)));
}

} // namespace instructor::desktop
