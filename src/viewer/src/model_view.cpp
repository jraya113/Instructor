#include "instructor/viewer/model_view.hpp"

#include "bent_part.hpp"
#include "instructor/core/explode.hpp"
#include "instructor/core/project.hpp"
#include "instructor/core/sharp_edges.hpp"
#include "spark3d/io/io_pipeline.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/mesh_shape.hpp"

#include <vtkActor.h>
#include <vtkBoundingBox.h>
#include <vtkCamera.h>
#include <vtkCellArray.h>
#include <vtkCellPicker.h>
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
    auto mesh = spark3d::io::IoPipeline::TessellateShape(shape, std::max(size * kFineness, kFinest));
    if (!mesh || mesh.value.Empty()) {
        return nullptr;
    }
    if (spark3d::kernel::IsMesh(shape)) { // The faces of other shapes have points of their own already.
        core::SplitAtSharpEdges(mesh.value.positions, mesh.value.normals, mesh.value.triangles);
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

vtkSmartPointer<vtkActor> ActorOf(vtkPolyData* triangles, const core::Color& color) {
    const vtkNew<vtkPolyDataMapper> mapper;
    mapper->SetInputData(triangles);
    auto actor = vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->GetProperty()->SetColor(color.r, color.g, color.b);
    actor->GetProperty()->SetSpecular(0.2);
    actor->GetProperty()->SetSpecularPower(20.0);
    return actor;
}

/// Puts a part where `placement` has it, and `off` further
void Place(vtkActor& actor, const flexible::Placement& placement, const core::Vec3& off) {
    const auto& [turn, shift] = placement;
    const double sine = std::sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z);
    actor.SetOrientation(0.0, 0.0, 0.0);
    if (sine > 0.0) {
        actor.RotateWXYZ(vtkMath::DegreesFromRadians(2.0 * std::atan2(sine, turn.w)), turn.x, turn.y, turn.z);
    }
    actor.SetPosition(shift.x + off.x, shift.y + off.y, shift.z + off.z);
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
    tools_.clear();
    pale_.clear();
    ahead_ = 0.0;
    explosion_ = 0.0;
    const auto moves = core::FullyExploded(model);
    for (const auto* node : PartsOf(model)) {
        Part part;
        part.triangles = PolygonsOf(node->shape);
        if (!part.triangles) {
            continue;
        }
        part.color = node->color.value_or(kPlain);
        part.actor = ActorOf(part.triangles, part.color);
        if (const auto move = moves.find(node->id); move != moves.end()) {
            part.move = move->second;
        }
        renderer_->AddActor(part.actor);
        parts_.emplace(node->id, std::move(part));
    }
    const vtkBoundingBox all(renderer_->ComputeVisiblePropBounds());
    arrivalLength_ = all.IsValid() ? kArrivalLength * all.GetMaxLength() : 0.0;
    LookFromFront();
}

void ModelView::SetPart(const core::Node& node) {
    auto triangles = PolygonsOf(node.shape);
    if (!triangles) {
        return;
    }
    auto& part = parts_[node.id];
    if (part.actor) {
        vtkPolyDataMapper::SafeDownCast(part.actor->GetMapper())->SetInputData(triangles);
    } else {
        part.actor = ActorOf(triangles, kPlain);
        renderer_->AddActor(part.actor);
    }
    part.triangles = std::move(triangles);
    part.bent.reset();
    part.color = node.color.value_or(kPlain);
    Paint(part);
}

void ModelView::RemovePart(const std::string& partId) {
    if (const auto part = parts_.find(partId); part != parts_.end()) {
        renderer_->RemoveActor(part->second.actor);
        parts_.erase(part);
    }
}

void ModelView::UpdateExplosion(const core::Model& model) {
    const auto moves = core::FullyExploded(model);
    for (auto& [id, part] : parts_) {
        const auto move = moves.find(id);
        part.move = move == moves.end() ? core::Vec3{} : move->second;
    }
    PlaceParts();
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
        part.isSelected = selected;
        Paint(part);
    }
}

void ModelView::Paint(const Part& part) {
    const auto& color = part.isSelected ? kSelected : part.color;
    part.actor->GetProperty()->SetColor(color.r, color.g, color.b);
}

void ModelView::SetExplosion(double amount) {
    explosion_ = std::clamp(amount, 0.0, 1.0);
    PlaceParts();
}

void ModelView::SetArrival(const std::map<std::string, core::Vec3>& sides, double progress) {
    ahead_ = 1.0 - std::clamp(progress, 0.0, 1.0);
    for (auto& [id, part] : parts_) {
        const auto side = sides.find(id);
        part.start = side == sides.end() ? core::Vec3{} : side->second;
        part.missing = arrivalLength_ * ahead_ * ahead_ * ahead_; // Fast at first, and slow at the end
    }
    PlaceParts();
}

void ModelView::SetTools(const std::vector<Tool>& tools) {
    for (const auto& tool : tools_) {
        for (const auto& actor : tool.actors) {
            renderer_->RemoveActor(actor);
        }
    }
    tools_.clear();
    for (const auto& tool : tools) {
        ShownTool shown{{}, tool.part, tool.side};
        for (const auto* piece : PartsOf(tool.model)) {
            if (const auto triangles = PolygonsOf(piece->shape)) {
                const auto actor = ActorOf(triangles, piece->color.value_or(kPlain));
                actor->PickableOff(); // A tap goes to the part behind it.
                renderer_->AddActor(actor);
                shown.actors.push_back(actor);
            }
        }
        tools_.push_back(std::move(shown));
    }
    PlaceParts();
}

void ModelView::PlaceParts() {
    for (auto& [id, part] : parts_) {
        Place(*part.actor, part.carried.value_or(flexible::Placement()),
              {part.move.x * explosion_ + part.start.x * part.missing, part.move.y * explosion_ + part.start.y * part.missing,
               part.move.z * explosion_ + part.start.z * part.missing});
        if (part.bent && part.bent->IsPlug()) {
            part.bent->ShowOnTheWay({part.start.x * part.missing, part.start.y * part.missing, part.start.z * part.missing});
        }
    }
    const double missing = arrivalLength_ * ahead_ * ahead_; // Always more than that of the part, so the part is there first
    for (const auto& tool : tools_) {
        const auto held = parts_.find(tool.part);
        const core::Vec3 move = held == parts_.end() ? core::Vec3{} : held->second.move;
        for (const auto& actor : tool.actors) {
            actor->SetPosition(move.x * explosion_ + tool.side.x * missing, move.y * explosion_ + tool.side.y * missing,
                               move.z * explosion_ + tool.side.z * missing);
        }
    }
}

void ModelView::SetFlexible(const std::map<std::string, flexible::Bendable>& parts) {
    for (auto& [id, part] : parts_) {
        const auto found = parts.find(id);
        const bool canBend = found != parts.end() && found->second.line.points.size() > 1;
        if (!canBend && !part.bent) {
            continue;
        }
        if (canBend && part.bent && part.bent->IsLike(found->second)) {
            part.bent->SetCarries(found->second.carries);
            continue;
        }
        part.bent = canBend ? std::make_shared<BentPart>(*part.triangles, found->second) : nullptr;
        vtkPolyDataMapper::SafeDownCast(part.actor->GetMapper())->SetInputData(canBend ? part.bent->Triangles() : part.triangles.Get());
    }
    Carry();
    PlaceParts();
}

void ModelView::Carry() {
    for (auto& [id, part] : parts_) {
        part.carried.reset();
    }
    for (const auto& [id, cable] : parts_) {
        if (!cable.bent) {
            continue;
        }
        for (const auto& [carried, place] : cable.bent->Carries()) {
            if (const auto part = parts_.find(carried); part != parts_.end()) {
                part->second.carried = flexible::CarriedBy(cable.bent->AtRest(), cable.bent->Now(), place);
            }
        }
    }
}

void ModelView::SetShapes(const std::map<std::string, flexible::BentShape>& shapes) {
    for (auto& [id, part] : parts_) {
        if (!part.bent) {
            continue;
        }
        const auto shape = shapes.find(id);
        if (part.bent->IsPlug()) {
            part.bent->SetStiff(shape != shapes.end()); // Otherwise its shape follows from its arrival.
            continue;
        }
        if (shape != shapes.end() && shape->second.line.points.size() == part.bent->AtRest().points.size()) {
            part.bent->Show(shape->second);
        } else {
            part.bent->Show({part.bent->AtRest()});
        }
    }
    Carry();
    PlaceParts();
}

void ModelView::SetPale(const std::map<std::string, flexible::BentShape>& shapes) {
    constexpr double kOpacity = 0.3;
    for (const auto& actor : pale_) {
        renderer_->RemoveActor(actor);
    }
    pale_.clear();
    const auto addPale = [this](vtkPolyData* triangles, const core::Color& color, const flexible::Placement& placement) {
        const auto actor = ActorOf(triangles, color);
        actor->GetProperty()->SetOpacity(kOpacity);
        actor->PickableOff();
        Place(*actor, placement, {});
        renderer_->AddActor(actor);
        pale_.push_back(actor);
    };
    for (const auto& [id, shape] : shapes) {
        const auto part = parts_.find(id);
        if (part == parts_.end() || IsHidden(id) || !part->second.bent || shape.line.points.size() != part->second.bent->AtRest().points.size()) {
            continue;
        }
        addPale(part->second.bent->CopyIn(shape), part->second.color, {});
        for (const auto& [carried, place] : part->second.bent->Carries()) {
            if (const auto stiff = parts_.find(carried); stiff != parts_.end() && !IsHidden(carried)) {
                addPale(stiff->second.triangles, stiff->second.color, flexible::CarriedBy(part->second.bent->AtRest(), shape.line, place));
            }
        }
    }
}

flexible::Mesh ModelView::MeshOf(const std::string& partId) const {
    const auto part = parts_.find(partId);
    return part == parts_.end() ? flexible::Mesh{} : MeshFrom(*part->second.triangles);
}

std::string ModelView::PartAt(double x, double y) const {
    const vtkNew<vtkPropPicker> picker;
    if (picker->Pick(x, y, 0.0, renderer_) == 0) {
        return {};
    }
    return PartOf(picker->GetActor());
}

std::string ModelView::PartOf(const vtkActor* actor) const {
    const auto found = std::find_if(parts_.begin(), parts_.end(), [actor](const auto& entry) { return entry.second.actor == actor; });
    return found == parts_.end() ? std::string() : found->first;
}

std::optional<ModelView::Spot> ModelView::SpotAt(double x, double y, const std::string& without) const {
    const auto skipped = parts_.find(without);
    if (skipped != parts_.end()) {
        skipped->second.actor->PickableOff();
    }
    const vtkNew<vtkCellPicker> picker;
    constexpr double kTolerance = 0.0005; // As a share of the window, so that thin edges are not missed
    picker->SetTolerance(kTolerance);
    const bool isHit = picker->Pick(x, y, 0.0, renderer_) != 0;
    if (skipped != parts_.end()) {
        skipped->second.actor->PickableOn();
    }
    if (!isHit) {
        return std::nullopt;
    }
    double place[3];
    double normal[3];
    double view[3];
    picker->GetPickPosition(place);
    picker->GetPickNormal(normal);
    renderer_->GetActiveCamera()->GetDirectionOfProjection(view);
    const double side = vtkMath::Dot(normal, view) > 0.0 ? -1.0 : 1.0; // Some CAD files have faces that are inside out.
    return Spot{{place[0], place[1], place[2]}, {normal[0] * side, normal[1] * side, normal[2] * side}, PartOf(picker->GetActor())};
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

void ModelView::LookFromFront() {
    auto* camera = renderer_->GetActiveCamera();
    camera->SetFocalPoint(0.0, 0.0, 0.0);
    camera->SetPosition(1.0, -1.0, 0.8);
    camera->SetViewUp(0.0, 0.0, 1.0);
    Fit();
}

ModelView::Camera ModelView::CameraNow() const {
    Camera now;
    auto* camera = renderer_->GetActiveCamera(); // VTK has no const getters.
    camera->GetPosition(now.position.data());
    camera->GetFocalPoint(now.focus.data());
    camera->GetViewUp(now.up.data());
    return now;
}

void ModelView::SetCamera(const Camera& wanted) {
    auto* camera = renderer_->GetActiveCamera();
    camera->SetPosition(wanted.position.data());
    camera->SetFocalPoint(wanted.focus.data());
    camera->SetViewUp(wanted.up.data());
    renderer_->ResetCameraClippingRange();
}

void ModelView::Fit() {
    renderer_->ResetCamera();
    renderer_->ResetCameraClippingRange();
}

} // namespace instructor::viewer
