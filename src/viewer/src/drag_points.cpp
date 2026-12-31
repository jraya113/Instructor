#include "instructor/viewer/drag_points.hpp"

#include <vtkNew.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkSphereSource.h>

#include <cmath>

namespace instructor::viewer {

namespace {

constexpr core::Color kPlain{0.95, 0.55, 0.10};
constexpr core::Color kChosen{0.80, 0.10, 0.10};

} // namespace

DragPoints::DragPoints(vtkRenderer* renderer) : renderer_(renderer) {}

void DragPoints::Show(const std::vector<core::Vec3>& points, double radius, std::optional<std::size_t> chosen) {
    for (const auto& ball : balls_) {
        renderer_->RemoveActor(ball);
    }
    balls_.clear();
    points_ = points;
    const vtkNew<vtkSphereSource> sphere;
    sphere->SetRadius(radius);
    sphere->SetThetaResolution(16);
    sphere->SetPhiResolution(12);
    const vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputConnection(sphere->GetOutputPort());
    // Drawn as if they were in front of all parts, because a connector often covers the last point of its cable.
    constexpr double kToTheFront = -66000.0; // More than the whole depth, in the units of OpenGL
    // VTK has this switch only for the whole program. All parts then move by the same tiny depth, which nobody can see.
    vtkMapper::SetResolveCoincidentTopologyToPolygonOffset();
    mapper->SetRelativeCoincidentTopologyPolygonOffsetParameters(0.0, kToTheFront);
    for (std::size_t i = 0; i < points.size(); ++i) {
        auto ball = vtkSmartPointer<vtkActor>::New();
        ball->SetMapper(mapper);
        ball->SetPosition(points[i].x, points[i].y, points[i].z);
        const auto& color = chosen == i ? kChosen : kPlain;
        ball->GetProperty()->SetColor(color.r, color.g, color.b);
        ball->PickableOff(); // A click beside its middle goes to the part behind it.
        ball->UseBoundsOff(); // "Show the whole model" is about the parts.
        renderer_->AddActor(ball);
        balls_.push_back(ball);
    }
}

void DragPoints::SetShown(bool shown) {
    for (const auto& ball : balls_) {
        ball->SetVisibility(shown ? 1 : 0);
    }
}

core::Vec3 DragPoints::InWindow(const core::Vec3& point) const {
    renderer_->SetWorldPoint(point.x, point.y, point.z, 1.0);
    renderer_->WorldToDisplay();
    const double* place = renderer_->GetDisplayPoint();
    return {place[0], place[1], place[2]};
}

std::optional<std::size_t> DragPoints::At(double x, double y, double reach) const {
    std::optional<std::size_t> best;
    double least = reach;
    for (std::size_t i = 0; i < points_.size(); ++i) {
        const auto place = InWindow(points_[i]);
        if (const double distance = std::hypot(place.x - x, place.y - y); distance <= least) {
            least = distance;
            best = i;
        }
    }
    return best;
}

core::Vec3 DragPoints::Dragged(std::size_t point, double x, double y) const {
    const auto from = points_.at(point);
    renderer_->SetDisplayPoint(x, y, InWindow(from).z);
    renderer_->DisplayToWorld();
    const double* place = renderer_->GetWorldPoint();
    return place[3] == 0.0 ? from : core::Vec3{place[0] / place[3], place[1] / place[3], place[2] / place[3]};
}

} // namespace instructor::viewer
