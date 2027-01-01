// How the author hides parts in one step, or lets operators look through them. See docs/step_sight.md.

#include "main_window.hpp"

#include "instructor/core/fixtures.hpp"
#include "model_tree.hpp"
#include "step_display.hpp"
#include "step_editor.hpp"

#include <QAction>
#include <QActionGroup>
#include <QMenu>
#include <QStatusBar>

#include <algorithm>

namespace instructor::desktop {

void MainWindow::AddSightMenu(QMenu& menu) {
    sightMenu_ = menu.addMenu(tr("In this &step"));
    sightMenu_->setObjectName(QStringLiteral("sightMenu"));
    sightMenu_->setToolTipsVisible(true);
    auto* group = new QActionGroup(sightMenu_);
    const auto add = [this, group](core::Sight sight, const QString& text, const char* name, const QString& hint) {
        auto* action = sightMenu_->addAction(text);
        action->setObjectName(QString::fromLatin1(name));
        action->setToolTip(hint);
        action->setCheckable(true);
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, sight] { SetSight(tree_->SelectedIds(), sight); });
        sights_[sight] = action;
    };
    add(core::Sight::Normal, tr("Show &normally"), "sightNormal", tr("As in the steps where nothing was chosen"));
    add(core::Sight::SeeThrough, tr("Make see-&through"), "sightSeeThrough", tr("The work inside these parts can be seen, for example in a housing."));
    add(core::Sight::Hidden, tr("&Hide"), "sightHidden", tr("Operators do not see these parts in this step, and read that they are still in place."));
    tree_->addAction(sightMenu_->menuAction());
    ShowSightChoice();
}

void MainWindow::ShowSightChoice() {
    const auto position = steps_->CurrentStep();
    const auto ids = tree_->SelectedIds();
    const core::Step none;
    const auto& step = position ? project_.steps[*position] : none;
    const auto isAdded = [&](const auto& id) { return core::AddsPart(project_.model, step, id); };
    const auto shownAs = [&](const auto& id) {
        const auto sight = core::SightOf(step, id);
        return sight == core::Sight::Hidden && isAdded(id) ? core::Sight::Normal : sight; // The step has to show what it adds.
    };
    sightMenu_->setEnabled(position && !ids.empty());
    sights_.at(core::Sight::Hidden)->setEnabled(!std::ranges::all_of(ids, isAdded));
    auto* group = sights_.at(core::Sight::Normal)->actionGroup();
    group->setExclusive(false); // Several parts can have different choices, and then none is ticked.
    for (const auto& [sight, action] : sights_) {
        action->setChecked(!ids.empty() && std::ranges::all_of(ids, [&shownAs, wanted = sight](const auto& id) { return shownAs(id) == wanted; }));
    }
    group->setExclusive(true);
    auto hidden = step.hidden;
    std::erase_if(hidden, isAdded);
    tree_->ShowSight(hidden, step.seeThrough);
}

void MainWindow::SetSight(const std::set<std::string>& ids, core::Sight sight) {
    const auto position = steps_->CurrentStep();
    if (!position || ids.empty()) {
        return;
    }
    display_->Finish();
    auto& step = project_.steps[*position];
    for (const auto& id : ids) {
        core::SetSight(project_.model, step, id, sight);
    }
    followSteps_->setChecked(true); // Otherwise the view shows the whole model, and nothing would seem to happen.
    SetEdited(true);
    UpdateShownParts();
    if (sight == core::Sight::Normal) {
        statusBar()->showMessage(tr("This step shows these parts normally again."));
    } else if (sight == core::Sight::SeeThrough) {
        statusBar()->showMessage(tr("See-through in this step only."));
    } else {
        statusBar()->showMessage(tr("Hidden in this step only. Operators read that these parts are still in place."));
    }
}

} // namespace instructor::desktop
