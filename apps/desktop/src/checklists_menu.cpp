// How the window opens the checklists of the instruction and those of the shop

#include "main_window.hpp"

#include "checklist_dialog.hpp"

#include <utility>

namespace instructor::desktop {

void MainWindow::EditChecklists() {
    ChecklistDialog dialog(project_, this);
    if (dialog.exec() == QDialog::Accepted) {
        SetChecklists(dialog.Checklists());
    }
}

void MainWindow::SetChecklists(std::vector<core::Checklist> checklists) {
    if (checklists != project_.checklists) {
        project_.checklists = std::move(checklists);
        SetEdited(true);
    }
}

void MainWindow::EditShop() {
    ShopDialog(project_.stations, this).exec();
}

} // namespace instructor::desktop
