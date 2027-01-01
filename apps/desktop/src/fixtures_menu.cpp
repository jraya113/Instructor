// How the author marks parts as assembly fixtures, which hold the product and are no part of it

#include "main_window.hpp"

#include "instructor/core/fixtures.hpp"
#include "model_tree.hpp"
#include "step_display.hpp"
#include "step_editor.hpp"
#include "view_widget.hpp"

#include <QAction>
#include <QMenu>
#include <QStatusBar>

#include <algorithm>

namespace instructor::desktop {

void MainWindow::AddFixtureAction(QMenu& menu) {
    fixture_ = menu.addAction(tr("Assembly fi&xture"));
    fixture_->setObjectName(QStringLiteral("fixture"));
    fixture_->setCheckable(true);
    fixture_->setToolTip(tr("The selected parts hold or guide the product. They stay in one piece, and no step adds them."));
    connect(fixture_, &QAction::triggered, this, [this](bool isOn) { SetFixtures(tree_->SelectedIds(), isOn); });
    tree_->setContextMenuPolicy(Qt::ActionsContextMenu);
    tree_->addActions({rename_, fixture_, hide_});
    ShowFixtureChoice();
}

void MainWindow::ShowFixtureChoice() {
    const auto ids = tree_->SelectedIds();
    fixture_->setEnabled(!ids.empty());
    fixture_->setChecked(!ids.empty() && std::ranges::all_of(ids, [this](const auto& id) { return core::IsFixture(project_.model, id); }));
}

void MainWindow::SetFixtures(const std::set<std::string>& ids, bool areFixtures) {
    display_->Finish();
    std::size_t steps = 0;
    for (const auto& id : ids) {
        if (areFixtures) {
            steps += core::MarkAsFixture(project_, id);
        } else {
            core::UnmarkFixture(project_, id);
        }
    }
    tree_->ShowFixtures(project_.model);
    steps_->ShowAgain(); // Without the parts that are fixtures now
    display_->ForgetTools(); // They look for screws that the step adds.
    auto& view = view_->View();
    view.SetFlexible(motion::BendableParts(project_)); // Connectors in a fixture do not go with their cable.
    view.UpdateExplosion(project_.model);
    SetEdited(true);
    SelectionChanged();
    UpdateShownParts();
    if (!areFixtures) {
        statusBar()->showMessage(tr("This is a normal part again. Add it to the step that puts it on."));
    } else if (steps > 0) {
        statusBar()->showMessage(tr("Marked as an assembly fixture, and taken out of the steps that added it."));
    } else {
        statusBar()->showMessage(tr("Marked as an assembly fixture."));
    }
}

} // namespace instructor::desktop
