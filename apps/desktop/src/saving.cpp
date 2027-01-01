// How the window saves the instruction, and notices when someone else has changed its file

#include "main_window.hpp"

#include "instructor/core/model_link.hpp"
#include "model_watch.hpp"
#include "step_editor.hpp"
#include "window_files.hpp"

#include <QAction>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>

namespace instructor::desktop {

QString MainWindow::SaveTo(const QString& path) {
    if (const QString problem = file_.Save(project_, path); !problem.isEmpty()) {
        return problem;
    }
    ShowFileState();
    SetEdited(false);
    QString message = tr("Saved %1").arg(QFileInfo(path).fileName());
    if (const auto& source = project_.model.source; source && !core::PathToModel(source->file, path.toStdU16String())) {
        message += tr(". It has no link to %1, because that file is on another drive, or in your home folder while the instruction is not.").arg(QString::fromStdU16String(source->file.filename().u16string()));
    }
    statusBar()->showMessage(message);
    return {};
}

bool MainWindow::TrySave(const QString& path) {
    const QString problem = SaveTo(path);
    if (!problem.isEmpty()) {
        QMessageBox::warning(this, tr("Not saved"), problem.toHtmlEscaped());
    }
    return problem.isEmpty();
}

bool MainWindow::Save() {
    ShowFileState();
    if (file_.Path().isEmpty() || file_.IsReadOnly()) {
        return SaveAs();
    }
    if (HasChangedOnDisk()) {
        QMessageBox box(QMessageBox::Warning, tr("The file has changed"),
                        tr("Someone else has changed %1 since you opened it. Saving over it removes their changes.").arg(QFileInfo(file_.Path()).fileName()),
                        QMessageBox::Cancel, this);
        box.setTextFormat(Qt::PlainText);
        const auto* other = box.addButton(tr("Save as..."), QMessageBox::AcceptRole);
        const auto* over = box.addButton(tr("Save over it"), QMessageBox::DestructiveRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        if (box.clickedButton() == other) {
            return SaveAs();
        }
        if (box.clickedButton() != over) {
            return false;
        }
    }
    return TrySave(file_.Path());
}

bool MainWindow::HasChangedOnDisk() {
    const auto look = file_.LookAgain();
    if (auto& source = project_.model.source; source && look.model && !core::StateOf(source->file)) {
        const auto before = *source;
        source->file = look.model->file;
        history_.UpdateSource(before, *source);
        modelFile_->LookAtFile();
    }
    return look.hasChanged;
}

void MainWindow::ShowFileState() {
    const bool isReadOnly = file_.IsReadOnly();
    save_->setEnabled(steps_->isEnabled() && !isReadOnly);
    save_->setToolTip(isReadOnly ? tr("The file is read-only. Use \"Save as\".") : tr("Save"));
    ShowTitle();
    const QString title = NameOfInstruction();
    setWindowTitle(isReadOnly ? tr("%1[*] (read-only) — Spark Assembler").arg(title) : tr("%1[*] — Spark Assembler").arg(title));
}

bool MainWindow::SaveAs() {
    QSettings settings;
    QString suggested = file_.Path();
    if (suggested.isEmpty()) {
        suggested = settings.value(kFolderSetting).toString() + QLatin1Char('/') + FileName(NameOfInstruction()) + ProjectEnding();
    } else if (file_.IsReadOnly()) { // Its folder can belong to a vault, which would not know a new file there.
        suggested = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QLatin1Char('/') + QFileInfo(file_.Path()).fileName();
    }
    QString path = QFileDialog::getSaveFileName(this, tr("Save project"), suggested, tr("Projects (%1)").arg(QStringLiteral("*") + ProjectEnding()));
    if (path.isEmpty()) {
        return false;
    }
    if (!path.endsWith(ProjectEnding(), Qt::CaseInsensitive)) {
        path += ProjectEnding();
    }
    return TrySave(path);
}

bool MainWindow::MayDiscard() {
    if (!isWindowModified()) {
        return true;
    }
    const auto answer = QMessageBox::question(this, tr("Save the changes?"), tr("The project has changes that are not saved."),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && Save());
}

} // namespace instructor::desktop
