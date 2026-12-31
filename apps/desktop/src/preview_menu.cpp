// How the window opens the preview

#include "main_window.hpp"

#include "preview.hpp"
#include "step_editor.hpp"

#include <QAction>
#include <QGuiApplication>
#include <QMessageBox>

namespace instructor::desktop {

void MainWindow::MakePreviewAction() {
    previewAction_ = new QAction(tr("Pre&view"), this);
    previewAction_->setObjectName(QStringLiteral("preview"));
    previewAction_->setShortcut(QKeySequence(Qt::Key_F6));
    previewAction_->setToolTip(tr("Shows this step as the operator will see it, with changes that are not saved (F6)"));
    previewAction_->setEnabled(false);
    connect(previewAction_, &QAction::triggered, this, &MainWindow::ShowPreview);
}

void MainWindow::ShowPreview() {
    const auto step = steps_->CurrentStep();
    if (!step) {
        return;
    }
    const auto tell = [this](const QString& problem) {
        auto* box = new QMessageBox(QMessageBox::Warning, tr("No preview"), problem, QMessageBox::Ok, this);
        box->setObjectName(QStringLiteral("noPreview"));
        box->setTextFormat(Qt::PlainText);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
    };
    if (!preview_) {
        preview_ = new Preview(Preview::OperatorBesideAuthor(), this);
        connect(preview_, &Preview::failed, this, tell);
    }
    QGuiApplication::setOverrideCursor(Qt::WaitCursor); // A large model takes as long as saving it.
    const QString problem = preview_->Show(project_, *step, NameOfInstruction());
    QGuiApplication::restoreOverrideCursor();
    if (!problem.isEmpty()) {
        tell(problem);
    }
}

} // namespace instructor::desktop
