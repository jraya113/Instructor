#include "instructor/motion/shape_changes.hpp"

#include "test_files.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace instructor::core;
using instructor::flexible::LengthOf;
using instructor::motion::BendableParts;
using instructor::motion::ShapeChanges;

constexpr double kLength = 100.0;
const std::string kCable = "Cable";

/// Lies along x, and starts at the origin
FlexiblePart Straight(FlexibleKind kind = FlexibleKind::Cable) {
    FlexiblePart part;
    part.kind = kind;
    for (int i = 0; i <= 20; ++i) {
        part.line.push_back({i * kLength / 20, 0, 0});
    }
    return part;
}

PartShape Toward(const Point& end) { return {.points = {{0, 0, 0}, end}}; }
const PartShape kUp = Toward({0, 0, 50});    // Shorter than the cable, which goes on
const PartShape kSide = Toward({0, 200, 0}); // Longer than the cable
const PartShape kInstalled{.installed = true};

/// Three steps, in which only the cable matters
Project WithCable() {
    Project project;
    project.flexible[kCable] = Straight();
    for (std::size_t i = 0; i < 3; ++i) {
        project.AddStep(i);
    }
    return project;
}

Vec3 EndAt(const Project& project, std::size_t step, double progress) {
    const auto shapes = ShapeChanges(project, step).ShapesAt(progress);
    const auto found = shapes.find(kCable);
    return found == shapes.end() ? Vec3{kLength, 0, 0} : found->second.line.points.back(); // As in the model
}

void ExpectAt(const Vec3& point, double x, double y, double z) {
    EXPECT_NEAR(point.x, x, 1e-6);
    EXPECT_NEAR(point.y, y, 1e-6);
    EXPECT_NEAR(point.z, z, 1e-6);
}

TEST(ShapeChanges, ArrivesFirstAndThenChangesItsShape) {
    auto project = WithCable();
    project.steps[1].parts = {kCable};
    project.steps[1].shapes[kCable] = {kUp, kSide, kInstalled};
    const ShapeChanges changes(project, 1);
    EXPECT_EQ(changes.Legs(), 3) << "The arrival and two changes";
    EXPECT_NEAR(changes.ArrivalAt(1.0 / 6), 0.5, 1e-9);
    EXPECT_NEAR(changes.ArrivalAt(0.7), 1.0, 1e-9);
    ExpectAt(EndAt(project, 1, 0.0), 0, 0, kLength);
    ExpectAt(EndAt(project, 1, 1.0 / 3), 0, 0, kLength);
    ExpectAt(EndAt(project, 1, 2.0 / 3), 0, kLength, 0);
    ExpectAt(EndAt(project, 1, 1.0), kLength, 0, 0);
    EXPECT_NEAR(LengthOf(changes.ShapesAt(0.5).at(kCable).line.points), kLength, 1e-6);
}

TEST(ShapeChanges, KeepsTheShapeUntilALaterStep) {
    auto project = WithCable();
    project.steps[0].parts = {kCable};
    project.steps[0].shapes[kCable] = {kUp};
    project.steps[2].shapes[kCable] = {kInstalled};
    EXPECT_EQ(ShapeChanges(project, 1).Legs(), 0);
    ExpectAt(EndAt(project, 1, 1.0), 0, 0, kLength);
    EXPECT_EQ(ShapeChanges(project, 2).Legs(), 1);
    ExpectAt(EndAt(project, 2, 0.0), 0, 0, kLength);
    ExpectAt(EndAt(project, 2, 1.0), kLength, 0, 0);

    project.MoveStep(1, 2); // The steps say what happens, wherever they are.
    ExpectAt(EndAt(project, 1, 1.0), kLength, 0, 0);
    ExpectAt(EndAt(project, 2, 1.0), kLength, 0, 0);
}

TEST(ShapeChanges, APartThatWasThereFromTheStartHasItsFirstShape) {
    auto project = WithCable();
    project.steps[1].shapes[kCable] = {kUp, kInstalled};
    ExpectAt(EndAt(project, 0, 1.0), 0, 0, kLength);
    EXPECT_EQ(ShapeChanges(project, 1).Legs(), 1) << "It does not jump to its first shape";
    ExpectAt(EndAt(project, 1, 0.0), 0, 0, kLength);
    ExpectAt(EndAt(project, 2, 0.0), kLength, 0, 0);
}

TEST(ShapeChanges, APartThatCameAsInTheModelStartsFromThere) {
    auto project = WithCable();
    project.steps[0].parts = {kCable};
    project.steps[1].shapes[kCable] = {kUp};
    ExpectAt(EndAt(project, 0, 1.0), kLength, 0, 0);
    EXPECT_EQ(ShapeChanges(project, 1).Legs(), 1);
    ExpectAt(EndAt(project, 1, 0.0), kLength, 0, 0);
    ExpectAt(EndAt(project, 1, 1.0), 0, 0, kLength);
}

TEST(ShapeChanges, SqueezesARing) {
    auto project = WithCable();
    auto& ring = project.flexible[kCable] = {.kind = FlexibleKind::Seal, .up = Point{0, 0, 1}, .closed = true};
    std::vector<Point> smaller;
    for (int i = 0; i <= 40; ++i) {
        const double angle = i * 3.14159265358979 / 20;
        ring.line.push_back({30 * std::cos(angle), 30 * std::sin(angle), 0});
        if (i % 5 == 0 && i < 40) {
            smaller.push_back({28 * std::cos(angle), 28 * std::sin(angle), 20});
        }
    }
    project.steps[0].shapes[kCable] = {{.points = smaller, .squeeze = 1.3}, {.installed = true, .squeeze = 1.3}, kInstalled};
    const ShapeChanges changes(project, 0);
    EXPECT_EQ(changes.Legs(), 2);
    for (const double progress : {0.0, 0.2, 0.5, 0.8}) {
        const auto points = changes.ShapesAt(progress).at(kCable).line.points;
        EXPECT_LT(std::hypot(points.front().x - points.back().x, points.front().y - points.back().y, points.front().z - points.back().z), 1e-6) << progress;
    }
    EXPECT_NEAR(changes.ShapesAt(0.0).at(kCable).line.points[7].z, 20, 0.5);
    EXPECT_NEAR(changes.ShapesAt(0.5).at(kCable).squeeze, 1.3, 1e-9);
    EXPECT_NEAR(changes.ShapesAt(0.75).at(kCable).squeeze, 1.15, 1e-9);
    EXPECT_NEAR(changes.ShapesAt(1.0).at(kCable).squeeze, 1.0, 1e-9);
}

TEST(ShapeChanges, SurvivesWhatMakesNoSense) {
    auto project = WithCable();
    project.flexible["Sheet"] = Straight(FlexibleKind::Sheet); // It does not say which direction stays straight.
    EXPECT_FALSE(BendableParts(project).contains("Sheet"));
    project.steps[0].shapes[kCable] = {{.points = {}}, {.points = {{1, 1, 1}}}};
    project.steps[0].shapes["Nothing"] = {kUp};
    EXPECT_TRUE(ShapeChanges(project, 0).ShapesAt(1.0).empty());
    EXPECT_EQ(ShapeChanges(project, 9).Legs(), 0);
    EXPECT_NEAR(ShapeChanges(project, 9).ArrivalAt(0.0), 1.0, 1e-9);
}

TEST(ShapeChanges, StretchedPartsGetLongerAndThinner) {
    auto project = WithCable();
    auto longer = kUp;
    longer.stretch = 1.44;
    project.steps[0].shapes[kCable] = {kInstalled, longer};
    const ShapeChanges changes(project, 0);
    const auto shape = changes.ShapesAt(1.0).at(kCable);
    EXPECT_NEAR(LengthOf(shape.line.points), 1.44 * kLength, 1e-6);
    EXPECT_NEAR(shape.width, 1.0 / 1.2, 1e-6);
    const auto half = changes.ShapesAt(0.5).at(kCable);
    EXPECT_NEAR(LengthOf(half.line.points), 1.22 * kLength, 1e-6);
    EXPECT_NEAR(changes.ShapesAt(0.0).at(kCable).width, 1.0, 1e-9);
}

TEST(ShapeChanges, ACableCarriesAllPartsOfAConnector) {
    const auto box = instructor::test::Box(1, 1, 1);
    auto project = WithCable();
    project.model.roots = {{kCable, "Cable", box, {}, {}}, {"Plug", "Plug", {}, {}, {{"Plug/Shell", "Shell", box, {}, {}}, {"Plug/Pin", "Pin", box, {}, {}}}}};
    project.flexible[kCable].carries = {{"Plug", 1.0}};
    project.flexible["Other"] = Straight();
    project.flexible["Other"].carries = {{"Plug/Pin", 0.0}};
    const auto carriedBy = [&project](const std::string& cable) { return BendableParts(project).at(cable).carries; };
    EXPECT_EQ(carriedBy(kCable), (std::map<std::string, double>{{"Plug/Pin", 1.0}, {"Plug/Shell", 1.0}}));
    EXPECT_TRUE(carriedBy("Other").empty()) << "A part goes with one cable";
    project.steps[1].parts = {kCable};
    EXPECT_TRUE(carriedBy(kCable).empty()) << "The connector is there first, so the cable is plugged into it";
    project.steps[1].parts = {kCable, "Plug"};
    EXPECT_EQ(carriedBy(kCable).size(), 2U);
    project.steps[1].shapes[kCable] = {kUp, kInstalled};
    EXPECT_EQ(ShapeChanges(project, 1).Moving(), (std::set<std::string>{kCable, "Plug/Pin", "Plug/Shell"}));
    EXPECT_TRUE(ShapeChanges(project, 2).Moving().empty());
    project.steps[1].parts = {kCable};
    project.steps[2].parts = {"Plug"};
    EXPECT_EQ(carriedBy(kCable).size(), 2U) << "It is put on the cable later";
}

} // namespace
