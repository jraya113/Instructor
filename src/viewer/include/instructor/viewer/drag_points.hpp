#pragma once

#include "instructor/core/model.hpp"

#include <vtkActor.h>
#include <vtkRenderer.h>
#include <vtkSmartPointer.h>

#include <cstddef>
#include <optional>
#include <vector>

namespace instructor::viewer {

/// Small balls in the 3D view that the author can drag, such as the points of the shape of a cable. Places in the
/// window are counted in pixels from its lower left corner.
class DragPoints {
public:
    explicit DragPoints(vtkRenderer* renderer);

    /// Shows these in place of the ones before. `chosen` gets another color. No part hides them. ModelView::SetModel
    /// removes them.
    void Show(const std::vector<core::Vec3>& points, double radius, std::optional<std::size_t> chosen = std::nullopt);

    [[nodiscard]] bool IsEmpty() const { return points_.empty(); }
    [[nodiscard]] std::size_t Count() const { return points_.size(); }
    /// Hides them for a moment, for example for a picture.
    void SetShown(bool shown);

    /// The one that is closest to this place, when it is within `reach` pixels. Also when a part hides it.
    [[nodiscard]] std::optional<std::size_t> At(double x, double y, double reach) const;

    /// Where the point is after it was dragged to this place. It stays as far away from the user as it was.
    [[nodiscard]] core::Vec3 Dragged(std::size_t point, double x, double y) const;

private:
    [[nodiscard]] core::Vec3 InWindow(const core::Vec3& point) const; // The z is the depth.

    vtkSmartPointer<vtkRenderer> renderer_;
    std::vector<core::Vec3> points_;
    std::vector<vtkSmartPointer<vtkActor>> balls_;
};

} // namespace instructor::viewer
