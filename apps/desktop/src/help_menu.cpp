// The menu Help of the window, and how it opens the user manual

#include "main_window.hpp"

#include "about.hpp"
#include "about_dialog.hpp"
#include "manual.hpp"
#include "manual_window.hpp"

#include <QAction>
#include <QMenu>
#include <QMenuBar>

namespace instructor::desktop {

void MainWindow::AddHelpMenu() {
    auto* menu = menuBar()->addMenu(tr("&Help"));
    menu->addAction(tr("User &manual"), QKeySequence(Qt::Key_F1), this, [this] { OpenManual(); })->setObjectName(QStringLiteral("manual"));
    menu->addSeparator();
    menu->addAction(tr("&About Spark Assembler Author..."), this, [this] { AboutDialog(shared::LicenseFolder(), this).exec(); })
        ->setObjectName(QStringLiteral("about"));
}

void MainWindow::OpenManual(const QString& topic) {
    if (!manual_) {
        manual_ = new ManualWindow(shared::Manual::BuiltIn(), this);
    }
    manual_->show();
    if (!topic.isEmpty()) {
        manual_->ShowTopic(topic);
    }
    manual_->raise();
    manual_->activateWindow();
}

} // namespace instructor::desktop
