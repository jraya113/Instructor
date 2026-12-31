// The menu Help of the window

#include "main_window.hpp"

#include "about.hpp"
#include "about_dialog.hpp"

#include <QAction>
#include <QMenu>
#include <QMenuBar>

namespace instructor::desktop {

void MainWindow::AddHelpMenu() {
    auto* menu = menuBar()->addMenu(tr("&Help"));
    menu->addAction(tr("&About Instructor Author..."), this, [this] { AboutDialog(shared::LicenseFolder(), this).exec(); })
        ->setObjectName(QStringLiteral("about"));
}

} // namespace instructor::desktop
