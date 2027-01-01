// How the window notices that the file of the model has changed, and takes over the new model. See docs/model_link.md.

#include "main_window.hpp"

#include "instructor/cad/model_check.hpp"
#include "instructor/cad/open_model.hpp"
#include "instructor/core/model_link.hpp"
#include "media_list.hpp"
#include "model_watch.hpp"
#include "step_editor.hpp"
#include "window_files.hpp"

#include <QAction>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <utility>

namespace instructor::desktop {

namespace {

QString NameOf(const std::filesystem::path& file) {
    return QString::fromStdU16String(file.filename().u16string());
}

/// Such as "New: Lid, Screw". Empty without names
QString LineOf(const QString& what, const std::vector<std::string>& names) {
    constexpr std::size_t kMostNames = 10;
    QStringList shown;
    for (std::size_t i = 0; i < names.size() && i < kMostNames; ++i) {
        shown << QString::fromStdString(names[i]);
    }
    if (names.size() > kMostNames) {
        shown << MainWindow::tr("and %1 more").arg(names.size() - kMostNames);
    }
    return shown.isEmpty() ? QString() : what.arg(shown.join(QStringLiteral(", ")));
}

/// The names of those that can bend and are not as they were
std::vector<std::string> BendingOnes(const core::Project& project, const core::ModelChanges& changes) {
    std::vector<std::string> names;
    for (const auto& [id, part] : project.flexible) {
        const auto* node = part.drawn ? nullptr : core::FindNode(project.model, id);
        const auto isIn = [node](const std::vector<std::string>& list) { return node && std::ranges::find(list, node->name) != list.end(); };
        if (isIn(changes.reshaped) || isIn(changes.moved)) {
            names.push_back(node->name);
        }
    }
    return names;
}

QString TextOf(const core::Project& project, const core::ModelChanges& changes) {
    QStringList text;
    text << LineOf(MainWindow::tr("New parts: %1"), changes.added) << LineOf(MainWindow::tr("Not there any more: %1"), changes.removed)
         << LineOf(MainWindow::tr("Another shape: %1"), changes.reshaped) << LineOf(MainWindow::tr("In another place: %1"), changes.moved);
    text << MainWindow::tr("You can take over the new model. The steps, texts and pictures stay as they are. Go through the steps afterwards.");
    if (!changes.added.empty()) {
        text << MainWindow::tr("New parts are in no step until you add them.");
    }
    text << LineOf(MainWindow::tr("Check how these parts bend: %1"), BendingOnes(project, changes));
    text.removeAll(QString());
    return text.join(QStringLiteral("\n\n"));
}

} // namespace

QString ModelPatterns() {
    QStringList patterns;
    for (const auto& ending : cad::ModelEndings()) {
        patterns << QStringLiteral("*") + QString::fromStdString(ending);
    }
    return patterns.join(QLatin1Char(' '));
}

void MainWindow::MakeModelFileActions(QMenu& file) {
    checkModel_ = file.addAction(tr("&Compare with the model file"), this, [this] { CheckModelFile(true); });
    checkModel_->setObjectName(QStringLiteral("checkModel"));
    checkModel_->setToolTip(tr("Finds out whether the assembly has changed since the instruction was made"));
    checkModel_->setEnabled(false);
    chooseModel_ = file.addAction(tr("C&hoose the model file..."), this, [this] { ChooseModelFile(); });
    chooseModel_->setObjectName(QStringLiteral("chooseModel"));
    chooseModel_->setEnabled(false);
    connect(modelFile_, &ModelWatch::message, this, [this](const QString& text) { statusBar()->showMessage(text); });
    connect(modelFile_, &ModelWatch::finished, this, &MainWindow::FinishCheck);

    modelChanged_ = new QLabel(tr("The model file has changed"), this);
    modelChanged_->setObjectName(QStringLiteral("modelChanged"));
    modelChanged_->hide();
    statusBar()->addPermanentWidget(modelChanged_);
}

void MainWindow::ShowModelFile() {
    modelFile_->Start();
    modelChanged_->hide();
    checkModel_->setEnabled(project_.model.source.has_value());
    chooseModel_->setEnabled(true);
}

void MainWindow::CheckModelFile(bool wasAsked) {
    modelFile_->Check(wasAsked);
}

void MainWindow::FinishCheck(const std::shared_ptr<cad::ModelCheck>& check, bool wasAsked) {
    ShowPartCount(); // In place of the message that the files are compared
    modelChanged_->setVisible(check->state == cad::ModelState::Changed);
    auto& source = *project_.model.source;
    const auto tell = [this](QMessageBox::Icon icon, const QString& text) {
        auto* box = new QMessageBox(icon, tr("Model file"), text, QMessageBox::Ok, this);
        box->setObjectName(kModelFileName);
        box->setTextFormat(Qt::PlainText);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
    };
    switch (check->state) {
    case cad::ModelState::Same:
        if (const auto before = source; source.sha256 != check->sha256) {
            source.sha256 = check->sha256; // A vault finds the version by it. That is no change worth asking for.
            history_.UpdateSource(before, source);
        }
        if (wasAsked) {
            tell(QMessageBox::Information, tr("The parts are the same as in %1.").arg(NameOf(source.file)));
        }
        break;
    case cad::ModelState::Changed:
        TellModelChanges(*check);
        break;
    case cad::ModelState::Missing:
    case cad::ModelState::NotWhole:
    case cad::ModelState::Unreadable: {
        const QString problem = QString::fromStdString(check->problem);
        statusBar()->showMessage(problem);
        if (wasAsked) {
            tell(QMessageBox::Warning, problem + QStringLiteral("\n\n") +
                                           tr("The instruction works without it, because it has its own copy of the model. If the file is somewhere else now, choose it with File > Choose the model file."));
        }
        break;
    }
    }
}

void MainWindow::TellModelChanges(cad::ModelCheck& check) {
    delete findChild<QMessageBox*>(kModelFileName); // About an older state of the file
    auto* box = new QMessageBox(QMessageBox::Information, tr("The model has changed"),
                                tr("%1 is different from the model in this instruction.").arg(NameOf(project_.model.source->file)), QMessageBox::NoButton, this);
    box->setObjectName(kModelFileName);
    box->setTextFormat(Qt::PlainText); // The names in it come from the files.
    QString text = TextOf(project_, check.changes);
    if (file_.IsReadOnly()) {
        text += QStringLiteral("\n\n") + tr("The instruction is read-only. Check it out of the vault first, or save the result under another name.");
    }
    box->setInformativeText(text);
    auto* take = box->addButton(tr("Take over the new model"), QMessageBox::AcceptRole);
    take->setObjectName(QStringLiteral("takeModel"));
    auto* later = box->addButton(tr("Not now"), QMessageBox::RejectRole);
    later->setObjectName(QStringLiteral("keepModel"));
    box->setDefaultButton(later);
    box->setEscapeButton(later);
    box->setAttribute(Qt::WA_DeleteOnClose);
    // The number says whether the same instruction is still open.
    connect(box, &QMessageBox::buttonClicked, this, [this, take, number = modelFile_->Number(), now = std::make_shared<core::Model>(std::move(check.now))](const QAbstractButton* pressed) {
        if (pressed == take && number == modelFile_->Number()) {
            TakeOver(std::move(*now));
        }
    });
    box->open();
}

void MainWindow::TakeOver(core::Model now) {
    steps_->Media().EndRecording();
    const auto step = steps_->CurrentStep();
    auto project = project_;
    core::TakeOverModel(project, std::move(now));
    Display(std::move(project));
    ShowFileState(); // The title can be the name of the model.
    if (step) {
        steps_->GoTo(*step);
    }
    SetEdited(true);
    statusBar()->showMessage(tr("The new model is in the instruction. Go through the steps, and save it."));
}

void MainWindow::ChooseModelFile() {
    const auto& source = project_.model.source;
    const QString folder = source ? QString::fromStdU16String(source->file.parent_path().u16string()) : QSettings().value(kFolderSetting).toString();
    const QString path = QFileDialog::getOpenFileName(this, tr("Model of this instruction"), folder, tr("3D models (%1)").arg(ModelPatterns()));
    if (!path.isEmpty()) {
        LinkModelTo(path);
    }
}

void MainWindow::LinkModelTo(const QString& path) {
    const auto link = [this, path](const std::string& document) {
        project_.model.source = core::ModelSource{path.toStdU16String(), {}, document};
        ShowModelFile();
        SetEdited(true);
        CheckModelFile(true);
    };
    const auto models = cad::ModelsIn(path.toStdU16String());
    const auto before = project_.model.source ? project_.model.source->document : std::string();
    if (models.size() < 2) {
        link({});
    } else if (!before.empty() && std::ranges::any_of(models, [&before](const auto& model) { return model.document == before; })) {
        link(before); // The file was only moved.
    } else {
        AskWhichModel(path, models, link);
    }
}

} // namespace instructor::desktop
