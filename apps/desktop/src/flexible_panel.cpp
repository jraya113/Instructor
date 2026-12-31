// How the main window uses the page for flexible parts: it follows the selection, and the 3D view shows its shapes.

#include "main_window.hpp"

#include "flexible_page.hpp"
#include "model_tree.hpp"
#include "step_editor.hpp"
#include "view_widget.hpp"

#include <QDockWidget>

#include <map>
#include <string>
#include <vector>

namespace instructor::desktop {

void MainWindow::MakeFlexiblePanel(QDockWidget* beside) {
    auto* panel = new QDockWidget(tr("Flexible parts"), this);
    panel->setObjectName(QStringLiteral("flexiblePanel"));
    flexible_ = new FlexiblePage([this](const std::string& part) { return view_->View().MeshOf(part); }, panel);
    panel->setWidget(flexible_);
    addDockWidget(Qt::RightDockWidgetArea, panel);
    tabifyDockWidget(beside, panel);
    beside->raise();

    connect(panel, &QDockWidget::visibilityChanged, this, [this](bool isInFront) {
        editsShapes_ = isInFront;
        ShowChosenShape();
        view_->Redraw();
    });
    connect(flexible_, &FlexiblePage::bendingChanged, this, [this] {
        view_->View().SetFlexible(motion::BendableParts(project_));
        UpdateShownParts();
    });
    connect(flexible_, &FlexiblePage::shownChanged, this, [this] {
        ShowChosenShape();
        view_->Redraw();
    });
    connect(flexible_, &FlexiblePage::edited, this, [this] {
        SetEdited(true);
        UpdateShownParts(); // Also the shape at the end of the step may be another one now.
    });
    const auto whileInFront = [this](auto what) { // The panel for cables has points too.
        return [this, what](const auto&... values) {
            if (editsShapes_) {
                (flexible_->*what)(values...);
            }
        };
    };
    connect(view_, &ViewWidget::pointPressed, this, whileInFront(&FlexiblePage::ChoosePoint));
    connect(view_, &ViewWidget::pointDragged, this, whileInFront(&FlexiblePage::MovePoint));
    connect(view_, &ViewWidget::pointDropped, this, whileInFront(&FlexiblePage::EndMove));
}

void MainWindow::ChooseFlexiblePart() {
    std::string part;
    if (const auto ids = tree_->SelectedIds(); ids.size() == 1) {
        const auto* node = core::FindNode(project_.model, *ids.begin());
        part = node && node->children.empty() ? node->id : std::string();
    }
    if (part != flexible_->Part()) {
        flexible_->ShowPart(part, steps_->CurrentStep());
    }
}

void MainWindow::ShowChosenShape() {
    if (editsCables_) {
        ShowChosenCable();
        return;
    }
    if (arriving_.state() == QAbstractAnimation::Running) {
        return; // It would jump. The author sees the shape with the next click on it.
    }
    const auto shape = editsShapes_ ? flexible_->Shown() : std::nullopt;
    std::vector<core::Vec3> points;
    if (shape) {
        ShowProgress(1.0); // All parts are there, also when the movement was stopped on its way.
        auto shapes = changes_ ? changes_->ShapesAt(1.0) : std::map<std::string, flexible::BentShape>();
        shapes.insert_or_assign(flexible_->Part(), *shape);
        view_->View().SetShapes(shapes);
        if (view_->View().Explosion() == 0.0) {
            points = flexible_->Points();
        }
    } else {
        ShowProgress(progress_);
    }
    view_->Points().Show(points, flexible_->PointSize(), flexible_->ChosenPoint());
}

void MainWindow::ShowShapesBefore() {
    std::map<std::string, flexible::BentShape> before;
    if (changes_) {
        before = changes_->ShapesAt(0.0);
        std::erase_if(before, [this](const auto& entry) { return !changes_->Changes(entry.first); });
    }
    view_->View().SetPale(before);
}

} // namespace instructor::desktop
