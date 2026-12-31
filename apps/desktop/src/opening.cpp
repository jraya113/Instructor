// How the window opens a file

#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "look_dialog.hpp"

#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QStatusBar>
#include <QtConcurrentRun>

#include <filesystem>
#include <utility>

namespace instructor::desktop {

void MainWindow::OpenFile(const QString& path, std::function<void(const QString& problem)> tell, bool isCopy,
                          const std::optional<std::string>& document) {
    if (reading_.isRunning()) {
        if (tell) {
            tell(tr("Another file is still being opened."));
        }
        return;
    }
    const bool mayAsk = !tell && !document;
    tellOpened_ = std::move(tell);
    choices_ = std::make_shared<std::vector<core::ModelInFile>>();
    opening_ = path;
    openingCopy_ = isCopy;
    openingState_ = core::StateOf(std::filesystem::path(path.toStdU16String())); // Before the reading, so that a change during it counts.
    open_->setEnabled(false);
    setCursor(Qt::BusyCursor);
    statusBar()->showMessage(tr("Opening %1...").arg(QFileInfo(path).fileName()));
    reading_.setFuture(QtConcurrent::run([file = std::filesystem::path(path.toStdU16String()), document, mayAsk, choices = choices_] {
        if (mayAsk) {
            if (auto models = cad::ModelsIn(file); models.size() > 1) {
                *choices = std::move(models);
                return core::Result<core::Project>::Failure({}); // Read once the user has chosen
            }
        }
        return cad::OpenProject(file, document);
    }));
}

void MainWindow::Finish(core::Result<core::Project> result) {
    open_->setEnabled(true);
    unsetCursor();
    const auto tell = std::exchange(tellOpened_, {});
    if (!choices_->empty()) {
        statusBar()->clearMessage();
        AskWhichModel(opening_, *choices_, [this, path = opening_, isCopy = openingCopy_](const std::string& document) { OpenFile(path, {}, isCopy, document); });
        return;
    }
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
