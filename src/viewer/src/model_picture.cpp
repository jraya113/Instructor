#include "instructor/viewer/model_picture.hpp"

#include "instructor/viewer/model_view.hpp"

#include <vtkBoundingBox.h>
#include <vtkCamera.h>
#include <vtkJPEGWriter.h>
#include <vtkNew.h>
#include <vtkRenderWindow.h>
#include <vtkRenderer.h>
#include <vtkUnsignedCharArray.h>
#include <vtkWindowToImageFilter.h>

#include <algorithm>

namespace instructor::viewer {

namespace {

constexpr double kLong = 2.0; // A model this much longer than wide lies diagonally.
constexpr double kDiagonal = 35.0; // Degrees
constexpr double kMargin = 0.92;
constexpr int kQuality = 90; // In percent

void PlaceCamera(vtkRenderer* renderer) {
    const vtkBoundingBox box(renderer->ComputeVisiblePropBounds());
    const double x = box.GetLength(0);
    const double y = box.GetLength(1);
    const double z = box.GetLength(2);
    auto* camera = renderer->GetActiveCamera();
    camera->SetFocalPoint(0.0, 0.0, 0.0);
    if (z < 0.25 * std::max(x, y)) {
        camera->SetPosition(0.15, -0.6, 1.0); // Flat: seen from above
    } else if (std::max({x, y, z}) < kLong * std::min({x, y, z})) {
        camera->SetPosition(0.5, -1.0, -0.6); // Compact, like a socket: seen from below, where it fits the screw
    } else {
        camera->SetPosition(0.5, -1.0, 0.45);
    }
    camera->SetViewUp(0.0, 0.0, 1.0);
    renderer->ResetCamera();
    if (z > kLong * std::max(x, y)) {
        camera->Roll(90.0 - kDiagonal);
    } else if (x > kLong * std::max(y, z)) {
        camera->Roll(-kDiagonal);
    }
    renderer->ResetCameraScreenSpace(box.IsValid() ? kMargin : 1.0);
}

} // namespace

std::string PictureOf(const core::Model& model, int width, int height) {
    ModelView view;
    view.SetModel(model);
    auto* renderer = view.Renderer();
    if (renderer->VisibleActorCount() == 0) {
        return {};
    }
    renderer->GradientBackgroundOff();
    renderer->SetBackground(1.0, 1.0, 1.0);

    const vtkNew<vtkRenderWindow> window;
    window->SetOffScreenRendering(1);
    window->SetMultiSamples(8);
    window->SetSize(width, height);
    window->AddRenderer(renderer);
    PlaceCamera(renderer);
    window->Render();

    const vtkNew<vtkWindowToImageFilter> image;
    image->SetInput(window);
    image->ReadFrontBufferOff();
    const vtkNew<vtkJPEGWriter> writer;
    writer->SetQuality(kQuality);
    writer->SetInputConnection(image->GetOutputPort());
    writer->WriteToMemoryOn();
    writer->Write();
    auto* bytes = writer->GetResult();
    std::string picture(bytes->GetNumberOfValues() > 0 ? reinterpret_cast<const char*>(bytes->GetPointer(0)) : "", static_cast<std::size_t>(bytes->GetNumberOfValues()));
    window->RemoveRenderer(renderer);
    return picture;
}

} // namespace instructor::viewer
