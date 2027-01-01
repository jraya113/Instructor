// How the window opens a file

#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "file_reader.hpp"
#include "look_dialog.hpp"

#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QStatusBar>

#include <utility>

namespace instructor::desktop {

void MainWindow::OpenFile(const QString& path, std::function<void(const QString& problem)> tell, bool isCopy,
                          const std::optional<std::string>& document) {
    if (reader_->IsReading()) {
        if (tell) {
            tell(tr("Another file is still being opened."));
        }
        return;
    }
    open_->setEnabled(false);
    setCursor(Qt::BusyCursor);
    statusBar()->showMessage(tr("Opening %1...").arg(QFileInfo(path).fileName()));
    reader_->Read({path, std::move(tell), isCopy, document});
}

void MainWindow::FinishOpening(const std::shared_ptr<FileReader::Found>& found) {
    open_->setEnabled(true);
    unsetCursor();
    const QString& path = found->wanted.path;
    const auto& tell = found->wanted.tell;
    const bool isCopy = found->wanted.isCopy;
    if (!found->choices.empty()) {
        statusBar()->clearMessage();
        AskWhichModel(path, found->choices, [this, path, isCopy](const std::string& chosen) { OpenFile(path, {}, isCopy, chosen); });
        return;
    }
    auto& result = found->result;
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
    const bool isNew = !cad::IsProjectFile(path.toStdU16String());
    if (isNew) {
        result.value.look = LookForNewInstructions();
    }
    if (isCopy) {
        result.value.model.source.reset();
    }
    ShowProject(std::move(result.value), isNew ? QString() : path);
    file_.WasReadAt(found->state);
    if (tell) {
        tell({});
    }
    emit opened({});
    if (!isNew) {
        CheckModelFile(false);
    }
}

void MainWindow::AskWhichModel(const QString& path, const std::vector<core::ModelInFile>& models, std::function<void(const std::string&)> use) {
    QStringList names;
    for (const auto& model : models) {
        QString name = QString::fromStdString(model.name) + (model.isAssembly ? tr(" (assembly)") : tr(" (part)"));
        if (model.document.empty()) {
            name += tr(", the main one of the file");
        }
        if (names.contains(name)) {
            name += QStringLiteral(" - ") + QString::fromStdString(model.document);
        }
        names << name;
    }
    auto* dialog = new QInputDialog(this);
    dialog->setObjectName(QStringLiteral("whichModel"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Which model?"));
    dialog->setLabelText(tr("The file holds several models. Which one is the instruction for?\n%1").arg(QFileInfo(path).fileName()));
    dialog->setOption(QInputDialog::UseListViewForComboBoxItems);
    dialog->setComboBoxItems(names);
    dialog->setTextValue(names.first()); // A list has no current line by itself.
    connect(dialog, &QInputDialog::textValueSelected, this, [names, models, use = std::move(use)](const QString& chosen) {
        if (const auto at = names.indexOf(chosen); at >= 0) {
            use(models[static_cast<std::size_t>(at)].document);
        }
    });
    dialog->open();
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
