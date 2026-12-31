#include "instructor/viewer/model_painter.hpp"

#include "instructor/core/project.hpp"
#include "window_jpeg.hpp"

#include <vtkCamera.h>
#include <vtkRenderer.h>

#include <algorithm>

namespace instructor::viewer {

namespace {

constexpr int kWidth = 1024;
constexpr int kHeight = 768;

void PlaceCamera(vtkCamera& camera, Side from) {
    camera.SetFocalPoint(0.0, 0.0, 0.0);
    camera.SetViewUp(0.0, 0.0, 1.0);
    switch (from) {
    case Side::Isometric:
        camera.SetPosition(1.0, -1.0, 0.8); // As in a new 3D view
        break;
    case Side::Front:
        camera.SetPosition(0.0, -1.0, 0.0);
        break;
    case Side::Back:
        camera.SetPosition(0.0, 1.0, 0.0);
        break;
    case Side::Left:
        camera.SetPosition(-1.0, 0.0, 0.0);
        break;
    case Side::Right:
        camera.SetPosition(1.0, 0.0, 0.0);
        break;
    case Side::Top:
        camera.SetPosition(0.0, 0.0, 1.0);
        camera.SetViewUp(0.0, 1.0, 0.0);
        break;
    case Side::Bottom:
        camera.SetPosition(0.0, 0.0, -1.0);
        camera.SetViewUp(0.0, 1.0, 0.0);
        break;
    }
}

} // namespace

ModelPainter::ModelPainter(const core::Model& model) : window_(vtkSmartPointer<vtkRenderWindow>::New()) {
    view_.SetModel(model);
    for (const auto* part : core::PartsOf(model)) {
        parts_.insert(part->id);
    }
    auto* renderer = view_.Renderer();
    renderer->GradientBackgroundOff();
    renderer->SetBackground(1.0, 1.0, 1.0);
    window_->SetOffScreenRendering(1);
    window_->SetMultiSamples(8);
    window_->SetSize(kWidth, kHeight);
    window_->AddRenderer(renderer);
}

ModelPainter::~ModelPainter() {
    window_->RemoveRenderer(view_.Renderer());
}

std::string ModelPainter::Picture(const PictureWish& wish) {
    for (const auto& part : parts_) {
        const auto isIn = [&part](const auto& id) { return core::IsInNode(part, id); };
        view_.SetHidden(part, wish.parts && std::ranges::none_of(*wish.parts, isIn));
    }
    view_.SetSeeThrough(wish.seeThrough);
    view_.Select(wish.highlighted);
    view_.SetExplosion(wish.explosion);
    auto* renderer = view_.Renderer();
    if (renderer->VisibleActorCount() == 0) {
        return {};
    }
    PlaceCamera(*renderer->GetActiveCamera(), wish.from);
    if (wish.area) {
        renderer->ResetCamera(wish.area->data());
    } else {
        renderer->ResetCamera();
    }
    renderer->ResetCameraClippingRange();
    window_->Render();
    return JpegOf(window_);
}

} // namespace instructor::viewer
