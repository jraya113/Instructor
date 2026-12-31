// How the main window uses the page for drawn cables: the 3D view shows them, and gives the places where the author clicks.

#include "main_window.hpp"

#include "cable_page.hpp"
#include "flexible_page.hpp"
#include "model_tree.hpp"
#include "step_editor.hpp"
#include "step_sheet.hpp"
#include "view_widget.hpp"

#include <QDockWidget>
#include <QLabel>
#include <QSlider>
#include <QStatusBar>

#include <map>
#include <string>
#include <vector>

namespace instructor::desktop {

void MainWindow::MakeCablePanel(QDockWidget* beside) {
    auto* panel = new QDockWidget(tr("Cables"), this);
    panel->setObjectName(QStringLiteral("cablePanel"));
    cables_ = new CablePage(panel);
    panel->setWidget(cables_);
    addDockWidget(Qt::RightDockWidgetArea, panel);
    tabifyDockWidget(beside, panel);
    beside->raise();

    connect(panel, &QDockWidget::visibilityChanged, this, [this](bool isInFront) {
        if (!hide_) {
            return; // The window is still being made.
        }
        editsCables_ = isInFront;
        if (!isInFront) {
            cables_->StopDrawing();
        }
        SelectionChanged(); // The cable that the author edits shows its own color.
        UpdateShownParts();
    });
    connect(cables_, &CablePage::chosen, tree_, &ModelTree::SelectId);
    connect(cables_, &CablePage::cableChanged, this, [this](const QString& id) {
        if (const auto* node = core::FindNode(project_.model, id.toStdString())) {
            view_->View().SetPart(*node);
        }
    });
    connect(cables_, &CablePage::cablesChanged, this, &MainWindow::ShowCableList);
    connect(cables_, &CablePage::pointsChanged, this, [this] {
        if (cables_->IsDrawing()) {
            explosion_->setValue(0); // A click has to give the place that the part really has.
        }
        view_->SetPicksPlaces(cables_->IsDrawing(), QString::fromStdString(cables_->Cable()));
        ShowChosenShape();
        view_->Redraw();
    });
    connect(cables_, &CablePage::edited, this, [this] {
        view_->View().SetFlexible(motion::BendableParts(project_));
        view_->View().UpdateExplosion(project_.model);
        flexible_->ShowPart(flexible_->Part(), steps_->CurrentStep());
        SetEdited(true);
        UpdateShownParts();
    });
    connect(view_, &ViewWidget::placeClicked, cables_, &CablePage::AddPlace);
    const auto whileInFront = [this](auto what) {
        return [this, what](const auto&... values) {
            if (editsCables_) {
                (cables_->*what)(values...);
            }
        };
    };
    connect(view_, &ViewWidget::pointPressed, this, whileInFront(&CablePage::ChoosePoint));
    connect(view_, &ViewWidget::pointDragged, this, whileInFront(&CablePage::MovePoint));
    connect(view_, &ViewWidget::pointDropped, this, whileInFront(&CablePage::EndMove));
}

void MainWindow::ShowCableList() {
    ListCables();
    steps_->ShowAgain(); // It lists the parts by their names.
}

void MainWindow::ListCables() {
    for (const auto& id : tree_->TopIds()) {
        if (!core::FindNode(project_.model, id.toStdString())) {
            hidden_.erase(id.toStdString());
            view_->View().RemovePart(id.toStdString());
            tree_->RemovePart(id);
        }
    }
    for (const auto& node : project_.model.roots) {
        tree_->SetPart(node);
    }
    ShowPartCount();
}

void MainWindow::ShowPartCount() {
    const auto parts = PartsOf(project_.model).size();
    explosion_->setEnabled(parts > 1);
    const auto missing = project_.model.notShown.size();
    const QString count = parts == 1 ? tr("1 part") : tr("%1 parts").arg(parts);
    statusBar()->showMessage(count);
    // Other messages take the place of the count, but never of this.
    if (!notShown_) {
        notShown_ = new QLabel(this);
        notShown_->setObjectName(QStringLiteral("notShown"));
        statusBar()->addPermanentWidget(notShown_);
    }
    notShown_->setText(missing == 1 ? tr("1 part is not shown") : tr("%1 parts are not shown").arg(missing));
    notShown_->setToolTip(NotShownHtml(project_));
    notShown_->setVisible(missing > 0);
}

void MainWindow::ShowChosenCable() {
    if (arriving_.state() == QAbstractAnimation::Running) {
        return; // As for the shapes of flexible parts
    }
    const std::string& cable = cables_->Cable();
    auto& view = view_->View();
    ShowProgress(1.0); // All parts are there, also when the movement was stopped on its way.
    auto shapes = changes_ ? changes_->ShapesAt(1.0) : std::map<std::string, flexible::BentShape>();
    shapes.erase(cable); // It has the shape of the model, because the points are for that one.
    view.SetShapes(shapes);
    if (!cable.empty()) {
        view.SetHidden(cable, hidden_.contains(cable)); // Also when a later step adds it
    }
    const bool isInPlace = view.Explosion() == 0.0;
    view_->Points().Show(isInPlace ? cables_->Points() : std::vector<core::Vec3>(), cables_->PointSize(), cables_->ChosenPoint());
}

} // namespace instructor::desktop
