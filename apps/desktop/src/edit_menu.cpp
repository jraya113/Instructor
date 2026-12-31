// The menu Edit: undo, commands for the text field that has the focus, and the names of parts

#include "main_window.hpp"

#include "flexible_page.hpp"
#include "model_tree.hpp"
#include "step_editor.hpp"

#include <QAction>
#include <QApplication>
#include <QInputDialog>
#include <QMenu>
#include <QMenuBar>
#include <QMetaMethod>
#include <QStatusBar>

namespace instructor::desktop {

namespace {

bool Can(const QWidget* widget, const char* slot) {
    return widget && widget->metaObject()->indexOfMethod(slot) >= 0;
}

} // namespace

void MainWindow::AddEditMenu() {
    auto* edit = menuBar()->addMenu(tr("&Edit"));
    AddUndoActions(*edit);
    // The fields do these keys themselves, so the menu only shows them.
    const auto add = [this, edit](const QString& text, const char* name, QKeySequence::StandardKey keys, const char* slot) {
        auto* action = edit->addAction(text + QLatin1Char('\t') + QKeySequence(keys).toString(QKeySequence::NativeText));
        action->setObjectName(QString::fromLatin1(name));
        connect(action, &QAction::triggered, this, [slot] {
            if (auto* field = QApplication::focusWidget(); Can(field, slot)) {
                field->metaObject()->method(field->metaObject()->indexOfMethod(slot)).invoke(field);
            }
        });
        connect(edit, &QMenu::aboutToShow, action, [action, slot] { action->setEnabled(Can(QApplication::focusWidget(), slot)); });
        connect(edit, &QMenu::aboutToHide, action, [action] { action->setEnabled(true); });
    };
    add(tr("Cu&t"), "cut", QKeySequence::Cut, "cut()");
    add(tr("&Copy"), "copy", QKeySequence::Copy, "copy()");
    add(tr("&Paste"), "paste", QKeySequence::Paste, "paste()");
    add(tr("Select &all"), "selectAll", QKeySequence::SelectAll, "selectAll()");
    edit->addSeparator();
    rename_ = edit->addAction(tr("&Rename part..."));
    rename_->setObjectName(QStringLiteral("renamePart"));
    rename_->setShortcut(QKeySequence(Qt::Key_F2));
    rename_->setToolTip(tr("Gives the selected part another name in this instruction. The model file stays as it is."));
    rename_->setEnabled(false);
    connect(rename_, &QAction::triggered, this, &MainWindow::AskForPartName);
}

bool MainWindow::IsDrawnCable(const std::string& id) const {
    const auto part = project_.flexible.find(id);
    return part != project_.flexible.end() && part->second.drawn.has_value();
}

void MainWindow::AskForPartName() {
    const auto ids = tree_->SelectedIds();
    const auto* node = ids.size() == 1 ? core::FindNode(project_.model, *ids.begin()) : nullptr;
    if (!node) {
        return;
    }
    auto* dialog = new QInputDialog(this);
    dialog->setObjectName(QStringLiteral("partName"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Rename part"));
    dialog->setLabelText(tr("Name in this instruction"));
    dialog->setTextValue(QString::fromStdString(node->name));
    connect(dialog, &QInputDialog::textValueSelected, this, [this, id = node->id](const QString& name) { RenamePart(id, name); });
    dialog->open();
}

void MainWindow::RenamePart(const std::string& id, const QString& name) {
    if (!core::Rename(project_.model, id, name.trimmed().toStdString())) {
        return;
    }
    tree_->SetPart(*core::FindNode(project_.model, id));
    steps_->ShowAgain(); // It lists the parts by their names.
    flexible_->ShowPart(flexible_->Part(), steps_->CurrentStep());
    SetEdited(true);
    statusBar()->showMessage(tr("Renamed. The steps still have the part."));
}

} // namespace instructor::desktop
