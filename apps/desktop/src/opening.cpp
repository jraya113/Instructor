// How the window opens a file

#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "look_dialog.hpp"

#include <QFileInfo>
#include <QMessageBox>
#include <QStatusBar>
#include <QtConcurrentRun>

#include <filesystem>
#include <utility>

namespace instructor::desktop {

void MainWindow::OpenFile(const QString& path, std::function<void(const QString& problem)> tell, bool isCopy) {
    if (reading_.isRunning()) {
        if (tell) {
            tell(tr("Another file is still being opened."));
        }
        return;
    }
    tellOpened_ = std::move(tell);
    opening_ = path;
    openingCopy_ = isCopy;
    openingState_ = core::StateOf(std::filesystem::path(path.toStdU16String())); // Before the reading, so that a change during it counts.
    open_->setEnabled(false);
    setCursor(Qt::BusyCursor);
    statusBar()->showMessage(tr("Opening %1...").arg(QFileInfo(path).fileName()));
    reading_.setFuture(QtConcurrent::run([file = std::filesystem::path(path.toStdU16String())] { return cad::OpenProject(file); }));
}

void MainWindow::Finish(core::Result<core::Project> result) {
    open_->setEnabled(true);
    unsetCursor();
    const auto tell = std::exchange(tellOpened_, {});
    if (!result) {
        const QString problem = QString::fromStdString(result.error);
        statusBar()->showMessage(problem);
        if (tell) {
            tell(problem);
        } else {
            emit opened(problem);
        }
        return;
    }
    const bool isNew = !cad::IsProjectFile(opening_.toStdU16String());
    if (isNew) {
        result.value.look = LookForNewInstructions();
    }
    if (openingCopy_) {
        result.value.model.source.reset();
    }
    ShowProject(std::move(result.value), isNew ? QString() : opening_);
    if (!file_.isEmpty() && fileState_ != openingState_) {
        fileState_ = openingState_; // It was changed during the reading.
        fileMark_.clear();
    }
    if (tell) {
        tell({});
    }
    emit opened({});
    if (!isNew) {
        CheckModelFile(false);
    }
}

void MainWindow::ShowWarnings() {
    const auto& warnings = project_.model.warnings;
    if (warnings.empty()) {
        return;
    }
    constexpr int kMostWarnings = 10;
    QStringList shown;
    for (const auto& warning : warnings) {
        if (shown.size() == kMostWarnings) {
            shown << tr("And %1 more.").arg(warnings.size() - kMostWarnings);
            break;
        }
        shown << QString::fromStdString(warning);
    }
    auto* box = new QMessageBox(QMessageBox::Information, tr("Not everything is shown"), shown.join(QStringLiteral("\n\n")), QMessageBox::Ok, this);
    box->setObjectName(kWarningsName);
    box->setTextFormat(Qt::PlainText); // The names in it come from the file.
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

} // namespace instructor::desktop
