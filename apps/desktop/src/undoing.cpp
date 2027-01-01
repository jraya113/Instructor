// How the window undoes and redoes changes. core::History remembers them. See docs/undo.md.

#include "main_window.hpp"

#include "cable_page.hpp"
#include "feedback_page.hpp"
#include "flexible_page.hpp"
#include "media_list.hpp"
#include "model_watch.hpp"
#include "model_tree.hpp"
#include "step_display.hpp"
#include "step_editor.hpp"
#include "view_widget.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMetaMethod>
#include <QStatusBar>

#include <algorithm>
#include <string>
#include <utility>

namespace instructor::desktop {

namespace {

using core::ChangeKind;

QString NameOfStepChange(ChangeKind kind, std::size_t position) {
    const auto of = [number = position + 1](const QString& text) { return text.arg(number); };
    switch (kind) {
    case ChangeKind::StepAdded: return of(MainWindow::tr("new step %1"));
    case ChangeKind::StepRemoved: return of(MainWindow::tr("removed step %1"));
    case ChangeKind::StepMoved: return of(MainWindow::tr("moved step %1"));
    case ChangeKind::StepTitle: return of(MainWindow::tr("title of step %1"));
    case ChangeKind::StepText: return of(MainWindow::tr("instruction of step %1"));
    case ChangeKind::StepPlace: return of(MainWindow::tr("who does step %1"));
    case ChangeKind::StepParts: return of(MainWindow::tr("parts of step %1"));
    case ChangeKind::StepFasteners: return of(MainWindow::tr("fasteners of step %1"));
    case ChangeKind::StepTools: return of(MainWindow::tr("tools of step %1"));
    case ChangeKind::StepNotes: return of(MainWindow::tr("checks of step %1"));
    case ChangeKind::StepMedia: return of(MainWindow::tr("media of step %1"));
    case ChangeKind::StepShapes: return of(MainWindow::tr("shapes in step %1"));
    case ChangeKind::StepSight: return of(MainWindow::tr("hidden and see-through parts in step %1"));
    default: return of(MainWindow::tr("step %1"));
    }
}

/// Such as "tools of step 3"
QString NameOf(const core::Change& change) {
    switch (change.kind) {
    case ChangeKind::Other: return MainWindow::tr("last change");
    case ChangeKind::Title: return MainWindow::tr("title of the instruction");
    case ChangeKind::Look: return MainWindow::tr("look of the instruction");
    case ChangeKind::Checklists: return MainWindow::tr("checklists");
    case ChangeKind::Stations: return MainWindow::tr("stations");
    case ChangeKind::Model: return MainWindow::tr("new model");
    case ChangeKind::ModelLink: return MainWindow::tr("model file");
    case ChangeKind::Cable: return MainWindow::tr("cable");
    case ChangeKind::PartName: return MainWindow::tr("name of a part");
    case ChangeKind::Fixtures: return MainWindow::tr("assembly fixture");
    case ChangeKind::Bending: return MainWindow::tr("how a part bends");
    case ChangeKind::PhaseAdded: return MainWindow::tr("new phase");
    case ChangeKind::PhaseRemoved: return MainWindow::tr("removed phase");
    case ChangeKind::PhaseMoved: return MainWindow::tr("moved phase");
    case ChangeKind::PhaseName: return MainWindow::tr("name of a phase");
    case ChangeKind::Phases: return MainWindow::tr("phases");
    case ChangeKind::Steps: return MainWindow::tr("several steps");
    default: return NameOfStepChange(change.kind, change.position);
    }
}

void Call(QWidget* field, const char* slot) {
    const auto* kind = field->metaObject();
    if (const int method = kind->indexOfMethod(slot); method >= 0) {
        kind->method(method).invoke(field);
    }
}

const core::Node* RootWith(const core::Model& model, const std::string& id) {
    const auto found = std::ranges::find(model.roots, id, &core::Node::id);
    return found == model.roots.end() ? nullptr : &*found;
}

} // namespace

void MainWindow::AddUndoActions(QMenu& edit) {
    const auto add = [this, &edit](const char* name, const QString& text, const QList<QKeySequence>& keys, bool back) {
        auto* action = edit.addAction(text);
        action->setObjectName(QString::fromLatin1(name));
        action->setIconText(text); // The bar keeps the short name.
        action->setShortcuts(keys);
        action->setEnabled(false);
        connect(action, &QAction::triggered, this, [this, back] { back ? Undo() : Redo(); });
        return action;
    };
    undo_ = add("undo", tr("Undo"), {QKeySequence(Qt::CTRL | Qt::Key_Z)}, true);
    redo_ = add("redo", tr("Redo"), {QKeySequence(Qt::CTRL | Qt::Key_Y), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)}, false);
    edit.addSeparator();
    connect(&edit, &QMenu::aboutToShow, this, [this] {
        if (HasOwnUndo(QApplication::focusWidget())) {
            undo_->setText(tr("&Undo"));
            redo_->setText(tr("&Redo"));
            undo_->setEnabled(true);
            redo_->setEnabled(true);
        }
    });
    // Later, because the menu hides before it does what was clicked.
    connect(&edit, &QMenu::aboutToHide, this, &MainWindow::ShowUndoChoices, Qt::QueuedConnection);
    qApp->installEventFilter(this); // For the keys, see eventFilter
}

void MainWindow::ShowUndoChoices() {
    const auto show = [](QAction& action, const std::optional<core::Change>& change, const QString& name, const QString& described) {
        action.setEnabled(change.has_value());
        action.setText(change ? described.arg(NameOf(*change)) : name);
        action.setToolTip(QString(action.text()).remove(QLatin1Char('&')) + QStringLiteral(" (%1)").arg(action.shortcut().toString(QKeySequence::NativeText)));
    };
    show(*undo_, history_.NextUndo(), tr("&Undo"), tr("&Undo: %1"));
    show(*redo_, history_.NextRedo(), tr("&Redo"), tr("&Redo: %1"));
}

/// The text of a table cell is no change of the project before the author leaves the cell, and an answer to an operator never is.
bool MainWindow::HasOwnUndo(const QWidget* widget) const {
    if (!widget || widget->metaObject()->indexOfMethod("undo()") < 0) {
        return false;
    }
    if (feedback_->isAncestorOf(widget)) {
        return true;
    }
    const auto* line = qobject_cast<const QLineEdit*>(widget);
    const auto* around = line && line->parentWidget() ? line->parentWidget()->parentWidget() : nullptr;
    return qobject_cast<const QAbstractItemView*>(around) && (line->isUndoAvailable() || line->isRedoAvailable());
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    // Every text field would take these keys for itself, and then it alone would go back.
    if (event->type() == QEvent::ShortcutOverride) {
        const auto keys = QKeySequence(static_cast<const QKeyEvent*>(event)->keyCombination());
        const auto* widget = qobject_cast<const QWidget*>(watched);
        if (widget && (undo_->shortcuts().contains(keys) || redo_->shortcuts().contains(keys)) && !HasOwnUndo(widget)) {
            const auto* window = widget;
            while (window && window != this && !qobject_cast<const QDialog*>(window)) {
                window = window->parentWidget();
            }
            if (window == this) {
                event->ignore(); // It is for the menu.
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::Undo() {
    if (auto* field = QApplication::focusWidget(); HasOwnUndo(field)) {
        Call(field, "undo()");
    } else if (!cables_->TakeBackFirstPoint()) { // It is not in the project yet.
        GoInHistory(true);
    }
}

void MainWindow::Redo() {
    if (auto* field = QApplication::focusWidget(); HasOwnUndo(field)) {
        Call(field, "redo()");
    } else {
        GoInHistory(false);
    }
}

void MainWindow::GoInHistory(bool back) {
    steps_->Media().EndRecording(); // It belongs to a step that may go away.
    const core::Model before = project_.model;
    const auto change = back ? history_.Undo(project_) : history_.Redo(project_);
    if (!change) {
        return;
    }
    ShowOtherState(*change, before);
    if (change->kind == ChangeKind::Model || change->kind == ChangeKind::ModelLink) {
        ShowModelFile();
        // The author went back to the older model on purpose, so no window asks about it again.
        modelChanged_->setVisible(back && change->kind == ChangeKind::Model && modelFile_->IsFileThere());
    }
    ShowPartCount();
    ShowFileState(); // It has the title.
    setWindowModified(!history_.IsSaved());
    KeepRecovery();
    ShowUndoChoices();
    statusBar()->showMessage((back ? tr("Undone: %1") : tr("Redone: %1")).arg(NameOf(*change)));
}

void MainWindow::ShowOtherState(const core::Change& change, const core::Model& before) {
    display_->Finish();
    const auto drawing = cables_->Drawing();
    const int shape = flexible_->ChosenShape();
    if (change.kind == ChangeKind::Model) {
        ShowOtherModel();
    } else {
        ShowChangedParts(before);
    }
    auto& view = view_->View();
    view.SetFlexible(motion::BendableParts(project_));
    view.UpdateExplosion(project_.model);
    tree_->ShowFixtures(project_.model);
    display_->ForgetTools();
    ShowStepOrPhase(change);
    cables_->ShowAgain();
    SelectionChanged();
    flexible_->ChooseShape(shape);

    const auto isNew = [&](const core::Node& node) { return IsDrawnCable(node.id) && !RootWith(before, node.id); };
    const auto cable = std::ranges::find_if(project_.model.roots, isNew);
    const std::string added = cable == project_.model.roots.end() ? std::string() : cable->id;
    if (editsCables_ && !added.empty()) {
        tree_->SelectId(QString::fromStdString(added));
    }
    if (drawing) { // The next click goes on from the last point that is still there.
        cables_->GoOnDrawing(added.empty() ? drawing->id : added, drawing->cable);
    }
    UpdateShownParts();
}

void MainWindow::ShowStepOrPhase(const core::Change& change) {
    const auto selected = steps_->SelectedPhase();
    const auto phase = change.phase.empty() && change.step.empty() ? selected.value_or(std::string()) : change.phase;
    if (std::ranges::find(project_.phases, phase, &core::Phase::id) != project_.phases.end()) {
        steps_->SelectPhase(phase);
        return;
    }
    steps_->ShowAgain(StepToShow(change));
    steps_->ShowTabOf(change.kind);
}

std::size_t MainWindow::StepToShow(const core::Change& change) const {
    if (change.step.empty()) {
        return steps_->CurrentStep().value_or(0);
    }
    const auto step = std::ranges::find(project_.steps, change.step, &core::Step::id);
    if (step != project_.steps.end()) {
        return static_cast<std::size_t>(step - project_.steps.begin());
    }
    return change.position > 0 ? change.position - 1 : 0; // It is gone. The one before it is still there.
}

void MainWindow::ShowOtherModel() {
    auto& view = view_->View();
    const auto camera = view.CameraNow();
    view.SetModel(project_.model);
    view.SetCamera(camera);
    explosion_->setValue(0);
    tree_->SetModel(project_.model);
    for (const auto& id : std::exchange(display_->HiddenByAuthor(), {})) {
        tree_->SetShown(QString::fromStdString(id), false); // This also fills the list again.
    }
}

void MainWindow::ShowChangedParts(const core::Model& before) {
    for (const auto& node : project_.model.roots) { // Only cables can have another shape or color, and they are at the top.
        const auto* old = RootWith(before, node.id);
        if (!old || old->shape != node.shape || old->color != node.color) {
            view_->View().SetPart(node);
        }
    }
    std::map<std::string, std::string> names;
    ForEachNode(before, [&names](const auto& node) { names.emplace(node.id, node.name); });
    ForEachNode(project_.model, [&](const auto& node) {
        if (const auto name = names.find(node.id); name != names.end() && name->second != node.name) {
            tree_->SetPart(node);
        }
    });
    ListCables();
}

} // namespace instructor::desktop
