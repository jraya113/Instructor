#include "main_window.hpp"
#include "view_widget.hpp"
#include "test_files.hpp"

#include <QApplication>
#include <QSignalSpy>
#include <QSurfaceFormat>
#include <QTest>

#include <vtkCamera.h>
#include <vtkRenderer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <gtest/gtest.h>

namespace {

using instructor::core::Vec3;
using instructor::desktop::ViewWidget;

/// The 3D view in a real window, with one point to drag in its middle
class View : public ::testing::Test {
protected:
    void SetUp() override {
        instructor::core::Model model;
        model.roots = {{"", "Cube", instructor::test::Box(20, 20, 20), std::nullopt, {}}};
        AssignIdsFromNames(model);
        view_.resize(400, 300);
        view_.View().SetModel(model);
        view_.show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&view_));
        view_.View().Fit();
        std::array<double, 3> middle{};
        Camera().GetFocalPoint(middle.data());
        view_.Points().Show({Vec3{middle[0], middle[1], middle[2]}}, 1.0);
        view_.Redraw();
        QObject::connect(&view_, &ViewWidget::pointDragged, &view_, [this](std::size_t, const Vec3&, bool all) { all_ = all; });
    }
    vtkCamera& Camera() { return *view_.View().Renderer()->GetActiveCamera(); }
    /// Everything about the camera that turning or sliding changes
    std::array<double, 6> Look() {
        std::array<double, 6> look{};
        Camera().GetPosition(look.data());
        Camera().GetFocalPoint(look.data() + 3);
        return look;
    }
    void Drag(const QPoint& from, const QPoint& to, Qt::KeyboardModifiers keys = {}) {
        QTest::mousePress(&view_, Qt::LeftButton, keys, from);
        const QPointF at(to);
        QMouseEvent move(QEvent::MouseMove, at, view_.mapToGlobal(at), Qt::NoButton, Qt::LeftButton, keys);
        QApplication::sendEvent(&view_, &move);
        QTest::mouseRelease(&view_, Qt::LeftButton, keys, to);
    }

    ViewWidget view_;
    bool all_ = false;
};

TEST_F(View, ShowsTheWholeModelAlsoWhenItGetsNarrow) {
    const auto distance = [this] { return Camera().GetDistance(); };
    view_.resize(400, 400);
    QCoreApplication::processEvents();
    const double before = distance();
    view_.resize(200, 400);
    QCoreApplication::processEvents();
    EXPECT_NEAR(distance(), 2 * before, 0.01 * before) << "Half as wide, so twice as far away";
    view_.resize(600, 400);
    QCoreApplication::processEvents();
    EXPECT_NEAR(distance(), before, 0.01 * before) << "There is room again";
}

TEST_F(View, StandsStillWhileAPointIsDragged) {
    const QSignalSpy dragged(&view_, &ViewWidget::pointDragged);
    const QSignalSpy dropped(&view_, &ViewWidget::pointDropped);
    const auto before = Look();
    Drag({200, 150}, {260, 100});
    EXPECT_EQ(dragged.count(), 1);
    EXPECT_FALSE(all_);
    EXPECT_EQ(Look(), before);

    Drag({200, 150}, {260, 100}, Qt::ShiftModifier);
    EXPECT_EQ(dragged.count(), 2);
    EXPECT_TRUE(all_);
    EXPECT_EQ(dropped.count(), 2);
    EXPECT_EQ(Look(), before);
}

TEST_F(View, TurnsWhenTheDragStartsBesideThePoint) {
    const QSignalSpy dragged(&view_, &ViewWidget::pointDragged);
    const auto before = Look();
    Drag({60, 60}, {120, 100});
    EXPECT_EQ(dragged.count(), 0);
    EXPECT_NE(Look(), before);
}

TEST_F(View, AClickCanGiveAPlaceOnTheModel) {
    const QSignalSpy parts(&view_, &ViewWidget::partClicked);
    const QSignalSpy places(&view_, &ViewWidget::placeClicked);
    view_.Points().Show({}, 1.0);
    view_.SetPicksPlaces(true);
    QTest::mouseClick(&view_, Qt::LeftButton, {}, {200, 150});
    ASSERT_EQ(places.count(), 1);
    EXPECT_EQ(parts.count(), 0);
    const auto place = places[0][0].value<Vec3>();
    const double farthest = std::max({std::abs(place.x - 10), std::abs(place.y - 10), std::abs(place.z - 10)});
    EXPECT_NEAR(farthest, 10.0, 0.1) << "On the surface of the cube, not inside";
    QTest::mouseClick(&view_, Qt::LeftButton, {}, {3, 3});
    EXPECT_EQ(places.count(), 1) << "Beside the model, there is no distance to go by yet";
    view_.Points().Show({place}, 1.0);
    QTest::mouseClick(&view_, Qt::LeftButton, {}, {3, 3});
    EXPECT_EQ(places.count(), 2);
    view_.SetPicksPlaces(false);
    QTest::mouseClick(&view_, Qt::LeftButton, {}, {60, 60});
    EXPECT_EQ(parts.count(), 1);
}

/// Whether a picture shows a part in the color of new parts
bool HasBlue(const QImage& picture) {
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            const QColor color = picture.pixelColor(x, y);
            if (color.blue() > 100 && color.blue() > 2 * color.red()) {
                return true;
            }
        }
    }
    return false;
}

TEST(Pictures, ShowTheStepsAsOperatorDoesHoweverTheViewIsTurned) {
    using instructor::desktop::PictureView;
    instructor::core::Project project;
    project.model.roots = {{"", "Plate", instructor::test::Box(50, 50, 5), std::nullopt, {}},
                           {"", "Post", instructor::test::Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    project.AddStep(0).parts = {"Post"};
    project.AddStep(1);
    instructor::desktop::MainWindow window;
    window.resize(1000, 700);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    window.ShowProject(project, {});
    const auto usual = window.ModelIn({0, 1}, PictureView::AsOpened, true);
    ASSERT_EQ(usual.size(), 3U);
    EXPECT_TRUE(HasBlue(usual[0])) << "The post is new";
    EXPECT_FALSE(HasBlue(usual[1])) << "It is there already";
    EXPECT_FALSE(HasBlue(usual[2])) << "The finished product";

    auto& view = window.findChild<ViewWidget*>()->View();
    auto turned = view.CameraNow();
    turned.up = {0, 0, -1}; // Upside down
    turned.position[2] = -turned.position[2];
    view.SetCamera(turned);
    view.SetExplosion(0.5);
    EXPECT_EQ(window.ModelIn({0, 1}, PictureView::AsOpened, true), usual);
    EXPECT_NE(window.ModelIn({0, 1}, PictureView::AsShown, true), usual);
    EXPECT_EQ(view.CameraNow().position, turned.position) << "The author still sees the same";
    EXPECT_EQ(view.CameraNow().up, turned.up);
    EXPECT_DOUBLE_EQ(view.Explosion(), 0.5);
}

} // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    QSurfaceFormat::setDefaultFormat(ViewWidget::defaultFormat());
    const QApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
