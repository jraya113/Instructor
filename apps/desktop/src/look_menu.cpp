// How the window opens the choices for the look of the instruction and of the app

#include "main_window.hpp"

#include "app_look_dialog.hpp"
#include "look_dialog.hpp"

#include <QAction>
#include <QMenu>

#include <utility>

namespace instructor::desktop {

void MainWindow::AddLookActions(QMenu& menu) {
    menu.addSeparator();
    look_ = menu.addAction(tr("&Look of this instruction..."), this, &MainWindow::EditLook);
    look_->setObjectName(QStringLiteral("look"));
    look_->setEnabled(false);
    menu.addAction(tr("Look &of Author..."), this, &MainWindow::EditAppLook)->setObjectName(QStringLiteral("appLook"));
}

void MainWindow::EditLook() {
    LookDialog dialog(project_.look, this);
    if (dialog.exec() == QDialog::Accepted) {
        SetLook(dialog.Look());
        if (dialog.IsForNewOnes()) {
            SetLookForNewInstructions(dialog.Look());
        }
    }
}

void MainWindow::SetLook(core::Look look) {
    if (look != project_.look) {
        project_.look = std::move(look);
        SetEdited(true);
    }
}

void MainWindow::EditAppLook() {
    AppLookDialog(LoadAppLook(), this).exec();
}

} // namespace instructor::desktop
