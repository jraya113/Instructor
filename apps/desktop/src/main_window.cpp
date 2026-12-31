#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "assistant_connection.hpp"
#include "cable_page.hpp"
#include "feedback_page.hpp"
#include "flexible_page.hpp"
#include "look_dialog.hpp"
#include "media_list.hpp"
#include "model_tree.hpp"
#include "step_editor.hpp"
#include "step_sheet.hpp"
#include "view_widget.hpp"
#include "voice_bar.hpp"
#include "window_files.hpp"

#include <QCloseEvent>
#include <QDockWidget>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QStandardPaths>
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

QString ProjectEnding() {
    return QString::fromUtf8(core::kProjectEnding.data(), static_cast<qsizetype>(core::kProjectEnding.size()));
}

std::filesystem::path PathFrom(const QString& path) {
    return path.toStdU16String();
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

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), voice_(shared::MakeRecognizer(voice::App::Author)) {
    setWindowTitle(tr("Instructor"));
    resize(1500, 900);
    MakePanels();
    MakeActions();
    MakeAssistant();

    connect(explosion_, &QSlider::valueChanged, this, [this](int value) {
        view_->View().SetExplosion(static_cast<double>(value) / kSliderSteps);
        ShowChosenShape(); // Its points are only there when all parts are in their places.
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
    connect(steps_, &StepEditor::currentStepChanged, this, [this] {
        arriving_.stop();
        progress_ = 1.0;
        play_->setEnabled(steps_->CurrentStep().has_value());
        for (auto* action : {stepPicture_, pdf_, publishFolder_, publishFile_, share_}) {
            action->setEnabled(steps_->CurrentStep().has_value());
        }
        UpdateShownParts();
        flexible_->ShowPart(flexible_->Part(), steps_->CurrentStep());
    });
    arriving_.setStartValue(0.0);
    arriving_.setEndValue(1.0);
    connect(&arriving_, &QVariantAnimation::valueChanged, this, [this](const QVariant& progress) {
        ShowProgress(progress.toDouble());
        view_->Redraw();
    });
    connect(steps_, &StepEditor::arrivalChosen, this, &MainWindow::PlayStep);
    connect(steps_, &StepEditor::edited, this, [this] {
        SetEdited(true);
        flexible_->ShowProblem(); // Another person may do the step now.
        view_->View().SetFlexible(motion::BendableParts(project_)); // Connectors go with their cable only in some orders of the steps.
        UpdateShownParts();
    });
    connect(&voice_, &shared::VoiceControl::commanded, this, [this](const voice::Command& command) {
        if (const QString answer = Obey(command); !answer.isEmpty()) {
            voice_.SetStatus(answer);
        }
    });
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] { Finish(reading_.result()); });

    statusBar()->showMessage(tr("Open a model or a project to begin."));
}

MainWindow::~MainWindow() {
    delete assistant_; // First, because its threads use the rest.
    cables_->parentWidget()->disconnect(this);
    flexible_->parentWidget()->disconnect(this); // The panels hide when they go, and that would still be a signal.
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
    MakeFlexiblePanel(steps);
    MakeCablePanel(steps);
    MakeFeedbackPanel(parts);
    resizeDocks({parts, steps}, {280, 440}, Qt::Horizontal);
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
    save_->setObjectName(QStringLiteral("save"));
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
    stepPicture_ = make(tr("Save step as p&icture..."), {}, [this] { SaveStepPicture(); });
    stepPicture_->setEnabled(false);
    pdf_ = make(tr("&Export as PDF..."), {}, [this] { ExportAsPdf(); });
    pdf_->setEnabled(false);
    publishFolder_ = make(tr("As a &folder..."), {}, [this] { Publish(false); });
    publishFile_ = make(tr("As &one file, for Android tablets..."), {}, [this] { Publish(true); });
    share_ = make(tr("&Share on the network..."), {}, [this] { Share(); });
    share_->setEnabled(false);
    publishFolder_->setEnabled(false);
    publishFile_->setEnabled(false);
    play_ = make(tr("&Play step"), QKeySequence(Qt::Key_F5), [this] { PlayStep(); });
    play_->setObjectName(QStringLiteral("playStep"));
    play_->setEnabled(false);
    checklists_ = make(tr("Checklists of this &instruction..."), {}, [this] { EditChecklists(); });
    checklists_->setObjectName(QStringLiteral("checklists"));
    checklists_->setEnabled(false);
    auto* shop = make(tr("&Shifts, gages and records..."), {}, [this] { EditShop(); });
    auto* quit = make(tr("&Quit"), QKeySequence::Quit, [this] { close(); });

    auto* file = menuBar()->addMenu(tr("&File"));
    file->addActions({open_, save_, saveAs_});
    file->addSeparator();
    file->addActions({picture_, stepPicture_, pdf_});
    auto* publish = file->addMenu(tr("Publish for &browsers"));
    publish->addActions({publishFolder_, publishFile_, share_});
    file->addSeparator();
    file->addAction(quit);
    auto* view = menuBar()->addMenu(tr("&View"));
    view->addActions({hide_, showAll, fit, followSteps_, play_});
    view->addSeparator();
    AddLookActions(*view);
    menuBar()->addMenu(tr("&Checklists"))->addActions({checklists_, shop});

    auto* tools = addToolBar(tr("Tools"));
    tools->setObjectName(QStringLiteral("toolBar"));
    tools->addActions({open_, save_});
    tools->addSeparator();
    tools->addActions({hide_, showAll, fit, followSteps_, play_});
    voiceBar_ = new VoiceBar(voice_, this);
    addToolBar(voiceBar_);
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

void MainWindow::OpenFile(const QString& path, std::function<void(const QString& problem)> tell) {
    if (reading_.isRunning()) {
        if (tell) {
            tell(tr("Another file is still being opened."));
        }
        return;
    }
    tellOpened_ = std::move(tell);
    opening_ = path;
    openingState_ = core::StateOf(PathFrom(path)); // Before the reading, so that a change during it counts.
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
    ShowProject(std::move(result.value), isNew ? QString() : opening_);
    if (!file_.isEmpty()) {
        fileState_ = openingState_;
    }
    if (tell) {
        tell({});
    }
    emit opened({});
}

void MainWindow::ShowProject(core::Project project, const QString& file) {
    arriving_.stop();
    steps_->SetProject(nullptr); // They still point into the old one.
    flexible_->SetProject(nullptr);
    cables_->SetProject(nullptr);
    project_ = std::move(project);
    file_ = file;
    hidden_.clear();
    assistantChanges_.clear();
    toolsOf_.reset();
    view_->View().SetModel(project_.model);
    view_->View().SetFlexible(motion::BendableParts(project_));
    progress_ = 1.0;
    tree_->SetModel(project_.model);
    steps_->SetProject(&project_);
    flexible_->SetProject(&project_);
    cables_->SetProject(&project_);
    openNotes_ = 0;
    feedback_->SetProject(&project_);
    steps_->setEnabled(true);
    explosion_->setValue(0);
    saveAs_->setEnabled(true);
    checklists_->setEnabled(true);
    look_->setEnabled(true);
    picture_->setEnabled(true);
    SelectionChanged();
    UpdateShownParts();
    fileState_ = file_.isEmpty() ? std::nullopt : core::StateOf(PathFrom(file_));
    ShowFileState();
    SetEdited(false);
    ShowPartCount();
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
    box->setObjectName(kWarningsName);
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
    fileState_ = core::StateOf(PathFrom(path));
    ShowFileState();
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
    ShowFileState();
    if (file_.isEmpty() || IsFileReadOnly()) {
        return SaveAs();
    }
    if (HasChangedOnDisk()) {
        QMessageBox box(QMessageBox::Warning, tr("The file has changed"),
                        tr("Someone else has changed %1 since you opened it. Saving over it removes their changes.").arg(QFileInfo(file_).fileName()),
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
    return TrySave(file_);
}

bool MainWindow::IsFileReadOnly() const {
    return !file_.isEmpty() && core::IsReadOnly(PathFrom(file_));
}

bool MainWindow::HasChangedOnDisk() const {
    const auto now = file_.isEmpty() ? std::nullopt : core::StateOf(PathFrom(file_));
    return now && now != fileState_; // Saving simply makes a file again that is gone.
}

void MainWindow::ShowFileState() {
    const bool isReadOnly = IsFileReadOnly();
    save_->setEnabled(steps_->isEnabled() && !isReadOnly);
    save_->setToolTip(isReadOnly ? tr("The file is read-only. Use \"Save as\".") : tr("Save"));
    const QString title = QString::fromStdString(project_.title);
    setWindowTitle(isReadOnly ? tr("%1[*] (read-only) - Instructor").arg(title) : tr("%1[*] - Instructor").arg(title));
}

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && !file_.isEmpty()) {
        ShowFileState();
    }
    QMainWindow::changeEvent(event);
}

bool MainWindow::SaveAs() {
    QSettings settings;
    QString suggested = file_;
    if (file_.isEmpty()) {
        suggested = settings.value(kFolderSetting).toString() + QLatin1Char('/') + QString::fromStdString(project_.title) + ProjectEnding();
    } else if (IsFileReadOnly()) { // Its folder can belong to a vault, which would not know a new file there.
        suggested = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QLatin1Char('/') + QFileInfo(file_).fileName();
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

QImage MainWindow::StepPicture() {
    const auto step = steps_->CurrentStep();
    if (!step) {
        return {};
    }
    return MakeStepSheet(project_, *step, ModelIn({*step}).front());
}

std::vector<QImage> MainWindow::ModelIn(const std::vector<std::size_t>& steps, bool andFinished) {
    arriving_.stop();
    auto& view = view_->View();
    progress_ = 1.0;
    view.Select({});
    std::vector<QImage> pictures;
    for (const auto step : steps) {
        ShowPartsOf(step);
        ShowShapesBefore();
        pictures.push_back(view_->Picture());
    }
    view.SetPale({});
    if (andFinished) {
        pictures.push_back(view_->Picture());
    }
    SelectionChanged(); // Back to what the user looked at
    UpdateShownParts();
    return pictures;
}

void MainWindow::SavePicture() {
    SaveImage(view_->Picture(), QString::fromStdString(project_.title));
}

void MainWindow::SaveStepPicture() {
    if (const auto step = steps_->CurrentStep()) {
        SaveImage(StepPicture(), QStringLiteral("%1 %2").arg(*step + 1).arg(QString::fromStdString(project_.steps[*step].title)));
    }
}

void MainWindow::SaveImage(const QImage& picture, const QString& name) {
    const QSettings settings;
    const QString suggested =
        settings.value(kFolderSetting).toString() + QLatin1Char('/') + FileName(name) + QStringLiteral(".png");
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
    view_->View().Select(editsCables_ ? std::set<std::string>() : ids);
    ChooseFlexiblePart();
    cables_->ShowCable(ids.size() == 1 ? *ids.begin() : std::string());
    view_->Redraw();
}

void MainWindow::UpdateShownParts() {
    ShowPartsOf(followSteps_->isChecked() ? steps_->CurrentStep() : std::nullopt);
    ShowChosenShape();
    view_->Redraw();
}

} // namespace instructor::desktop
