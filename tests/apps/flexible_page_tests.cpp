#include "flexible_page.hpp"
#include "pulled_mesh.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSignalSpy>
#include <QToolButton>

#include <gtest/gtest.h>

#include <cmath>
#include <string>

namespace {

using namespace instructor::test;
using instructor::core::FlexibleKind;
using instructor::core::Project;
using instructor::desktop::FlexiblePage;

/// A cable, a seal and a cube, and one step
Project FlexibleProject() {
    Project project;
    project.model.roots = {{"", "Cable", {}, std::nullopt, {}}, {"", "Seal", {}, std::nullopt, {}}, {"", "Cube", {}, std::nullopt, {}}};
    AssignIdsFromNames(project.model);
    project.AddStep(0);
    return project;
}

Mesh MeshOfPart(const std::string& part) {
    if (part == "Cable") {
        return Pulled(WithFrames(CableWay()), Round(4));
    }
    if (part == "Seal") {
        return Pulled(WithFrames(RingWay(), {.closed = true}), {{-2.5, -2}, {2.5, -2}, {2.5, 2}, {-2.5, 2}}, true);
    }
    return Pulled(WithFrames({{0, 0, 0}, {20, 0, 0}}), {{-10, -10}, {10, -10}, {10, 10}, {-10, 10}});
}

template <typename Widget>
Widget& Find(QWidget& page, const char* name) {
    auto* found = page.findChild<Widget*>(QString::fromLatin1(name));
    EXPECT_NE(found, nullptr) << name;
    return *found;
}

void Add(FlexiblePage& page, const QString& shape) {
    for (auto* action : Find<QToolButton>(page, "addShape").menu()->actions()) {
        if (action->text() == shape) {
            action->trigger();
            return;
        }
    }
    ADD_FAILURE() << "There is no " << shape.toStdString();
}

QString Problem(FlexiblePage& page) {
    return Find<QLabel>(page, "flexibleProblem").text();
}

TEST(FlexiblePageTest, ACableGetsShapesThatCanBeDragged) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    page.ShowPart("Cable", 0);
    const QSignalSpy bending(&page, &FlexiblePage::bendingChanged);
    const QSignalSpy edited(&page, &FlexiblePage::edited);
    EXPECT_EQ(page.LetBend(std::nullopt), QString());
    EXPECT_EQ(project.flexible.at("Cable").kind, FlexibleKind::Cable);
    EXPECT_EQ(Find<QComboBox>(page, "flexibleKind").currentIndex(), 1);
    EXPECT_EQ(bending.count(), 1);
    EXPECT_FALSE(page.Shown()) << "It has no shape yet";

    Add(page, "Coiled");
    Add(page, "First half in place");
    Add(page, "As in the model");
    auto& shapes = project.steps[0].shapes.at("Cable");
    ASSERT_EQ(shapes.size(), 3U);
    EXPECT_TRUE(shapes[2].installed);
    EXPECT_TRUE(page.Points().empty()) << "The shape of the model stays";
    EXPECT_EQ(edited.count(), 4);

    auto& list = Find<QListWidget>(page, "shapes");
    list.setCurrentRow(1);
    const auto before = page.Points();
    const auto line = page.Shown()->line.points;
    const auto last = before.size() - 1;
    page.MovePoint(last, {before[last].x, before[last].y, before[last].z + 60}, false);
    EXPECT_NEAR(page.Points()[last].z, before[last].z + 60, 1e-9);
    EXPECT_NEAR(page.Points()[0].z, before[0].z, 1e-9);
    EXPECT_NEAR(LengthOf(page.Shown()->line.points), LengthOf(line), 0.02 * LengthOf(line)) << "A cable keeps its length";
    page.MovePoint(0, {before[0].x, before[0].y + 7, before[0].z}, true);
    EXPECT_NEAR(page.Points()[last].y, before[last].y + 7, 1e-9) << "All of it moves";
    EXPECT_EQ(edited.count(), 4) << "Only at the end of the move";
    page.EndMove();
    EXPECT_EQ(edited.count(), 5);

    page.ChoosePoint(last);
    EXPECT_EQ(page.ChosenPoint(), last);
    Find<QPushButton>(page, "addPoint").click();
    EXPECT_EQ(page.Points().size(), before.size() + 1);
    Find<QPushButton>(page, "removePoint").click();
    EXPECT_EQ(page.Points().size(), before.size());
    Find<QPushButton>(page, "shapeUp").click();
    EXPECT_EQ(shapes[1].name, "Coiled");
    EXPECT_EQ(list.currentRow(), 0);
    list.item(0)->setText("First plug in");
    EXPECT_EQ(shapes[0].name, "First plug in");
}

TEST(FlexiblePageTest, ThePointsStayWithACableThatIsTooShort) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    page.ShowPart("Cable", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Cable), QString());
    Add(page, "Straight");
    const auto last = page.Points().size() - 1;
    const auto end = page.Points()[last];
    page.MovePoint(last, {end.x + 200, end.y + 50, end.z}, false);
    page.EndMove();
    EXPECT_LT(Distance(page.Points()[last], page.Shown()->line.points.back()), 1.0) << "It does not float beside the end";
    EXPECT_EQ(Problem(page), QString());
    const auto before = page.Points()[last - 1];
    page.MovePoint(last - 1, {before.x + 900, before.y, before.z}, false);
    page.EndMove();
    EXPECT_TRUE(Problem(page).contains("too short")) << Problem(page).toStdString();
}

TEST(FlexiblePageTest, SaysWhenABendIsTooTight) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    page.ShowPart("Cable", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Cable), QString());
    Add(page, "Coiled"); // Four times as wide as the cable is thick: 32 mm
    EXPECT_EQ(Problem(page), QString());
    Find<QDoubleSpinBox>(page, "smallestRadius").setValue(50);
    EXPECT_TRUE(Problem(page).contains("50 mm")) << Problem(page).toStdString();
    page.ShowPart("Cable", 0);
    Add(page, "Coiled");
    EXPECT_EQ(Problem(page), QString()) << "A new coil is wide enough";
}

TEST(FlexiblePageTest, ASealIsSqueezed) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    page.ShowPart("Seal", 0);
    ASSERT_EQ(page.LetBend(std::nullopt), QString());
    EXPECT_TRUE(project.flexible.at("Seal").closed);
    Add(page, "Not squeezed");
    EXPECT_DOUBLE_EQ(page.Shown()->squeeze, 1.3);
    Find<QDoubleSpinBox>(page, "shapeHeight").setValue(120);
    EXPECT_DOUBLE_EQ(project.steps[0].shapes.at("Seal")[0].squeeze, 1.2);
    Add(page, "As in the model, to change");
    EXPECT_EQ(Problem(page), QString()) << "The points follow the ring closely";
    Find<QPushButton>(page, "removeShape").click();
    Find<QPushButton>(page, "removeShape").click();
    EXPECT_TRUE(project.steps[0].shapes.empty());
}

TEST(FlexiblePageTest, SaysWhenSomeoneElseBendsThePartAtTheSameTime) {
    auto project = FlexibleProject();
    project.AddStep(1);
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    for (const std::size_t step : {0U, 1U}) {
        page.ShowPart("Cable", step);
        if (step == 0) {
            ASSERT_EQ(page.LetBend(FlexibleKind::Cable), QString());
        }
        Add(page, "As in the model");
    }
    EXPECT_EQ(Problem(page), QString()) << "One person does both steps";
    project.steps[0].station = "a";
    project.steps[1].station = "b";
    page.ShowProblem();
    EXPECT_TRUE(Problem(page).contains("Step 1")) << Problem(page).toStdString();
    project.steps[1].after = {project.steps[0].id};
    page.ShowProblem();
    EXPECT_EQ(Problem(page), QString());
}

TEST(FlexiblePageTest, APartThatCannotBendStaysAsItIs) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    EXPECT_FALSE(Find<QComboBox>(page, "flexibleKind").isEnabled()) << "No part is selected";
    page.ShowPart("Cube", 0);
    auto& kind = Find<QComboBox>(page, "flexibleKind");
    kind.setCurrentIndex(1);
    emit kind.activated(1);
    EXPECT_NE(Problem(page), QString());
    EXPECT_EQ(kind.currentIndex(), 0);
    EXPECT_TRUE(project.flexible.empty());
}

TEST(FlexiblePageTest, APlugNeedsNoShapes) {
    auto project = FlexibleProject();
    FlexiblePage page([](const std::string& part) { // The cube is a plug now: two wide ends with a neck between them
        if (part != "Cube") {
            return MeshOfPart(part);
        }
        auto mesh = Pulled(WithFrames({{0, 0, 0}, {4, 0, 0}, {5, 0, 0}, {8, 0, 0}, {9, 0, 0}, {20, 0, 0}}), Round(10));
        for (auto& p : mesh.points) {
            const double width = p.x > 4.5 && p.x < 8.5 ? 0.6 : p.x > 8.5 ? 0.8 : 1.0;
            p.y *= width;
            p.z *= width;
        }
        return mesh;
    });
    page.SetProject(&project);
    page.ShowPart("Cube", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Plug), QString());
    const auto& plug = project.flexible.at("Cube");
    ASSERT_TRUE(plug.neck);
    EXPECT_NEAR(plug.neck->diameter, 12.0, 0.2);
    EXPECT_NEAR(plug.line.back()[0], 0.0, 0.1) << "Its wide end comes last";
    EXPECT_TRUE(Find<QToolButton>(page, "addShape").isHidden() || Find<QToolButton>(page, "addShape").parentWidget()->isHidden());
    EXPECT_NE(page.LetBend(FlexibleKind::Cable), QString()) << "It is too thick for a cable";
    page.ShowPart("Cable", 0);
    EXPECT_TRUE(page.LetBend(FlexibleKind::Plug).contains("no neck"));
}

TEST(FlexiblePageTest, SaysWhenThePartDoesNotEndInItsPlace) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    page.ShowPart("Cable", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Cable), QString());
    const auto& ending = Find<QLabel>(page, "shapeEnding");
    EXPECT_TRUE(ending.isHidden());
    Add(page, "Coiled");
    EXPECT_FALSE(ending.isHidden());
    Add(page, "As in the model");
    EXPECT_TRUE(ending.isHidden());
}

TEST(FlexiblePageTest, StretchesRubber) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart);
    page.SetProject(&project);
    page.ShowPart("Seal", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Seal), QString());
    Add(page, "As in the model");
    auto& length = Find<QDoubleSpinBox>(page, "shapeLength");
    EXPECT_FALSE(length.isEnabled());
    Add(page, "Stretched");
    EXPECT_TRUE(length.isEnabled());
    EXPECT_NEAR(length.value(), 120.0, 1.1);
    EXPECT_NEAR(page.Shown()->width, 1.0 / std::sqrt(1.2), 0.01) << "It gets thinner";
    EXPECT_EQ(Problem(page), QString());
    length.setValue(150);
    EXPECT_NEAR(LengthOf(page.Shown()->line.points), 1.5 * LengthOf(RingWay()), 0.03 * LengthOf(RingWay()));
    page.ShowPart("Cable", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Cable), QString());
    Add(page, "Straight");
    const double before = LengthOf(page.Shown()->line.points);
    length.setValue(130);
    EXPECT_NEAR(LengthOf(page.Shown()->line.points), 1.3 * before, 0.01 * before);
    EXPECT_DOUBLE_EQ(project.steps[0].shapes.at("Cable")[0].stretch, 1.3);
}

TEST(FlexiblePageTest, ACableTakesItsConnectorsAlong) {
    auto project = FlexibleProject();
    FlexiblePage page(MeshOfPart); // The cube is around the start of the cable, and the seal is not at an end.
    page.SetProject(&project);
    page.ShowPart("Seal", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Seal), QString());
    auto& connectors = Find<QToolButton>(page, "connectors");
    EXPECT_TRUE(connectors.isHidden());
    page.ShowPart("Cable", 0);
    ASSERT_EQ(page.LetBend(FlexibleKind::Cable), QString());
    EXPECT_FALSE(connectors.isHidden());
    emit connectors.menu()->aboutToShow();
    QAction* cube = nullptr;
    for (auto* action : connectors.menu()->actions()) {
        EXPECT_FALSE(action->text().startsWith("Cable"));
        cube = action->text().startsWith("Cube") ? action : cube;
    }
    ASSERT_TRUE(cube);
    const QSignalSpy bending(&page, &FlexiblePage::bendingChanged);
    cube->trigger();
    const auto& cable = project.flexible.at("Cable");
    ASSERT_TRUE(cable.carries.contains("Cube"));
    const auto& end = cable.carries.at("Cube") < 0.5 ? cable.line.front() : cable.line.back();
    EXPECT_NEAR(end[0], 0.0, 0.5) << "The cube is around this end";
    EXPECT_EQ(bending.count(), 1);
    EXPECT_TRUE(connectors.text().contains("1"));
    ASSERT_EQ(page.LetBend(FlexibleKind::Cable), QString());
    EXPECT_EQ(cable.carries.size(), 1U) << "They stay when the line is found again";
    emit connectors.menu()->aboutToShow();
    EXPECT_TRUE(connectors.menu()->actions().front()->isChecked());
    connectors.menu()->actions().front()->trigger();
    EXPECT_TRUE(cable.carries.empty());
}

} // namespace
