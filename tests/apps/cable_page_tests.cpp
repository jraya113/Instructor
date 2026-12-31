#include "cable_page.hpp"

#include "instructor/flexible/drawn_cable.hpp"

#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalSpy>

#include <gtest/gtest.h>

#include <string>

namespace {

using instructor::core::Project;
using instructor::core::Vec3;
using instructor::desktop::CablePage;

template <typename Widget>
Widget& Find(QWidget& page, const char* name) {
    auto* found = page.findChild<Widget*>(QString::fromLatin1(name));
    EXPECT_NE(found, nullptr) << name;
    return *found;
}

/// A page that has drawn one cable of 100 mm and is ready with it
struct CablePageTest : testing::Test {
    CablePageTest() {
        page.SetProject(&project);
        Find<QPushButton>(page, "newCable").click();
        page.AddPlace({0, 0, 0}, {0, 0, 1});
        page.AddPlace({100, 0, 0}, {0, 0, 1});
        page.StopDrawing();
    }

    Project project;
    CablePage page;
};

TEST_F(CablePageTest, ClicksDrawACable) {
    ASSERT_EQ(project.model.roots.size(), 1U);
    EXPECT_EQ(project.model.roots[0].id, page.Cable());
    EXPECT_EQ(project.model.roots[0].name, "Cable 1");
    ASSERT_EQ(page.Points().size(), 2U);
    EXPECT_DOUBLE_EQ(page.Points()[1].z, 3.0) << "It lies on the surface";
    EXPECT_TRUE(Find<QLabel>(page, "cableState").text().contains("100 mm"));
    EXPECT_EQ(Find<QListWidget>(page, "cables").count(), 1);

    page.AddPlace({200, 0, 0}, {});
    EXPECT_EQ(page.Points().size(), 2U) << "The author has stopped drawing";
    Find<QPushButton>(page, "drawCable").click();
    page.AddPlace({200, 0, 3}, {});
    page.AddPlace({200, 0, 3}, {}); // A double click
    EXPECT_EQ(project.flexible.at(page.Cable()).drawn->route.size(), 3U);
}

TEST_F(CablePageTest, ANewCableIsNoPartUntilItsSecondPoint) {
    const std::string first = page.Cable();
    const QSignalSpy chosen(&page, &CablePage::chosen);
    page.NewCable();
    EXPECT_TRUE(page.IsDrawing());
    EXPECT_EQ(page.Cable(), "");
    page.AddPlace({0, 50, 0}, {});
    EXPECT_EQ(page.Points().size(), 1U);
    EXPECT_EQ(project.model.roots.size(), 1U);
    page.StopDrawing();
    EXPECT_TRUE(page.Points().empty()) << "One point is no cable";
    page.NewCable();
    page.AddPlace({0, 50, 0}, {});
    page.AddPlace({90, 50, 0}, {});
    EXPECT_EQ(project.model.roots.size(), 2U);
    EXPECT_NE(page.Cable(), first);
    EXPECT_EQ(chosen.last()[0].toString().toStdString(), page.Cable());
    page.ShowCable(first);
    EXPECT_FALSE(page.IsDrawing()) << "Clicks must not go to the other cable";
    EXPECT_DOUBLE_EQ(page.Points()[1].x, 100.0);
}

TEST_F(CablePageTest, ItsPointsCanBeDraggedAddedAndRemoved) {
    const auto& drawn = project.flexible.at(page.Cable()).drawn;
    const QSignalSpy edited(&page, &CablePage::edited);
    const QSignalSpy changed(&page, &CablePage::cableChanged);
    page.MovePoint(1, {100, 40, 3}, false);
    EXPECT_DOUBLE_EQ(drawn->route[1][1], 40.0);
    EXPECT_DOUBLE_EQ(drawn->route[0][1], 0.0);
    page.MovePoint(1, {100, 50, 3}, true);
    EXPECT_DOUBLE_EQ(drawn->route[0][1], 10.0) << "With Shift, all move";
    EXPECT_EQ(changed.count(), 2) << "The view follows at once";
    EXPECT_EQ(edited.count(), 0);
    page.EndMove();
    EXPECT_EQ(edited.count(), 1);

    page.ChoosePoint(0);
    Find<QPushButton>(page, "addCablePoint").click();
    ASSERT_EQ(drawn->route.size(), 3U);
    EXPECT_DOUBLE_EQ(drawn->route[1][0], 50.0);
    EXPECT_EQ(page.ChosenPoint(), 1U);
    Find<QPushButton>(page, "removeCablePoint").click();
    EXPECT_EQ(drawn->route.size(), 2U);
    page.ChoosePoint(0);
    EXPECT_FALSE(Find<QPushButton>(page, "removeCablePoint").isEnabled()) << "Two have to stay";
}

TEST_F(CablePageTest, SaysWhenABendIsTooTight) {
    auto& state = Find<QLabel>(page, "cableState");
    Find<QPushButton>(page, "drawCable").click();
    page.AddPlace({0, 4, 3}, {});
    EXPECT_TRUE(state.text().contains("too tight")) << state.text().toStdString();
    project.flexible.at(page.Cable()).smallestRadius = 80.0;
    page.MovePoint(2, {150, 60, 3}, false);
    EXPECT_TRUE(state.text().contains("80 mm")) << state.text().toStdString();
}

TEST_F(CablePageTest, ChangesItsThicknessAndNameAndGoes) {
    Find<QDoubleSpinBox>(page, "cableThickness").setValue(12.0);
    EXPECT_DOUBLE_EQ(project.flexible.at(page.Cable()).drawn->diameter, 12.0);
    auto& list = Find<QListWidget>(page, "cables");
    const QSignalSpy lists(&page, &CablePage::cablesChanged);
    list.item(0)->setText("Sensor cable");
    EXPECT_EQ(project.model.roots[0].name, "Sensor cable");
    list.item(0)->setText(" ");
    EXPECT_EQ(list.item(0)->text(), "Sensor cable") << "A part needs a name";
    auto& step = project.AddStep(0);
    step.parts = {page.Cable()};
    Find<QPushButton>(page, "removeCable").click();
    EXPECT_EQ(lists.count(), 2);
    EXPECT_TRUE(project.model.roots.empty());
    EXPECT_TRUE(step.parts.empty());
    EXPECT_EQ(list.count(), 0);
    EXPECT_TRUE(page.Points().empty());
}

} // namespace
