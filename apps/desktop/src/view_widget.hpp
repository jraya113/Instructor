#pragma once

#include "instructor/viewer/model_view.hpp"

#include <QImage>
#include <QPoint>
#include <QString>
#include <QVTKOpenGLNativeWidget.h>

namespace instructor::desktop {

/// The 3D view. Dragging turns the model, and a click picks a part.
class ViewWidget final : public QVTKOpenGLNativeWidget {
    Q_OBJECT

public:
    explicit ViewWidget(QWidget* parent = nullptr);

    [[nodiscard]] viewer::ModelView& View() { return view_; }
    /// Draws again. Call it after each change to the view.
    void Redraw();
    /// What the view shows now, in the pixels of the screen.
    [[nodiscard]] QImage Picture();

signals:
    /// Empty for a click beside the model.
    void partClicked(const QString& id);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    viewer::ModelView view_;
    QPoint pressedAt_;
};

} // namespace instructor::desktop
