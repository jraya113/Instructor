// How the window opens the checklists of the instruction and those of the shop

#include "main_window.hpp"

#include "checklist_dialog.hpp"

#include <utility>

namespace instructor::desktop {

void MainWindow::EditChecklists() {
    ChecklistDialog dialog(project_, this);
    if (dialog.exec() == QDialog::Accepted) {
        SetChecklists(dialog.Checklists(), dialog.Shifts());
    }
}

void MainWindow::SetChecklists(std::vector<core::Checklist> checklists, core::ShiftChecklists shifts) {
    if (checklists != project_.checklists || shifts != project_.shiftChecklists) {
        project_.checklists = std::move(checklists);
        project_.shiftChecklists = shifts;
        SetEdited(true);
    }
}

void MainWindow::EditShop() {
    ShopDialog(project_.stations, this).exec();
}

} // namespace instructor::desktop
