#include "main_window.hpp"

#include "assistant_connection.hpp"
#include "cable_page.hpp"
#include "feedback_page.hpp"
#include "file_reader.hpp"
#include "flexible_page.hpp"
#include "media_list.hpp"
#include "model_tree.hpp"
#include "model_watch.hpp"
#include "recovery.hpp"
#include "step_display.hpp"
#include "step_editor.hpp"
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
#include <QSettings>
#include <QSlider>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>

#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kSliderSteps = 1000;

} // namespace

QString ProjectEnding() {
    return QString::fromUtf8(core::kProjectEnding.data(), static_cast<qsizetype>(core::kProjectEnding.size()));
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), voice_(shared::MakeRecognizer(voice::App::Author)) {
    setWindowTitle(tr("Spark Assembler"));
    resize(1500, 900);
    reader_ = new FileReader(this);
    modelFile_ = new ModelWatch(project_, this);
    MakePanels();
    MakeActions();

    connect(explosion_, &QSlider::valueChanged, this, [this](int value) {
        view_->View().SetExplosion(static_cast<double>(value) / kSliderSteps);
        ShowChosenShape(); // Its points are only there when all parts are in their places.
        view_->Redraw();
    });
    connect(tree_, &ModelTree::shownChanged, this, [this](const QString& id, bool shown) {
        if (shown) {
            display_->HiddenByAuthor().erase(id.toStdString());
        } else {
            display_->HiddenByAuthor().insert(id.toStdString());
        }
        UpdateShownParts();
    });
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, &MainWindow::SelectionChanged);
    connect(view_, &ViewWidget::partClicked, tree_, &ModelTree::SelectId);
    connect(steps_, &StepEditor::currentStepChanged, this, [this] {
        display_->Finish();
        play_->setEnabled(steps_->CurrentStep().has_value());
        for (auto* action : {previewAction_, stepPicture_}) {
            action->setEnabled(steps_->CurrentStep().has_value());
        }
        for (auto* action : {pdf_, publishFolder_, publishFile_, share_}) {
            action->setEnabled(!project_.steps.empty());
        }
        UpdateShownParts();
        flexible_->ShowPart(flexible_->Part(), steps_->CurrentStep());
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
    connect(reader_, &FileReader::finished, this, &MainWindow::FinishOpening);

    statusBar()->showMessage(tr("Open a model or a project to begin."));
}

MainWindow::~MainWindow() {
    delete assistant_; // First, because its threads use the rest.
    cables_->parentWidget()->disconnect(this);
    flexible_->parentWidget()->disconnect(this); // The panels hide when they go, and that would still be a signal.
    delete reader_; // These two wait for their work in the background.
    delete modelFile_;
}

void MainWindow::MakePanels() {
    auto* center = new QWidget(this);
    auto* rows = new QVBoxLayout(center);
    rows->setContentsMargins(0, 0, 0, 0);
    view_ = new ViewWidget(center);
    rows->addWidget(view_, 1);
    display_ = new StepDisplay(project_, *view_, this);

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
    steps->setWidget(MakeTitleField(steps_));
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
    hide_->setToolTip(tr("Hides the selected parts here in Author. \"In this step\" in the menu View hides them for operators."));
    auto* showAll = make(tr("Show &all parts"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H), [this] { tree_->ShowAll(); });
    auto* fit = make(tr("&Fit view"), QKeySequence(Qt::CTRL | Qt::Key_0), [this] {
        view_->View().Fit();
        view_->Redraw();
    });
    auto* home = make(tr("H&ome view"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_0), [this] {
        view_->View().LookFromFront();
        view_->Redraw();
    });
    home->setObjectName(QStringLiteral("homeView"));
    home->setToolTip(tr("Shows the model from the front, right and top, as when it was opened"));
    followSteps_ = make(tr("Show the &current step"), {}, [this] { UpdateShownParts(); });
    followSteps_->setObjectName(QStringLiteral("followSteps"));
    followSteps_->setCheckable(true);
    followSteps_->setToolTip(tr("Hides the parts that later steps add"));
    picture_ = make(tr("Save &picture of the view..."), {}, [this] { SavePicture(); });
    picture_->setEnabled(false);
    stepPicture_ = make(tr("Save step as p&icture..."), {}, [this] { SaveStepPicture(); });
    stepPicture_->setEnabled(false);
    pdf_ = make(tr("&Export as PDF..."), {}, [this] { ExportAsPdf(); });
    pdf_->setObjectName(QStringLiteral("exportPdf"));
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
    MakePreviewAction();
    checklists_ = make(tr("Checklists of this &instruction..."), {}, [this] { EditChecklists(); });
    checklists_->setObjectName(QStringLiteral("checklists"));
    checklists_->setEnabled(false);
    auto* shop = make(tr("&Shifts, gages and records..."), {}, [this] { EditShop(); });
    auto* quit = make(tr("&Quit"), QKeySequence::Quit, [this] { close(); });

    auto* file = menuBar()->addMenu(tr("&File"));
    file->addActions({open_, save_, saveAs_});
    file->addSeparator();
    MakeModelFileActions(*file);
    file->addSeparator();
    file->addActions({picture_, stepPicture_, pdf_});
    auto* publish = file->addMenu(tr("Publish for &browsers"));
    publish->addActions({publishFolder_, publishFile_, share_});
    file->addSeparator();
    file->addAction(quit);
    AddEditMenu();
    auto* view = menuBar()->addMenu(tr("&View"));
    view->addActions({hide_, showAll, fit, home, followSteps_, play_, previewAction_});
    AddFixtureAction(*view);
    AddSightMenu(*view);
    AddLookActions(*view);
    menuBar()->addMenu(tr("&Checklists"))->addActions({checklists_, shop});
    MakeAssistant();
    AddHelpMenu();

    auto* tools = addToolBar(tr("Tools"));
    tools->setObjectName(QStringLiteral("toolBar"));
    tools->addActions({open_, save_, undo_, redo_});
    tools->addSeparator();
    tools->addActions({hide_, showAll, fit, home, followSteps_, play_, previewAction_});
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

void MainWindow::ShowProject(core::Project project, const QString& file) {
    Display(std::move(project));
    history_.Start(project_);
    file_.Set(file);
    ShowFileState();
    SetEdited(false);
}

void MainWindow::Display(core::Project project) {
    display_->Stop();
    steps_->SetProject(nullptr); // They still point into the old one.
    flexible_->SetProject(nullptr);
    cables_->SetProject(nullptr);
    project_ = std::move(project);
    display_->Forget();
    view_->View().SetModel(project_.model);
    view_->View().SetFlexible(motion::BendableParts(project_));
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
    ShowModelFile();
    ShowPartCount();
    ShowWarnings();
}

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        if (!file_.Path().isEmpty()) {
            ShowFileState();
            static_cast<void>(HasChangedOnDisk()); // Learns where the model file is now.
        }
        if (modelFile_->HasFileChanged()) {
            CheckModelFile(false); // Such as after a change in the CAD program
        }
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    event->setAccepted(MayDiscard());
    if (event->isAccepted() && recovery_) {
        recovery_->Forget(); // The changes are saved, or the author does not want them.
    }
}

void MainWindow::SetEdited(bool edited) {
    history_.Record(project_);
    if (!edited) {
        history_.MarkSaved();
    }
    setWindowModified(edited);
    KeepRecovery();
    ShowUndoChoices();
}

void MainWindow::SelectionChanged() {
    const auto ids = tree_->SelectedIds();
    hide_->setEnabled(!ids.empty());
    rename_->setEnabled(ids.size() == 1 && !IsDrawnCable(*ids.begin())); // Cables have a field for it.
    ShowFixtureChoice();
    ShowSightChoice();
    steps_->SetSelectedParts(ids);
    view_->View().Select(editsCables_ ? std::set<std::string>() : ids);
    ChooseFlexiblePart();
    cables_->ShowCable(ids.size() == 1 ? *ids.begin() : std::string());
    view_->Redraw();
}

void MainWindow::UpdateShownParts() {
    display_->Show(followSteps_->isChecked() ? steps_->CurrentStep() : std::nullopt);
    ShowSightChoice();
    ShowChosenShape();
    view_->Redraw();
}

void MainWindow::PlayStep() {
    const auto step = steps_->CurrentStep();
    if (!step) {
        return;
    }
    if (!followSteps_->isChecked()) {
        followSteps_->trigger(); // Parts of later steps would be in the way.
    }
    display_->Play(*step);
}

} // namespace instructor::desktop
