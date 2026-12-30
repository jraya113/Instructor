#include "instructor/viewer/model_view.hpp"

#include "instructor/core/explode.hpp"
#include "instructor/core/project.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <vtkActor.h>
#include <vtkBoundingBox.h>
#include <vtkCamera.h>
#include <vtkCellArray.h>
#include <vtkFloatArray.h>
#include <vtkLight.h>
#include <vtkMath.h>
#include <vtkNew.h>
#include <vtkPointData.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkPropPicker.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace instructor::viewer {

namespace {

constexpr core::Color kPlain{0.72, 0.76, 0.81};
constexpr core::Color kSelected{0.12, 0.44, 0.90};
constexpr double kArrivalLength = 0.6; // How far away parts start, as a share of the size of the model
constexpr double kFineness = 0.001; // Largest distance of the triangles from the shape, as a share of its size
constexpr double kFinest = 0.01;    // In millimeters

vtkSmartPointer<vtkPolyData> PolygonsOf(const core::Shape& shape) {
    const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(shape);
    if (!box) {
        return nullptr;
    }
    const double size = std::max({box.value.SizeX(), box.value.SizeY(), box.value.SizeZ()});
    const auto mesh = spark3d::io::IoPipeline::TessellateShape(shape, std::max(size * kFineness, kFinest));
    if (!mesh || mesh.value.Empty()) {
        return nullptr;
    }
    const vtkNew<vtkPoints> points;
    for (const auto& p : mesh.value.positions) {
        points->InsertNextPoint(p[0], p[1], p[2]);
    }
    const vtkNew<vtkCellArray> cells;
    for (const auto& t : mesh.value.triangles) {
        cells->InsertNextCell({static_cast<vtkIdType>(t[0]), static_cast<vtkIdType>(t[1]), static_cast<vtkIdType>(t[2])});
    }
    auto data = vtkSmartPointer<vtkPolyData>::New();
    data->SetPoints(points);
    data->SetPolys(cells);
    if (mesh.value.normals.size() == mesh.value.positions.size()) {
        const vtkNew<vtkFloatArray> normals;
        normals->SetNumberOfComponents(3);
        for (const auto& n : mesh.value.normals) {
            normals->InsertNextTuple3(n[0], n[1], n[2]);
        }
        data->GetPointData()->SetNormals(normals);
    }
    return data;
}

} // namespace

ModelView::ModelView() : renderer_(vtkSmartPointer<vtkRenderer>::New()) {
    renderer_->SetBackground(0.86, 0.89, 0.93);
    renderer_->SetBackground2(0.97, 0.98, 0.99);
    renderer_->GradientBackgroundOn();
    // One light at the camera and one above it. With only the first, faces that are seen at a slant are dark.
    for (const auto& [height, strength] : {std::pair{0.0, 0.9}, std::pair{2.0, 0.4}}) {
        const vtkNew<vtkLight> light;
        light->SetLightTypeToCameraLight();
        light->SetPosition(0.0, height, 1.0);
        light->SetIntensity(strength);
        renderer_->AddLight(light);
    }
}

ModelView::~ModelView() = default;

void ModelView::SetModel(const core::Model& model) {
    renderer_->RemoveAllViewProps();
    parts_.clear();
    explosion_ = 0.0;
    const auto moves = core::FullyExploded(model);
    for (const auto* node : PartsOf(model)) {
        const auto triangles = PolygonsOf(node->shape);
        if (!triangles) {
            continue;
        }
        const vtkNew<vtkPolyDataMapper> mapper;
        mapper->SetInputData(triangles);
        Part part;
        part.actor = vtkSmartPointer<vtkActor>::New();
        part.actor->SetMapper(mapper);
        part.color = node->color.value_or(kPlain);
        part.actor->GetProperty()->SetColor(part.color.r, part.color.g, part.color.b);
        part.actor->GetProperty()->SetSpecular(0.2);
        part.actor->GetProperty()->SetSpecularPower(20.0);
        if (const auto move = moves.find(node->id); move != moves.end()) {
            part.move = move->second;
        }
        const double length = std::sqrt(part.move.x * part.move.x + part.move.y * part.move.y + part.move.z * part.move.z);
        part.start = length > 0.0 ? core::Vec3{part.move.x / length, part.move.y / length, part.move.z / length} : core::Vec3{0.0, 0.0, 1.0};
        renderer_->AddActor(part.actor);
        parts_.emplace(node->id, std::move(part));
    }
    vtkBoundingBox all(renderer_->ComputeVisiblePropBounds());
    for (auto& [id, part] : parts_) {
        const double way = kArrivalLength * all.GetMaxLength();
        part.start = {part.start.x * way, part.start.y * way, part.start.z * way};
    }
    auto* camera = renderer_->GetActiveCamera();
    camera->SetFocalPoint(0.0, 0.0, 0.0);
    camera->SetPosition(1.0, -1.0, 0.8);
    camera->SetViewUp(0.0, 0.0, 1.0);
    Fit();
}

void ModelView::SetHidden(const std::string& id, bool hidden) {
    if (const auto part = parts_.find(id); part != parts_.end()) {
        part->second.actor->SetVisibility(hidden ? 0 : 1); // The usual case, and fast in large models
        return;
    }
    for (auto& [partId, part] : parts_) {
        if (core::IsInNode(partId, id)) {
            part.actor->SetVisibility(hidden ? 0 : 1);
        }
    }
}

void ModelView::ShowAll() {
    for (auto& [id, part] : parts_) {
        part.actor->VisibilityOn();
    }
}

bool ModelView::IsHidden(const std::string& partId) const {
    const auto part = parts_.find(partId);
    return part != parts_.end() && part->second.actor->GetVisibility() == 0;
}

void ModelView::Select(const std::set<std::string>& ids) {
    for (auto& [partId, part] : parts_) {
        const bool selected = std::any_of(ids.begin(), ids.end(), [&id = partId](const auto& wanted) { return core::IsInNode(id, wanted); });
        const auto& color = selected ? kSelected : part.color;
        part.actor->GetProperty()->SetColor(color.r, color.g, color.b);
    }
}

void ModelView::SetExplosion(double amount) {
    explosion_ = std::clamp(amount, 0.0, 1.0);
    PlaceParts();
}

void ModelView::SetArrival(const std::set<std::string>& ids, double progress) {
    const double ahead = 1.0 - std::clamp(progress, 0.0, 1.0);
    for (auto& [partId, part] : parts_) {
        const bool arrives = std::any_of(ids.begin(), ids.end(), [&id = partId](const auto& wanted) { return core::IsInNode(id, wanted); });
        part.missing = arrives ? ahead * ahead * ahead : 0.0; // Fast at first, and slow at the end
    }
    PlaceParts();
}

void ModelView::PlaceParts() {
    for (auto& [id, part] : parts_) {
        part.actor->SetPosition(part.move.x * explosion_ + part.start.x * part.missing, part.move.y * explosion_ + part.start.y * part.missing,
                                part.move.z * explosion_ + part.start.z * part.missing);
    }
}

std::string ModelView::PartAt(double x, double y) const {
    const vtkNew<vtkPropPicker> picker;
    if (picker->Pick(x, y, 0.0, renderer_) == 0) {
        return {};
    }
    const auto* actor = picker->GetActor();
    const auto found = std::find_if(parts_.begin(), parts_.end(), [actor](const auto& entry) { return entry.second.actor == actor; });
    return found == parts_.end() ? std::string() : found->first;
}

void ModelView::Turn(double right, double down) {
    constexpr double kDegrees = 180.0; // For a drag over the whole height
    auto* camera = renderer_->GetActiveCamera();
    camera->Azimuth(-right * kDegrees);
    camera->Elevation(down * kDegrees);
    camera->OrthogonalizeViewUp();
    renderer_->ResetCameraClippingRange();
}

void ModelView::Move(double right, double down) {
    constexpr double kHalfTurn = 3.14159265358979323846 / 360.0; // From degrees to half of the angle in radians
    auto* camera = renderer_->GetActiveCamera();
    const double height = 2.0 * camera->GetDistance() * std::tan(camera->GetViewAngle() * kHalfTurn);
    double view[3];
    double up[3];
    double side[3];
    camera->GetDirectionOfProjection(view);
    camera->GetViewUp(up);
    vtkMath::Cross(view, up, side);
    vtkMath::Normalize(side);
    vtkMath::Cross(side, view, up); // At a right angle to the view, unlike the camera's own
    double position[3];
    double focus[3];
    camera->GetPosition(position);
    camera->GetFocalPoint(focus);
    for (int i = 0; i < 3; ++i) {
        const double by = height * (up[i] * down - side[i] * right); // The model follows the finger.
        position[i] += by;
        focus[i] += by;
    }
    camera->SetPosition(position);
    camera->SetFocalPoint(focus);
    renderer_->ResetCameraClippingRange();
}

void ModelView::Zoom(double factor) {
    if (factor > 0.0) {
        renderer_->GetActiveCamera()->Dolly(factor);
        renderer_->ResetCameraClippingRange();
    }
}

void ModelView::Fit() {
    renderer_->ResetCamera();
    renderer_->ResetCameraClippingRange();
}

} // namespace instructor::viewer
