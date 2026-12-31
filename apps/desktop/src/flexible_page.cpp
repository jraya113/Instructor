#include "flexible_page.hpp"

#include "drag_route.hpp"
#include "instructor/flexible/ready_shapes.hpp"
#include "instructor/flexible/suggestion.hpp"
#include "instructor/motion/shape_changes.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGuiApplication>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace instructor::desktop {

namespace {

using core::FlexibleKind;
using core::PartShape;
using core::Vec3;

constexpr std::array kKinds{FlexibleKind::Cable, FlexibleKind::Sheet, FlexibleKind::Seal, FlexibleKind::Plug}; // In the order of the box, behind "Does not bend"
constexpr std::array kAxes{Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};                   // Behind "Automatic"

template <typename Values, typename Value>
int IndexIn(const Values& values, const Value& value) {
    return static_cast<int>(std::ranges::find(values, value) - values.begin());
}

} // namespace

void FlexiblePage::SetProject(core::Project* project) {
    project_ = project;
    ShowPart({}, std::nullopt);
}

void FlexiblePage::ShowPart(const std::string& part, std::optional<std::size_t> step) {
    part_ = part;
    step_ = step;
    chosen_.reset();
    problem_->clear();
    Fill();
}

core::FlexiblePart* FlexiblePage::Flexible() const {
    if (!project_) {
        return nullptr;
    }
    const auto found = project_->flexible.find(part_);
    return found == project_->flexible.end() ? nullptr : &found->second;
}

std::vector<PartShape>* FlexiblePage::Shapes() const {
    if (!project_ || !step_ || *step_ >= project_->steps.size()) {
        return nullptr;
    }
    auto& all = project_->steps[*step_].shapes;
    const auto found = all.find(part_);
    return found == all.end() ? nullptr : &found->second;
}

PartShape* FlexiblePage::Selected() const {
    auto* shapes = Shapes();
    const int row = shapes_->currentRow();
    return shapes && row >= 0 && row < static_cast<int>(shapes->size()) ? &(*shapes)[static_cast<std::size_t>(row)] : nullptr;
}

QString FlexiblePage::LetBend(std::optional<FlexibleKind> kind) {
    if (!project_ || part_.empty()) {
        return tr("Select one part first.");
    }
    const int axis = across_->currentIndex() - 1;
    const auto across = axis >= 0 ? std::optional(kAxes[static_cast<std::size_t>(axis)]) : std::nullopt;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor); // Long cables in fine detail take a moment.
    auto found = flexible::SuggestFlexible(meshOf_(part_), kind, across);
    QGuiApplication::restoreOverrideCursor();
    if (!found) {
        return QString::fromStdString(found.error);
    }
    if (const auto* before = Flexible()) {
        found.value.smallestRadius = before->smallestRadius;
        if (found.value.kind == FlexibleKind::Cable) {
            found.value.carries = before->carries;
        }
    }
    project_->flexible[part_] = std::move(found.value);
    Fill();
    emit bendingChanged();
    emit edited();
    return {};
}

void FlexiblePage::LetNotBend() {
    if (Flexible()) {
        project_->flexible.erase(part_);
        Fill();
        emit bendingChanged();
        emit edited();
    }
}

void FlexiblePage::ChooseKind() {
    const int kind = kind_->currentIndex() - 1;
    if (kind < 0) {
        LetNotBend();
        return;
    }
    if (const auto problem = LetBend(kKinds[static_cast<std::size_t>(kind)]); !problem.isEmpty()) {
        Fill(); // Back to the kind that it still has
        problem_->setText(problem);
    }
}

void FlexiblePage::Fill() {
    const auto* part = Flexible();
    const auto* node = project_ ? core::FindNode(project_->model, part_) : nullptr;
    const bool isPlug = part && part->kind == FlexibleKind::Plug;
    name_->setText(node ? QString::fromStdString(node->name) : tr("Select one part to say how it bends."));
    plugHelp_->setVisible(isPlug);
    FillConnectors();
    kind_->setEnabled(node && !(part && part->drawn)); // A drawn cable is always a cable.
    kind_->setCurrentIndex(part ? IndexIn(kKinds, part->kind) + 1 : 0);
    across_->setVisible(isPlug || (part && part->kind == FlexibleKind::Sheet));
    const QStringList axes = isPlug ? QStringList{tr("Axis: automatic"), tr("Axis along X"), tr("Axis along Y"), tr("Axis along Z")}
                                    : QStringList{tr("Straight along: automatic"), tr("Straight along X"), tr("Straight along Y"), tr("Straight along Z")};
    for (int i = 0; i < across_->count(); ++i) {
        across_->setItemText(i, axes[i]);
    }
    smallest_->setEnabled(part && !isPlug);
    {
        const QSignalBlocker quiet(smallest_);
        smallest_->setValue(part ? part->smallestRadius : 0.0);
    }
    thickness_ = part ? flexible::ThicknessOf(meshOf_(part_), *part) : 0.0;
    details_->setVisible(part && !isPlug && step_);
    FillMenu();
    FillShapes(0);
}

void FlexiblePage::FillMenu() {
    auto* menu = add_->menu();
    menu->clear();
    const auto* part = Flexible();
    if (!part) {
        return;
    }
    const auto bendable = motion::BendableParts(*project_);
    const auto rest = bendable.find(part_);
    if (rest == bendable.end()) {
        return;
    }
    const auto line = rest->second.line;
    const auto add = [this, menu](const QString& name, std::vector<Vec3> points) {
        menu->addAction(name, this, [this, name, points = std::move(points)] { AddPoints(name, points); });
    };
    menu->addAction(tr("As in the model"), this, [this] { AddShape({.name = tr("Installed").toStdString(), .installed = true}); });
    if (part->kind == FlexibleKind::Seal) {
        menu->addAction(tr("Not squeezed"), this, [this] { AddShape({.name = tr("Not squeezed").toStdString(), .installed = true, .squeeze = 1.3}); });
    }
    if (part->closed) {
        constexpr int kPoints = 16;
        auto points = flexible::Evenly(line.points, kPoints, flexible::LengthOf(line.points));
        points.pop_back(); // It is the first one again.
        add(tr("As in the model, to change"), std::move(points));
        constexpr double kWider = 1.2; // Enough to see it, and not too much for rubber
        add(tr("Stretched"), flexible::Widened(line, kWider));
        return;
    }
    // Wide enough also near the ends of the curve, see ready_shapes.hpp
    const double radius = std::max(1.5 * part->smallestRadius, (part->kind == FlexibleKind::Sheet ? 2.0 : 4.0) * thickness_);
    const double space = 1.15 * thickness_;
    add(tr("As in the model, to change"), flexible::InPlaceUpTo(line, 1.0));
    if (part->kind == FlexibleKind::Sheet) {
        add(tr("Flat"), flexible::Straight(line));
        add(tr("Rolled"), flexible::Rolled(line, radius, space));
    } else {
        add(tr("Straight"), flexible::Straight(line));
        add(tr("Coiled"), flexible::Coiled(line, radius, space));
    }
    add(tr("First half in place"), flexible::InPlaceUpTo(line, 0.5));
    menu->addAction(tr("The same as the selected one"), this, [this] {
        if (const auto* shape = Selected()) {
            AddShape(PartShape(*shape));
        }
    });
}

void FlexiblePage::FillShapes(int current) {
    {
        const QSignalBlocker quiet(shapes_);
        shapes_->clear();
        if (const auto* shapes = Shapes()) {
            for (const auto& shape : *shapes) {
                auto* item = new QListWidgetItem(QString::fromStdString(shape.name), shapes_);
                item->setFlags(item->flags() | Qt::ItemIsEditable);
            }
        }
        shapes_->setCurrentRow(std::min(current, shapes_->count() - 1));
    }
    ShowSelected();
}

int FlexiblePage::ChosenShape() const {
    return shapes_->currentRow();
}

void FlexiblePage::ChooseShape(int shape) {
    if (shape >= 0 && shapes_->count() > 0) {
        shapes_->setCurrentRow(std::min(shape, shapes_->count() - 1));
    }
}

void FlexiblePage::ShowSelected() {
    const auto* shape = Selected();
    const int row = shapes_->currentRow();
    remove_->setEnabled(shape != nullptr);
    up_->setEnabled(shape && row > 0);
    down_->setEnabled(shape && row + 1 < shapes_->count());
    addPoint_->setEnabled(shape && !shape->installed);
    removePoint_->setEnabled(shape && chosen_ && shape->points.size() > 2);
    height_->setEnabled(shape != nullptr);
    held_->setEnabled(shape != nullptr);
    {
        const QSignalBlocker quiet(height_);
        height_->setValue(shape ? shape->squeeze * 100.0 : 100.0);
    }
    held_->setCurrentIndex(shape ? static_cast<int>(std::lround(std::clamp(shape->held, 0.0, 1.0) * 2.0)) : 0);
    ShowProblem();
    emit shownChanged();
}

void FlexiblePage::ShowProblem() {
    ShowLength();
    const auto* shapes = Shapes();
    ending_->setVisible(shapes && !shapes->empty() && !(shapes->back().installed && shapes->back().squeeze == 1.0));
    QStringList problems;
    if (const auto problem = ProblemOfShape(); !problem.isEmpty()) {
        problems << problem;
    }
    if (const auto problem = ProblemOfStep(); !problem.isEmpty()) {
        problems << problem;
    }
    problem_->setText(problems.join(QLatin1Char('\n')));
}

QString FlexiblePage::ProblemOfShape() const {
    const auto* part = Flexible();
    const auto shown = Shown();
    if (!part || !shown) {
        return {};
    }
    constexpr double kDoubt = 0.9; // See TightestBend
    if (const double radius = flexible::TightestBend(shown->line.points); radius < kDoubt * part->smallestRadius) {
        return tr("This shape has a bend of %1 mm. At least %2 mm are allowed.").arg(radius, 0, 'f', 0).arg(part->smallestRadius, 0, 'f', 0);
    }
    const auto points = Points();
    if (!part->closed && points.size() > 2) {
        const std::vector<Vec3> others(points.begin(), points.end() - 1);
        if (flexible::LengthOf(flexible::Smooth(others)) >= flexible::LengthOf(shown->line.points)) {
            return tr("The part is too short to reach its last points. Move the points closer together, or remove one.");
        }
    }
    if (part->closed) {
        std::vector<Vec3> rest;
        std::ranges::transform(part->line, std::back_inserter(rest), Vec3Of);
        const double change = flexible::LengthOf(shown->line.points) / flexible::LengthOf(rest) - 1.0;
        if (constexpr double kMuch = 0.03; change < -kMuch) { // It can be longer, because rubber stretches.
            return tr("The ring is %1 % shorter here than in the model.").arg(std::lround(-change * 100.0));
        }
    }
    return {};
}

QString FlexiblePage::ProblemOfStep() const {
    if (!Shapes() || !Flexible()) {
        return {};
    }
    for (std::size_t i = 0; i < project_->steps.size(); ++i) {
        if (project_->steps[i].shapes.contains(part_) && project_->MayRunTogether(*step_, i)) {
            return tr("Step %1 also bends this part, and someone else may do it at the same time. Let one of the steps wait for the other.").arg(i + 1);
        }
    }
    return {};
}

void FlexiblePage::AddPoints(const QString& name, const std::vector<Vec3>& points) {
    PartShape shape{.name = name.toStdString()};
    std::ranges::transform(points, std::back_inserter(shape.points), PointOf);
    AddShape(std::move(shape));
}

void FlexiblePage::AddShape(PartShape shape) {
    if (!project_ || !step_ || *step_ >= project_->steps.size()) {
        return;
    }
    auto& shapes = project_->steps[*step_].shapes[part_];
    const int at = shapes_->currentRow() + 1; // Behind the selected one
    shapes.insert(shapes.begin() + at, std::move(shape));
    chosen_.reset();
    FillShapes(at);
    emit edited();
}

void FlexiblePage::RemoveShape() {
    auto* shapes = Shapes();
    if (!Selected()) {
        return;
    }
    const int row = shapes_->currentRow();
    shapes->erase(shapes->begin() + row);
    if (shapes->empty()) {
        project_->steps[*step_].shapes.erase(part_);
    }
    chosen_.reset();
    FillShapes(row);
    emit edited();
}

void FlexiblePage::MoveShape(int by) {
    auto* shapes = Shapes();
    const int row = shapes_->currentRow();
    if (!Selected() || row + by < 0 || row + by >= static_cast<int>(shapes->size())) {
        return;
    }
    std::swap((*shapes)[static_cast<std::size_t>(row)], (*shapes)[static_cast<std::size_t>(row + by)]);
    FillShapes(row + by);
    emit edited();
}

std::optional<flexible::BentShape> FlexiblePage::Shown() const {
    const auto* shape = Selected();
    const auto* part = Flexible();
    if (!shape || !part) {
        return std::nullopt;
    }
    const auto bendable = motion::BendableParts(*project_);
    const auto rest = bendable.find(part_);
    return rest == bendable.end() ? std::nullopt : motion::BentShapeOf(*shape, *part, rest->second);
}

std::vector<Vec3> FlexiblePage::Points() const {
    std::vector<Vec3> points;
    if (const auto* shape = Selected(); shape && Flexible() && !shape->installed) {
        std::ranges::transform(shape->points, std::back_inserter(points), Vec3Of);
    }
    return points;
}

double FlexiblePage::PointSize() const {
    return 0.65 * thickness_;
}

void FlexiblePage::ChoosePoint(std::size_t point) {
    if (const auto* shape = Selected(); shape && point < shape->points.size()) {
        chosen_ = point;
        ShowSelected();
    }
}

void FlexiblePage::MovePoint(std::size_t point, const Vec3& to, bool all) {
    auto* shape = Selected();
    if (!shape || shape->installed || point >= shape->points.size()) {
        return;
    }
    chosen_ = point;
    MovePointTo(shape->points, point, to, all);
    removePoint_->setEnabled(shape->points.size() > 2);
    ShowProblem();
    emit shownChanged();
}

void FlexiblePage::EndMove() {
    PullEndBack();
    emit edited();
}

void FlexiblePage::PullEndBack() {
    auto* shape = Selected();
    const auto* part = Flexible();
    if (!shape || !part || part->closed || shape->installed || shape->points.size() < 2) {
        return;
    }
    constexpr int kRounds = 3; // Another end also changes the curve a little.
    for (int round = 0; round < kRounds; ++round) {
        const auto shown = Shown();
        if (!shown) {
            return;
        }
        constexpr double kEnough = 1.001;
        const double length = flexible::LengthOf(shown->line.points);
        auto points = Points();
        if (flexible::LengthOf(flexible::Smooth(points)) <= kEnough * length) {
            break;
        }
        points.pop_back();
        if (flexible::LengthOf(flexible::Smooth(points)) >= length) {
            break; // The part ends before an earlier point. The author has to say which of them goes.
        }
        shape->points.back() = PointOf(shown->line.points.back());
    }
    ShowProblem();
    emit shownChanged();
}

void FlexiblePage::ShowLength() {
    const auto* shape = Selected();
    const auto* part = Flexible();
    double percent = 100.0;
    if (const auto shown = Shown(); shown && !shape->installed) {
        std::vector<Vec3> rest;
        std::ranges::transform(part->line, std::back_inserter(rest), Vec3Of);
        percent = 100.0 * (part->closed ? flexible::LengthOf(shown->line.points) / flexible::LengthOf(rest) : shape->stretch);
    }
    length_->setEnabled(shape && !shape->installed);
    if (std::lround(length_->value()) != std::lround(percent)) {
        const QSignalBlocker quiet(length_);
        length_->setValue(percent);
    }
}

void FlexiblePage::SetLength(double percent) {
    auto* shape = Selected();
    const auto shown = Shown();
    if (!shape || !shown || shape->installed) {
        return;
    }
    if (const auto* part = Flexible(); part->closed) {
        std::vector<Vec3> rest;
        std::ranges::transform(part->line, std::back_inserter(rest), Vec3Of);
        auto points = Points();
        flexible::ScaleAroundMiddle(points, percent / 100.0 * flexible::LengthOf(rest) / flexible::LengthOf(shown->line.points));
        std::ranges::transform(points, shape->points.begin(), PointOf);
    } else {
        shape->stretch = percent / 100.0;
    }
    ShowProblem();
    emit edited();
    emit shownChanged();
}

void FlexiblePage::AddPoint() {
    auto* shape = Selected();
    if (!shape || shape->points.size() < 2) {
        return;
    }
    chosen_ = AddPointBetween(shape->points, chosen_);
    ShowSelected();
    emit edited();
}

void FlexiblePage::RemovePoint() {
    auto* shape = Selected();
    if (!shape || !chosen_ || shape->points.size() <= 2 || *chosen_ >= shape->points.size()) {
        return;
    }
    shape->points.erase(shape->points.begin() + static_cast<std::ptrdiff_t>(*chosen_));
    chosen_.reset();
    ShowSelected();
    emit edited();
}

} // namespace instructor::desktop
