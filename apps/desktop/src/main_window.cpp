#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/core/project_file.hpp"
#include "media_list.hpp"
#include "model_tree.hpp"
#include "step_editor.hpp"
#include "view_widget.hpp"

#include <QCloseEvent>
#include <QDockWidget>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QSlider>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <filesystem>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kSliderSteps = 1000;
constexpr int kMostWarnings = 10;
constexpr auto kFolderSetting = "lastFolder";

QString ProjectEnding() {
    return QString::fromUtf8(core::kProjectEnding.data(), static_cast<qsizetype>(core::kProjectEnding.size()));
}

/// For the file dialog, such as "*.step *.stp"
QString ModelPatterns() {
    QStringList patterns;
    for (const auto& ending : cad::ModelEndings()) {
        patterns << QStringLiteral("*") + QString::fromStdString(ending);
    }
    return patterns.join(QLatin1Char(' '));
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("Instructor"));
    resize(1500, 900);
    MakePanels();
    MakeActions();

    connect(explosion_, &QSlider::valueChanged, this, [this](int value) {
        view_->View().SetExplosion(static_cast<double>(value) / kSliderSteps);
        view_->Redraw();
    });
    connect(tree_, &ModelTree::shownChanged, this, [this](const QString& id, bool shown) {
        if (shown) {
            hidden_.erase(id.toStdString());
        } else {
            hidden_.insert(id.toStdString());
        }
        UpdateShownParts();
    });
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, &MainWindow::SelectionChanged);
    connect(view_, &ViewWidget::partClicked, tree_, &ModelTree::SelectId);
    connect(steps_, &StepEditor::currentStepChanged, this, &MainWindow::UpdateShownParts);
    connect(steps_, &StepEditor::edited, this, [this] {
        SetEdited(true);
        UpdateShownParts();
    });
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] { Finish(reading_.result()); });

    statusBar()->showMessage(tr("Open a model or a project to begin."));
}

MainWindow::~MainWindow() {
    reading_.disconnect(this);
    reading_.waitForFinished();
}

void MainWindow::MakePanels() {
    auto* center = new QWidget(this);
    auto* rows = new QVBoxLayout(center);
    rows->setContentsMargins(0, 0, 0, 0);
    view_ = new ViewWidget(center);
    rows->addWidget(view_, 1);

    auto* bar = new QHBoxLayout();
    bar->setContentsMargins(12, 4, 12, 8);
    bar->addWidget(new QLabel(tr("Explode"), center));
    explosion_ = new QSlider(Qt::Horizontal, center);
    explosion_->setObjectName(QStringLiteral("explosion"));
    explosion_->setAccessibleName(tr("Explode"));
    explosion_->setRange(0, kSliderSteps);
    explosion_->setEnabled(false);
    bar->addWidget(explosion_, 1);
    rows->addLayout(bar);
    setCentralWidget(center);

    auto* parts = new QDockWidget(tr("Parts"), this);
    parts->setObjectName(QStringLiteral("parts"));
    tree_ = new ModelTree(parts);
    parts->setWidget(tree_);
    addDockWidget(Qt::LeftDockWidgetArea, parts);

    auto* steps = new QDockWidget(tr("Steps"), this);
    steps->setObjectName(QStringLiteral("stepsPanel"));
    steps_ = new StepEditor(steps);
    steps_->setEnabled(false);
    steps_->Media().SetPictureSource([this] { return view_->Picture(); });
    steps->setWidget(steps_);
    addDockWidget(Qt::RightDockWidgetArea, steps);
    resizeDocks({parts, steps}, {280, 380}, Qt::Horizontal);
}

void MainWindow::MakeActions() {
    const auto make = [this](const QString& text, const QKeySequence& keys, auto&& run) {
        auto* action = new QAction(text, this);
        action->setShortcut(keys);
        connect(action, &QAction::triggered, this, std::forward<decltype(run)>(run));
        return action;
    };
    open_ = make(tr("&Open..."), QKeySequence::Open, [this] { ChooseFile(); });
    save_ = make(tr("&Save"), QKeySequence::Save, [this] { Save(); });
    saveAs_ = make(tr("Save &as..."), QKeySequence::SaveAs, [this] { SaveAs(); });
    save_->setEnabled(false);
    saveAs_->setEnabled(false);
    // With Ctrl, because plain letters belong to the text fields.
    hide_ = make(tr("&Hide selected parts"), QKeySequence(Qt::CTRL | Qt::Key_H), [this] {
        for (const auto& id : tree_->SelectedIds()) {
            tree_->SetShown(QString::fromStdString(id), false);
        }
    });
    hide_->setEnabled(false);
    auto* showAll = make(tr("Show &all parts"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H), [this] { tree_->ShowAll(); });
    auto* fit = make(tr("&Fit view"), QKeySequence(Qt::CTRL | Qt::Key_0), [this] {
        view_->View().Fit();
        view_->Redraw();
    });
    followSteps_ = make(tr("Show the &current step"), {}, [this] { UpdateShownParts(); });
    followSteps_->setObjectName(QStringLiteral("followSteps"));
    followSteps_->setCheckable(true);
    followSteps_->setToolTip(tr("Hides the parts that later steps add"));
    picture_ = make(tr("Save &picture of the view..."), {}, [this] { SavePicture(); });
    picture_->setEnabled(false);
    auto* quit = make(tr("&Quit"), QKeySequence::Quit, [this] { close(); });

    auto* file = menuBar()->addMenu(tr("&File"));
    file->addActions({open_, save_, saveAs_});
    file->addSeparator();
    file->addAction(picture_);
    file->addSeparator();
    file->addAction(quit);
    menuBar()->addMenu(tr("&View"))->addActions({hide_, showAll, fit, followSteps_});

    auto* tools = addToolBar(tr("Tools"));
    tools->setObjectName(QStringLiteral("toolBar"));
    tools->addActions({open_, save_});
    tools->addSeparator();
    tools->addActions({hide_, showAll, fit, followSteps_});
}

void MainWindow::ChooseFile() {
    if (!MayDiscard()) {
        return;
    }
    QSettings settings;
    const QString models = ModelPatterns();
    const QString projects = QStringLiteral("*") + ProjectEnding();
    const QString path = QFileDialog::getOpenFileName(this, tr("Open"), settings.value(kFolderSetting).toString(),
                                                      tr("Projects and 3D models (%1 %2);;Projects (%1);;3D models (%2);;All files (*)").arg(projects, models));
    if (!path.isEmpty()) {
        settings.setValue(kFolderSetting, QFileInfo(path).absolutePath());
        OpenFile(path);
    }
}

void MainWindow::OpenFile(const QString& path) {
    if (reading_.isRunning()) {
        return;
    }
    opening_ = path;
    open_->setEnabled(false);
    setCursor(Qt::BusyCursor);
    statusBar()->showMessage(tr("Opening %1...").arg(QFileInfo(path).fileName()));
    reading_.setFuture(QtConcurrent::run([file = std::filesystem::path(path.toStdU16String())] { return cad::OpenProject(file); }));
}

void MainWindow::Finish(core::Result<core::Project> result) {
    open_->setEnabled(true);
    unsetCursor();
    if (!result) {
        const QString problem = QString::fromStdString(result.error);
        statusBar()->showMessage(problem);
        emit opened(problem);
        return;
    }
    ShowProject(std::move(result.value), cad::IsProjectFile(opening_.toStdU16String()) ? opening_ : QString());
    emit opened({});
}

void MainWindow::ShowProject(core::Project project, const QString& file) {
    steps_->SetProject(nullptr); // It still points into the old one.
    project_ = std::move(project);
    file_ = file;
    hidden_.clear();
    view_->View().SetModel(project_.model);
    tree_->SetModel(project_.model);
    steps_->SetProject(&project_);
    steps_->setEnabled(true);
    explosion_->setValue(0);
    const auto parts = PartsOf(project_.model).size();
    explosion_->setEnabled(parts > 1);
    save_->setEnabled(true);
    saveAs_->setEnabled(true);
    picture_->setEnabled(true);
    SelectionChanged();
    UpdateShownParts();
    setWindowTitle(tr("%1[*] - Instructor").arg(QString::fromStdString(project_.title)));
    SetEdited(false);
    statusBar()->showMessage(parts == 1 ? tr("1 part") : tr("%1 parts").arg(parts));
    ShowWarnings();
}

void MainWindow::ShowWarnings() {
    const auto& warnings = project_.model.warnings;
    if (warnings.empty()) {
        return;
    }
    QStringList shown;
    for (const auto& warning : warnings) {
        if (shown.size() == kMostWarnings) {
            shown << tr("And %1 more.").arg(warnings.size() - kMostWarnings);
            break;
        }
        shown << QString::fromStdString(warning);
    }
    auto* box = new QMessageBox(QMessageBox::Information, tr("Not everything is shown"), shown.join(QStringLiteral("\n\n")), QMessageBox::Ok, this);
    box->setTextFormat(Qt::PlainText); // The names in it come from the file.
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

QString MainWindow::SaveTo(const QString& path) {
    const auto saved = core::SaveProject(project_, std::filesystem::path(path.toStdU16String()));
    if (!saved) {
        return QString::fromStdString(saved.error);
    }
    file_ = path;
    SetEdited(false);
    statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()));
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
    return file_.isEmpty() ? SaveAs() : TrySave(file_);
}

bool MainWindow::SaveAs() {
    QSettings settings;
    const QString folder = settings.value(kFolderSetting).toString();
    const QString suggested = file_.isEmpty() ? folder + QLatin1Char('/') + QString::fromStdString(project_.title) + ProjectEnding() : file_;
    QString path = QFileDialog::getSaveFileName(this, tr("Save project"), suggested, tr("Projects (%1)").arg(QStringLiteral("*") + ProjectEnding()));
    if (path.isEmpty()) {
        return false;
    }
    if (!path.endsWith(ProjectEnding(), Qt::CaseInsensitive)) {
        path += ProjectEnding();
    }
    return TrySave(path);
}

void MainWindow::SavePicture() {
    const QSettings settings;
    const QImage picture = view_->Picture();
    const QString suggested = settings.value(kFolderSetting).toString() + QLatin1Char('/') + QString::fromStdString(project_.title) + QStringLiteral(".png");
    const QString path = QFileDialog::getSaveFileName(this, tr("Save picture"), suggested, tr("PNG picture (*.png);;JPEG picture (*.jpg *.jpeg)"));
    if (!path.isEmpty() && !picture.save(path)) {
        QMessageBox::warning(this, tr("Not saved"), tr("The picture cannot be saved there."));
    }
}

bool MainWindow::MayDiscard() {
    if (!isWindowModified()) {
        return true;
    }
    const auto answer = QMessageBox::question(this, tr("Save the changes?"), tr("The project has changes that are not saved."),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && Save());
}

void MainWindow::closeEvent(QCloseEvent* event) {
    event->setAccepted(MayDiscard());
}

void MainWindow::SetEdited(bool edited) {
    setWindowModified(edited);
}

void MainWindow::SelectionChanged() {
    const auto ids = tree_->SelectedIds();
    hide_->setEnabled(!ids.empty());
    steps_->SetSelectedParts(ids);
    view_->View().Select(ids);
    view_->Redraw();
}

void MainWindow::UpdateShownParts() {
    const auto step = steps_->CurrentStep();
    const auto missing = followSteps_->isChecked() && step ? project_.PartsStillMissing(*step) : std::set<std::string>();
    for (const auto* part : PartsOf(project_.model)) {
        view_->View().SetHidden(part->id, hidden_.contains(part->id) || missing.contains(part->id));
    }
    view_->Redraw();
}

} // namespace instructor::desktop
