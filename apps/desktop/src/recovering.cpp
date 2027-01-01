// How the window keeps work that is not saved, and offers it after a crash. See docs/recovery.md.

#include "main_window.hpp"

#include "instructor/core/model_link.hpp"
#include "recovery.hpp"

#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>

#include <filesystem>
#include <utility>

namespace instructor::desktop {

namespace {

std::filesystem::path PathFrom(const QString& path) {
    return path.toStdU16String();
}

QString DetailsOf(const CopyInfo& info) {
    QStringList text;
    if (info.original.isEmpty()) {
        text << MainWindow::tr("The instruction was never saved as a file.");
    } else {
        text << MainWindow::tr("It belongs to %1.").arg(QDir::toNativeSeparators(info.original));
        if (const auto mark = core::MarkOf(PathFrom(info.original)); mark && mark->content != info.mark) {
            text << MainWindow::tr("That file was changed in another way since. Author asks you before it saves over it.");
        }
    }
    text << MainWindow::tr("Opening the copy changes no file until you save.");
    return text.join(QStringLiteral("\n\n"));
}

} // namespace

void MainWindow::StartRecovery(const QString& folder, int pause) {
    auto* unprotected = new QLabel(tr("Changes are not protected against a crash"), this);
    unprotected->setObjectName(QStringLiteral("unprotected"));
    unprotected->hide();
    statusBar()->addPermanentWidget(unprotected);
    const auto now = [this] { return Recovery::Now{&project_, {NameOfInstruction(), file_, fileMark_, project_.model.source}}; };
    recovery_ = new Recovery(folder, pause, now, this);
    connect(recovery_, &Recovery::problemChanged, unprotected, [unprotected](const QString& problem) {
        unprotected->setToolTip(tr("Author cannot keep a copy of changes that are not saved. Save often. %1").arg(problem).toHtmlEscaped());
        unprotected->setVisible(!problem.isEmpty());
    });
}

void MainWindow::KeepRecovery() {
    if (!recovery_) {
        return;
    }
    if (isWindowModified()) {
        recovery_->Changed();
    } else {
        recovery_->Forget();
    }
}

void MainWindow::OfferRecovery(const QString& wanted) {
    AskAboutCopies(recovery_ ? KeptCopy::LeftIn(recovery_->Place()) : std::vector<std::shared_ptr<KeptCopy>>(), wanted);
}

void MainWindow::AskAboutCopies(std::vector<std::shared_ptr<KeptCopy>> copies, const QString& wanted) {
    if (copies.empty()) {
        if (!wanted.isEmpty()) {
            OpenFile(wanted);
        }
        return;
    }
    const auto copy = copies.front();
    copies.erase(copies.begin());
    const auto& info = copy->Info();
    auto* box = new QMessageBox(QMessageBox::Question, tr("Work that was not saved"),
                                tr("Author ended before \"%1\" was saved. There is a copy from %2.").arg(info.name, QLocale().toString(info.time, QLocale::ShortFormat)),
                                QMessageBox::NoButton, this);
    box->setObjectName(QStringLiteral("recovery"));
    box->setTextFormat(Qt::PlainText);
    box->setInformativeText(DetailsOf(info));
    auto* open = box->addButton(tr("Open the copy"), QMessageBox::AcceptRole);
    open->setObjectName(QStringLiteral("openCopy"));
    auto* later = box->addButton(tr("Ask me next time"), QMessageBox::RejectRole);
    later->setObjectName(QStringLiteral("keepCopy"));
    auto* remove = box->addButton(tr("Delete the copy"), QMessageBox::DestructiveRole);
    remove->setObjectName(QStringLiteral("deleteCopy"));
    box->setDefaultButton(open);
    box->setEscapeButton(later);
    box->setAttribute(Qt::WA_DeleteOnClose);
    // Closing the window without a button is the same as asking again.
    connect(box, &QDialog::finished, this, [this, box, open, remove, copy, copies = std::move(copies), wanted] {
        const auto* pressed = box->clickedButton();
        if (pressed == open) {
            OpenCopy(copy, wanted); // The other copies wait for the next start.
            return;
        }
        if (pressed == remove) {
            copy->Remove();
        }
        AskAboutCopies(copies, wanted);
    });
    box->open();
}

void MainWindow::OpenCopy(const std::shared_ptr<KeptCopy>& copy, const QString& wanted) {
    OpenFile(copy->File(), [this, copy, wanted](const QString& problem) {
        if (problem.isEmpty()) {
            ShowRecovered(copy);
            if (!wanted.isEmpty() && QFileInfo(wanted) != QFileInfo(copy->Info().original)) {
                statusBar()->showMessage(tr("The copy is open. Save it, and then open %1.").arg(QFileInfo(wanted).fileName()));
            }
            return;
        }
        auto* box = new QMessageBox(QMessageBox::Warning, tr("The copy cannot be opened"), problem, QMessageBox::Ok, this);
        box->setObjectName(QStringLiteral("copyProblem"));
        box->setTextFormat(Qt::PlainText);
        box->setAttribute(Qt::WA_DeleteOnClose);
        connect(box, &QDialog::finished, this, [this, wanted] { AskAboutCopies({}, wanted); });
        box->open();
    });
}

void MainWindow::ShowRecovered(const std::shared_ptr<KeptCopy>& copy) {
    const auto& info = copy->Info();
    file_ = info.original;
    fileState_.reset(); // So that the first look at the file compares what is in it.
    fileMark_ = info.mark;
    project_.model.source = info.source;
    history_.Start(project_);
    history_.MarkNotSaved();
    ShowModelFile();
    ShowFileState();
    recovery_->Adopt(copy); // It stays until the author saves.
    SetEdited(true);
    statusBar()->showMessage(tr("The copy is open. Save it to keep it."));
}

} // namespace instructor::desktop
