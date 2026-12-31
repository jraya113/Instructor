#pragma once

#include "instructor/viewer/drag_points.hpp"
#include "instructor/viewer/model_view.hpp"

#include <QImage>
#include <QPoint>
#include <QString>
#include <QVTKOpenGLNativeWidget.h>

#include <cstddef>
#include <optional>
#include <string>

namespace instructor::desktop {

/// The 3D view. Dragging turns the model, or moves a point when it starts there. A click picks a part.
class ViewWidget final : public QVTKOpenGLNativeWidget {
    Q_OBJECT

public:
    explicit ViewWidget(QWidget* parent = nullptr);

    [[nodiscard]] viewer::ModelView& View() { return view_; }
    /// The points that the user can drag
    [[nodiscard]] viewer::DragPoints& Points() { return points_; }
    /// Draws again. Call it after each change to the view.
    void Redraw();
    /// While `picks` is set, a click gives a place on the model and not the part there. It looks through the part `without`.
    void SetPicksPlaces(bool picks, const QString& without = {});
    /// What the view shows now, in the pixels of the screen, without the points to drag.
    [[nodiscard]] QImage Picture();

signals:
    /// Empty for a click beside the model.
    void partClicked(const QString& id);
    /// In place of `partClicked`, see SetPicksPlaces. `outward` points away from the surface. It is zero beside the
    /// model, where the place is as far away as the last of the points to drag.
    void placeClicked(const instructor::core::Vec3& place, const instructor::core::Vec3& outward);
    /// The user pressed on a point, and may drag it next.
    void pointPressed(std::size_t point);
    /// The user drags a point to this place. `all` when the others should move along, with Shift.
    void pointDragged(std::size_t point, const instructor::core::Vec3& to, bool all);
    void pointDropped(); // After it was dragged

protected:
    bool event(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    /// Handles the mouse while a point is under its button. False when the event is for the model.
    [[nodiscard]] bool MovesPoint(const QMouseEvent& event);
    [[nodiscard]] QPointF InPixels(const QMouseEvent& event) const; // Of the screen, from the bottom up, as VTK does

    void Click(const QPointF& pixels); // At a place that InPixels gave

    viewer::ModelView view_;
    viewer::DragPoints points_{view_.Renderer()};
    bool picksPlaces_ = false;
    std::string without_; // The part that is not in the way then
    std::optional<std::size_t> pressed_; // The point under the mouse button
    bool isDragged_ = false;
    QPoint pressedAt_;
    double narrowness_ = 1.0; // Width by height of the view, or 1 when it is wider than high
};

} // namespace instructor::desktop
