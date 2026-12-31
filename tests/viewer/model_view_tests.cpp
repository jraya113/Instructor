#include "instructor/core/explode.hpp"
#include "instructor/flexible/line.hpp"
#include "instructor/viewer/model_view.hpp"
#include "test_files.hpp"

#include <vtkActor.h>
#include <vtkActorCollection.h>
#include <vtkCamera.h>
#include <vtkMapper.h>
#include <vtkNew.h>
#include <vtkPolyData.h>
#include <vtkProperty.h>
#include <vtkRenderWindow.h>
#include <vtkRenderer.h>
#include <vtkUnsignedCharArray.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

using instructor::core::Model;
using instructor::core::Node;
using instructor::test::Box;
using instructor::core::FullyExploded;
using instructor::viewer::ModelView;

/// A plate with a post on it, together in one assembly, and a lid beside them
Model SmallModel() {
    Node unit{"", "Unit", {}, std::nullopt, {{"", "Plate", Box(100, 100, 10), std::nullopt, {}}, {"", "Post", Box(10, 10, 40, {45, 45, 10}), std::nullopt, {}}}};
    Model model;
    model.roots = {unit, {"", "Lid", Box(60, 60, 5, {20, 20, 50}), std::nullopt, {}}};
    AssignIdsFromNames(model);
    return model;
}

/// Whether this draws the outline of round faces. That is the back of the part.
bool IsOutline(vtkActor& actor) {
    return actor.GetProperty()->GetFrontfaceCulling() != 0;
}

/// The actors of the surfaces, without those of the edges, which take no light, and of the outlines
std::vector<vtkActor*> Surfaces(const ModelView& view) {
    std::vector<vtkActor*> found;
    auto* actors = view.Renderer()->GetActors();
    for (int i = 0; i < actors->GetNumberOfItems(); ++i) {
        if (auto* actor = vtkActor::SafeDownCast(actors->GetItemAsObject(i)); actor->GetProperty()->GetLighting() && !IsOutline(*actor)) {
            found.push_back(actor);
        }
    }
    return found;
}

/// How many parts show their edges now
int EdgesShown(const ModelView& view) {
    int count = 0;
    auto* actors = view.Renderer()->GetActors();
    for (int i = 0; i < actors->GetNumberOfItems(); ++i) {
        auto* actor = vtkActor::SafeDownCast(actors->GetItemAsObject(i));
        count += !actor->GetProperty()->GetLighting() && actor->GetVisibility() ? 1 : 0;
    }
    return count;
}

/// How many parts show the outline of their round faces now
int OutlinesShown(const ModelView& view) {
    int count = 0;
    auto* actors = view.Renderer()->GetActors();
    for (int i = 0; i < actors->GetNumberOfItems(); ++i) {
        auto* actor = vtkActor::SafeDownCast(actors->GetItemAsObject(i));
        count += IsOutline(*actor) && actor->GetVisibility() ? 1 : 0;
    }
    return count;
}

TEST(Explode, MovesPartsAwayFromTheLargest) {
    const auto moves = FullyExploded(SmallModel());
    ASSERT_EQ(moves.size(), 3U);
    const auto& plate = moves.at("Unit/Plate");
    EXPECT_DOUBLE_EQ(plate.x * plate.x + plate.y * plate.y + plate.z * plate.z, 0.0);
    EXPECT_GT(moves.at("Unit/Post").z, 0.0);
    EXPECT_GT(moves.at("Lid").z, moves.at("Unit/Post").z) << "The lid comes off before the post";
}

TEST(Explode, LeavesASinglePartAlone) {
    Model model;
    model.roots = {{"", "Plate", Box(1, 1, 1), std::nullopt, {}}};
    AssignIdsFromNames(model);
    EXPECT_TRUE(FullyExploded(model).empty());
}

TEST(ModelView, HidesAndShowsParts) {
    ModelView view;
    view.SetModel(SmallModel());
    EXPECT_EQ(Surfaces(view).size(), 3U);
    view.SetHidden("Unit", true);
    EXPECT_TRUE(view.IsHidden("Unit/Plate"));
    EXPECT_TRUE(view.IsHidden("Unit/Post"));
    EXPECT_FALSE(view.IsHidden("Lid"));
    view.ShowAll();
    EXPECT_FALSE(view.IsHidden("Unit/Plate"));
}

TEST(ModelView, PartsHaveTheirEdges) {
    ModelView view;
    auto model = SmallModel();
    view.SetModel(model);
    EXPECT_EQ(EdgesShown(view), 3);
    view.SetHidden("Lid", true);
    EXPECT_EQ(EdgesShown(view), 2) << "They go with their part";
    view.ShowAll();
    EXPECT_EQ(EdgesShown(view), 3);
    view.SetPart({"box", "Box", instructor::test::AsMesh(Box(10, 10, 10)), std::nullopt, {}});
    EXPECT_EQ(EdgesShown(view), 4) << "A mesh has edges where its faces meet";
    view.RemovePart("box");
    EXPECT_EQ(EdgesShown(view), 3);
}

TEST(ModelView, RoundPartsHaveAnOutline) {
    const auto pin = spark3d::kernel::KernelAdapter::MakeCylinder(10.0, 50.0);
    ASSERT_TRUE(pin) << pin.error;
    ModelView view;
    view.SetModel(SmallModel());
    EXPECT_EQ(OutlinesShown(view), 0) << "The edges of a box are all there is to see";
    view.SetPart({"pin", "Pin", pin.value, std::nullopt, {}});
    EXPECT_EQ(OutlinesShown(view), 1);
    EXPECT_EQ(EdgesShown(view), 4);
    view.SetSeeThrough({"pin"});
    EXPECT_EQ(OutlinesShown(view), 0) << "It would shine through";
    EXPECT_EQ(EdgesShown(view), 4);
    view.SetSeeThrough({});
    EXPECT_EQ(OutlinesShown(view), 1);
    view.SetHidden("pin", true);
    view.Select({"pin"});
    EXPECT_EQ(OutlinesShown(view), 0) << "A new color does not bring it back";
}

TEST(ModelView, TheOutlineIsBesideThePart) {
    const auto pin = spark3d::kernel::KernelAdapter::MakeCylinder(10.0, 50.0);
    ASSERT_TRUE(pin) << pin.error;
    constexpr int kSize = 200;
    ModelView view;
    view.SetPart({"pin", "Pin", pin.value, instructor::core::Color{1.0, 1.0, 1.0}, {}});
    view.LookFromFront();
    const vtkNew<vtkRenderWindow> window;
    window->SetOffScreenRendering(1);
    window->SetSize(kSize, kSize);
    window->AddRenderer(view.Renderer());
    /// How many dark pixels are left of the pin, at half of its height
    const auto darkPixels = [&](double ratio) {
        view.SetPixelRatio(ratio);
        window->Render();
        const vtkNew<vtkUnsignedCharArray> row;
        window->GetPixelData(0, kSize / 2, kSize / 2, kSize / 2, 0, row);
        int count = 0;
        for (vtkIdType i = 0; i < row->GetNumberOfTuples(); ++i) {
            count += row->GetComponent(i, 0) < 100 ? 1 : 0;
        }
        return count;
    };
    const int normal = darkPixels(1.0);
    EXPECT_GE(normal, 1);
    EXPECT_GT(darkPixels(4.0), normal + 2) << "Wider on a screen with small pixels";
    window->RemoveRenderer(view.Renderer());
}

TEST(ModelView, LooksFromTheFrontAgain) {
    ModelView view;
    view.SetModel(SmallModel());
    const auto first = view.CameraNow();
    view.Turn(0.7, 0.4);
    const auto turned = view.CameraNow();
    EXPECT_NE(turned.position, first.position);
    view.LookFromFront();
    EXPECT_EQ(view.CameraNow().position, first.position);
    EXPECT_EQ(view.CameraNow().up, first.up);
    view.SetCamera(turned);
    EXPECT_EQ(view.CameraNow().position, turned.position);
    EXPECT_EQ(view.CameraNow().focus, turned.focus);
}

TEST(ModelView, ShowsTheEdgesOfMeshesSharp) {
    ModelView view;
    view.SetPart({"box", "Box", instructor::test::AsMesh(Box(10, 10, 10)), std::nullopt, {}});
    auto* shown = vtkPolyData::SafeDownCast(Surfaces(view).back()->GetMapper()->GetInput());
    ASSERT_TRUE(shown);
    EXPECT_EQ(shown->GetNumberOfPoints(), 24) << "Each of the six sides has four points of its own";
}

TEST(ModelView, OnePartCanBeAddedChangedAndRemoved) {
    ModelView view;
    view.SetModel(SmallModel());
    auto* scene = view.Renderer();
    const auto colorOfLast = [&view] { return Surfaces(view).back()->GetProperty()->GetColor()[0]; };
    view.SetPart({"cable", "Cable", Box(10, 10, 100), instructor::core::Color{0.25, 0, 0}, {}});
    EXPECT_EQ(Surfaces(view).size(), 4U);
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[5], 100.0, 1e-6);
    EXPECT_DOUBLE_EQ(colorOfLast(), 0.25);
    view.Select({"cable"});
    const double selected = colorOfLast();
    view.SetPart({"cable", "Cable", Box(10, 10, 120), instructor::core::Color{0.5, 0, 0}, {}});
    EXPECT_EQ(Surfaces(view).size(), 4U) << "In place of the one before";
    EXPECT_NEAR(scene->ComputeVisiblePropBounds()[5], 120.0, 1e-6);
    EXPECT_DOUBLE_EQ(colorOfLast(), selected) << "It is still selected";
    view.Select({});
    EXPECT_DOUBLE_EQ(colorOfLast(), 0.5);
    view.RemovePart("cable");
    EXPECT_EQ(Surfaces(view).size(), 3U);
}

TEST(ModelView, FindsTheSpotUnderTheMouse) {
    ModelView view;
    const vtkNew<vtkRenderWindow> window;
    window->SetOffScreenRendering(1);
    window->SetSize(400, 400);
    window->AddRenderer(view.Renderer());
    Model model;
    model.roots = {{"plate", "Plate", Box(100, 100, 10, {-50, -50, 0}), std::nullopt, {}}, {"cable", "Cable", Box(20, 20, 5, {-10, -10, 10}), std::nullopt, {}}};
    view.SetModel(model);
    auto* camera = view.Renderer()->GetActiveCamera();
    camera->SetFocalPoint(0, 0, 0);
    camera->SetPosition(0, 0, 500);
    camera->SetViewUp(0, 1, 0);
    camera->SetClippingRange(1, 1000);
    const auto top = view.SpotAt(200, 200);
    ASSERT_TRUE(top);
    EXPECT_NEAR(top->place.z, 15.0, 0.01);
    EXPECT_NEAR(top->outward.z, 1.0, 1e-6) << "Towards the user";
    EXPECT_EQ(top->part, "cable");
    const auto below = view.SpotAt(200, 200, "cable");
    ASSERT_TRUE(below);
    EXPECT_NEAR(below->place.z, 10.0, 0.01) << "The cable itself is not in the way";
    EXPECT_TRUE(view.SpotAt(200, 200));
    EXPECT_FALSE(view.SpotAt(2, 2));
}

TEST(ModelView, LooksThroughParts) {
    ModelView view;
    const vtkNew<vtkRenderWindow> window;
    window->SetOffScreenRendering(1);
    window->SetSize(400, 400);
    window->AddRenderer(view.Renderer());
    Model model;
    model.roots = {{"housing", "Housing", Box(100, 100, 100, {-50, -50, -50}), std::nullopt, {}}, {"gear", "Gear", Box(20, 20, 20, {-10, -10, -10}), std::nullopt, {}}};
    view.SetModel(model);
    auto* camera = view.Renderer()->GetActiveCamera();
    camera->SetFocalPoint(0, 0, 0);
    camera->SetPosition(0, 0, 500);
    camera->SetViewUp(0, 1, 0);
    camera->SetClippingRange(1, 1000);
    window->Render(); // As in the apps. PartAt asks the graphics card, and Windows ends the program without a picture.
    EXPECT_EQ(view.PartAt(200, 200), "housing");
    view.SetSeeThrough({"housing"});
    EXPECT_LT(Surfaces(view)[0]->GetProperty()->GetOpacity(), 0.5);
    EXPECT_DOUBLE_EQ(Surfaces(view)[1]->GetProperty()->GetOpacity(), 1.0);
    EXPECT_EQ(view.PartAt(200, 200), "gear") << "The user sees it, so a click means it";
    ASSERT_TRUE(view.SpotAt(200, 200));
    EXPECT_EQ(view.SpotAt(200, 200)->part, "gear");
    EXPECT_EQ(view.PartAt(230, 230), "housing") << "Nothing is behind it there";
    view.Select({"housing"});
    EXPECT_LT(Surfaces(view)[0]->GetProperty()->GetOpacity(), 0.5) << "Also when it is selected";
    view.SetSeeThrough({});
    EXPECT_EQ(view.PartAt(200, 200), "housing");
}

TEST(ModelView, PartsArriveFromOutside) {
    ModelView view;
    view.SetModel(SmallModel());
    const double inPlace = view.Renderer()->ComputeVisiblePropBounds()[5];
    view.SetArrival({{"Lid", {0, 0, 1}}}, 0.0);
    const double away = view.Renderer()->ComputeVisiblePropBounds()[5];
    EXPECT_GT(away, inPlace + 1.0) << "The lid comes from above";
    view.SetArrival({{"Lid", {0, 0, 1}}}, 0.5);
    EXPECT_LT(view.Renderer()->ComputeVisiblePropBounds()[5], away);
    view.SetArrival({{"Unit/Post", {0, 0, 1}}}, 1.0);
    EXPECT_NEAR(view.Renderer()->ComputeVisiblePropBounds()[5], inPlace, 1e-6) << "Others are in their places";
}

TEST(ModelView, AToolComesBehindItsPartAndGoesWithTheModel) {
    ModelView view;
    view.SetModel(SmallModel());
    Model tool;
    tool.roots = {{"", "Tool", Box(5, 5, 20, {40, 40, 55}), std::nullopt, {}}};
    view.SetTools({{tool, "Lid", {0, 0, 1}}});
    EXPECT_EQ(Surfaces(view).size(), 4U);
    EXPECT_NEAR(view.Renderer()->ComputeVisiblePropBounds()[5], 75.0, 0.1) << "It is at work";
    view.SetArrival({{"Lid", {0, 0, 1}}}, 0.5);
    EXPECT_GT(view.Renderer()->ComputeVisiblePropBounds()[5], 80.0);
    view.SetTools({});
    EXPECT_EQ(Surfaces(view).size(), 3U);
    view.SetTools({{tool, "Lid", {0, 0, 1}}});
    view.SetModel(SmallModel());
    EXPECT_EQ(Surfaces(view).size(), 3U);
}

TEST(ModelView, ExplosionStaysInItsRangeAndStartsAgainWithEachModel) {
    ModelView view;
    view.SetModel(SmallModel());
    const double together = view.Renderer()->ComputeVisiblePropBounds()[5];
    view.SetExplosion(3.0);
    EXPECT_DOUBLE_EQ(view.Explosion(), 1.0);
    EXPECT_GT(view.Renderer()->ComputeVisiblePropBounds()[5], together);
    view.SetExplosion(-1.0);
    EXPECT_NEAR(view.Renderer()->ComputeVisiblePropBounds()[5], together, 1e-6);
    view.SetExplosion(1.0);
    view.SetModel(SmallModel());
    EXPECT_DOUBLE_EQ(view.Explosion(), 0.0);
}

TEST(ModelView, BendsAFlexiblePart) {
    using namespace instructor::flexible;
    Model model;
    model.roots = {{"", "Bar", Box(100, 6, 6, {0, -3, -3}), std::nullopt, {}}, {"", "Plate", Box(10, 10, 10, {0, -5, -20}), std::nullopt, {}}};
    AssignIdsFromNames(model);
    ModelView view;
    view.SetModel(model);
    const auto top = [&view] { return view.Renderer()->ComputeVisiblePropBounds()[5]; };
    const auto right = [&view] { return view.Renderer()->ComputeVisiblePropBounds()[1]; };
    ASSERT_NEAR(top(), 3.0, 0.01);

    const auto straight = WithFrames(Evenly({{0, 0, 0}, {100, 0, 0}}, 40, 100));
    const auto upright = WithFrames(Evenly({{0, 0, 0}, {0, 0, 100}}, 40, 100), {.up = {-1, 0, 0}});
    view.SetShapes({{"Bar", {upright}}});
    EXPECT_NEAR(top(), 3.0, 0.01) << "It cannot bend yet";
    view.SetFlexible({{"Bar", {straight}}});
    EXPECT_NEAR(right(), 100.0, 0.01) << "It keeps its shape at first";
    view.SetShapes({{"Bar", {upright}}});
    EXPECT_NEAR(top(), 100.0, 0.01);
    EXPECT_LT(right(), 10.1);
    EXPECT_EQ(EdgesShown(view), 2) << "The edges bend too. Otherwise they would reach further to the right.";
    view.SetShapes({{"Bar", {Between(straight, upright, 0.5)}}});
    EXPECT_GT(top(), 40.0);
    EXPECT_GT(right(), 40.0);
    view.SetShapes({{"Bar", {straight, 1.5}}});
    EXPECT_NEAR(top(), 6.0, 0.01) << "6 high, and a half more from its lower side up";
    view.SetShapes({});
    EXPECT_NEAR(top(), 3.0, 0.01);
    view.SetShapes({{"Bar", {upright}}});
    view.SetPale({{"Bar", {straight}}, {"Plate", {straight}}});
    EXPECT_EQ(Surfaces(view).size(), 3U) << "The plate cannot bend";
    EXPECT_NEAR(top(), 100.0, 0.01);
    EXPECT_NEAR(right(), 100.0, 0.01) << "Both shapes are there";
    view.SetPale({});
    EXPECT_LT(right(), 10.1);
    view.SetHidden("Bar", true);
    view.SetPale({{"Bar", {straight}}});
    EXPECT_EQ(Surfaces(view).size(), 2U);
    view.SetHidden("Bar", false);
    view.SetFlexible({});
    EXPECT_NEAR(top(), 3.0, 0.01) << "The shape of the model is back";
}

TEST(ModelView, APlugIsNarrowInItsHoleWhileItArrives) {
    ModelView view;
    Model model;
    model.roots = {{"plug", "Plug", Box(10, 10, 40, {-5, -5, 0}), std::nullopt, {}}};
    view.SetModel(model);
    instructor::flexible::Bendable plug;
    std::vector<instructor::core::Vec3> line;
    for (int i = 0; i <= 40; ++i) {
        line.push_back({0, 0, static_cast<double>(i)});
    }
    plug.line = instructor::flexible::WithFrames(line);
    plug.neck = {0.5, 0.6, 4.0}; // The hole is from 20 to 24, and 4 wide.
    view.SetFlexible({{"plug", plug}});
    auto* actor = Surfaces(view).back();
    const auto widestIn = [actor](double from, double to) {
        auto* data = vtkPolyData::SafeDownCast(actor->GetMapper()->GetInput());
        double most = 0.0;
        for (vtkIdType i = 0; i < data->GetNumberOfPoints(); ++i) {
            const double* p = data->GetPoint(i);
            const double height = p[2] + actor->GetPosition()[2];
            if (height >= from && height <= to) {
                most = std::max(most, std::hypot(p[0], p[1]));
            }
        }
        return most;
    };
    view.SetArrival({{"plug", {0, 0, 1}}}, 0.0);
    EXPECT_GT(actor->GetPosition()[2], 20.0);
    EXPECT_NEAR(widestIn(-100, 100), std::hypot(5.0, 5.0), 1e-3);
    view.SetArrival({{"plug", {0, 0, 1}}}, 0.3);
    view.SetShapes({}); // As the apps do
    EXPECT_LT(widestIn(20.5, 23.5), 2.01);
    EXPECT_GT(widestIn(-100, 100), 6.9);
}

TEST(ModelView, ACableTakesItsConnectorAlong) {
    ModelView view;
    Model model;
    model.roots = {{"connector", "Connector", Box(10, 4, 4, {100, -2, -2}), std::nullopt, {}}, {"xcable", "Cable", Box(100, 2, 2, {0, -1, -1}), std::nullopt, {}}};
    view.SetModel(model);
    std::vector<instructor::core::Vec3> along;
    std::vector<instructor::core::Vec3> up;
    for (int i = 0; i <= 20; ++i) {
        along.push_back({5.0 * i, 0, 0});
        up.push_back({0, 0, 5.0 * i});
    }
    instructor::flexible::Bendable cable;
    cable.line = instructor::flexible::WithFrames(along);
    cable.carries = {{"connector", 1.0}};
    view.SetFlexible({{"xcable", cable}});
    auto* connector = Surfaces(view).front();
    EXPECT_NEAR(connector->GetBounds()[1], 110.0, 1e-6);
    view.SetShapes({{"xcable", {instructor::flexible::WithFrames(up)}}});
    EXPECT_NEAR(connector->GetBounds()[5], 110.0, 1e-3) << "It is on top of the cable now";
    EXPECT_NEAR(connector->GetBounds()[4], 100.0, 1e-3);
    view.SetArrival({{"connector", {0, 0, 1}}}, 0.5);
    EXPECT_GT(connector->GetBounds()[4], 101.0) << "It also arrives there";
    view.SetArrival({}, 1.0);
    view.SetShapes({});
    EXPECT_NEAR(connector->GetBounds()[1], 110.0, 1e-3);
}

TEST(ModelView, APlugWithAShapeStaysStiff) {
    ModelView view;
    Model model;
    model.roots = {{"plug", "Plug", Box(10, 10, 40, {-5, -5, 0}), std::nullopt, {}}};
    view.SetModel(model);
    instructor::flexible::Bendable plug;
    plug.line = instructor::flexible::WithFrames({{0, 0, 0}, {0, 0, 10}, {0, 0, 20}, {0, 0, 30}, {0, 0, 40}});
    plug.neck = {0.4, 0.8, 4.0};
    view.SetFlexible({{"plug", plug}});
    auto* mapper = Surfaces(view).back()->GetMapper();
    const auto lowestWidth = [mapper] {
        auto* data = vtkPolyData::SafeDownCast(mapper->GetInput());
        double least = 1e9;
        for (vtkIdType i = 0; i < data->GetNumberOfPoints(); ++i) {
            least = std::min(least, std::hypot(data->GetPoint(i)[0], data->GetPoint(i)[1]));
        }
        return least;
    };
    const double own = lowestWidth();
    view.SetShapes({{"plug", {plug.line}}});
    view.SetArrival({{"plug", {0, 0, 1}}}, 0.4);
    EXPECT_NEAR(lowestWidth(), own, 1e-6);
    view.SetShapes({});
    EXPECT_LT(lowestWidth(), own - 0.5);
}

} // namespace
