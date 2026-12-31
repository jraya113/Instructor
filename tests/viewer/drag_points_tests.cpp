#include "instructor/viewer/drag_points.hpp"

#include <gtest/gtest.h>

#include <vtkActorCollection.h>
#include <vtkCamera.h>
#include <vtkNew.h>
#include <vtkRenderWindow.h>
#include <vtkRenderer.h>

namespace {

using instructor::viewer::DragPoints;

/// A window that is never shown. The camera looks along y, from the front, at a square of 200 x 200.
class DragPointsTest : public testing::Test {
protected:
    DragPointsTest() {
        window_->SetSize(400, 400);
        window_->AddRenderer(renderer_);
        auto* camera = renderer_->GetActiveCamera();
        camera->ParallelProjectionOn();
        camera->SetParallelScale(100);
        camera->SetPosition(0, -500, 0);
        camera->SetFocalPoint(0, 0, 0);
        camera->SetViewUp(0, 0, 1);
        camera->SetClippingRange(1, 1000);
    }

    vtkNew<vtkRenderWindow> window_;
    vtkNew<vtkRenderer> renderer_;
};

TEST_F(DragPointsTest, FindsTheClosestPointAndDragsItAcrossTheView) {
    DragPoints points(renderer_);
    points.Show({{0, 20, 0}, {50, -30, 0}}, 3);
    EXPECT_EQ(renderer_->GetActors()->GetNumberOfItems(), 2);
    EXPECT_EQ(points.At(204, 203, 10), 0U); // The middle of the window is at 200, 200, with 2 pixels for 1 mm.
    EXPECT_EQ(points.At(298, 200, 10), 1U);
    EXPECT_FALSE(points.At(250, 200, 10));
    const auto to = points.Dragged(1, 200, 260);
    EXPECT_NEAR(to.x, 0, 0.5);
    EXPECT_NEAR(to.y, -30, 0.5) << "It does not come closer";
    EXPECT_NEAR(to.z, 30, 0.5);
    points.Show({}, 3);
    EXPECT_EQ(renderer_->GetActors()->GetNumberOfItems(), 0);
    EXPECT_FALSE(points.At(200, 200, 10));
}

} // namespace
