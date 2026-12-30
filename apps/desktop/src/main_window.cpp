#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "instructor/publish/publish.hpp"
#include "media_list.hpp"
#include "model_tree.hpp"
#include "share_dialog.hpp"
#include "step_editor.hpp"
#include "step_sheet.hpp"
#include "view_widget.hpp"

#include <QBuffer>
#include <QCloseEvent>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <filesystem>
#include <numeric>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kSliderSteps = 1000;
constexpr int kMostWarnings = 10;
constexpr auto kFolderSetting = "lastFolder";
constexpr auto kPublishSetting = "lastPublishedFolder";

/// The text without what file names forbid
QString FileName(QString text) {
    static const QRegularExpression kNotInFileNames(QStringLiteral("[\\\\/:*?\"<>|]"));
    return text.replace(kNotInFileNames, QStringLiteral("_"));
}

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
    connect(steps_, &StepEditor::currentStepChanged, this, [this] {
        arriving_.stop();
        view_->View().SetArrival({}, 1.0);
        play_->setEnabled(steps_->CurrentStep().has_value());
        for (auto* action : {stepPicture_, publishFolder_, publishFile_, share_}) {
            action->setEnabled(steps_->CurrentStep().has_value());
        }
        UpdateShownParts();
    });
    arriving_.setStartValue(0.0);
    arriving_.setEndValue(1.0);
    arriving_.setDuration(1500);
    connect(&arriving_, &QVariantAnimation::valueChanged, this, [this](const QVariant& progress) {
        if (const auto step = steps_->CurrentStep()) {
            const auto& parts = project_.steps[*step].parts;
            view_->View().SetArrival({parts.begin(), parts.end()}, progress.toDouble());
            view_->Redraw();
        }
    });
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
    publishFolder_ = make(tr("As a &folder..."), {}, [this] { Publish(false); });
    publishFile_ = make(tr("As &one file, for Android tablets..."), {}, [this] { Publish(true); });
    share_ = make(tr("&Share on the network..."), {}, [this] { Share(); });
    share_->setEnabled(false);
    publishFolder_->setEnabled(false);
    publishFile_->setEnabled(false);
    play_ = make(tr("&Play step"), QKeySequence(Qt::Key_F5), [this] { PlayStep(); });
    play_->setObjectName(QStringLiteral("playStep"));
    play_->setEnabled(false);
    auto* quit = make(tr("&Quit"), QKeySequence::Quit, [this] { close(); });

    auto* file = menuBar()->addMenu(tr("&File"));
    file->addActions({open_, save_, saveAs_});
    file->addSeparator();
    file->addActions({picture_, stepPicture_});
    auto* publish = file->addMenu(tr("Publish for &browsers"));
    publish->addActions({publishFolder_, publishFile_, share_});
    file->addSeparator();
    file->addAction(quit);
    menuBar()->addMenu(tr("&View"))->addActions({hide_, showAll, fit, followSteps_, play_});

    auto* tools = addToolBar(tr("Tools"));
    tools->setObjectName(QStringLiteral("toolBar"));
    tools->addActions({open_, save_});
    tools->addSeparator();
    tools->addActions({hide_, showAll, fit, followSteps_, play_});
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
    openingState_ = core::StateOf(PathFrom(path)); // Before the reading, so that a change during it counts.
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
    if (!file_.isEmpty()) {
        fileState_ = openingState_;
    }
    emit opened({});
}

void MainWindow::ShowProject(core::Project project, const QString& file) {
    arriving_.stop();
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
    saveAs_->setEnabled(true);
    picture_->setEnabled(true);
    SelectionChanged();
    UpdateShownParts();
    fileState_ = file_.isEmpty() ? std::nullopt : core::StateOf(PathFrom(file_));
    ShowFileState();
    SetEdited(false);
    statusBar()->showMessage(parts == 1 ? tr("1 part") : tr("%1 parts").arg(parts));
    ShowWarnings();
}

void MainWindow::PlayStep() {
    const auto step = steps_->CurrentStep();
    if (!step) {
        return;
    }
    if (!followSteps_->isChecked()) {
        followSteps_->trigger(); // Parts of later steps would be in the way.
    }
    arriving_.stop();
    // The animation reports only changes, so the first time it would not report its start.
    const auto& parts = project_.steps[*step].parts;
    view_->View().SetArrival({parts.begin(), parts.end()}, 0.0);
    view_->Redraw();
    arriving_.start();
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

std::vector<QImage> MainWindow::ModelIn(const std::vector<std::size_t>& steps) {
    arriving_.stop();
    auto& view = view_->View();
    view.SetArrival({}, 1.0);
    view.Select({});
    std::vector<QImage> pictures;
    for (const auto step : steps) {
        ShowPartsOf(step);
        pictures.push_back(view_->Picture());
    }
    SelectionChanged(); // Back to what the user looked at
    UpdateShownParts();
    return pictures;
}

void MainWindow::Publish(bool asOneFile) {
    QSettings settings;
    const QString last = settings.value(kPublishSetting, settings.value(kFolderSetting)).toString();
    const QString name = FileName(project_.title.empty() ? tr("Instruction") : QString::fromStdString(project_.title));
    QString path;
    if (asOneFile) {
        path = QFileDialog::getSaveFileName(this, tr("Publish as one file"), last + QLatin1Char('/') + name + QStringLiteral(".html"), tr("Web page (*.html)"));
    } else {
        path = QFileDialog::getExistingDirectory(this, tr("Where to put the folder \"%1\"").arg(name), last);
        path += path.isEmpty() ? QString() : QLatin1Char('/') + name;
    }
    if (path.isEmpty()) {
        return;
    }
    settings.setValue(kPublishSetting, QFileInfo(path).absolutePath());

    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const auto done = PublishTo(path, asOneFile);
    QGuiApplication::restoreOverrideCursor();
    if (!done) {
        QMessageBox::warning(this, tr("Not published"), QString::fromStdString(done.error).toHtmlEscaped());
        return;
    }
    statusBar()->showMessage(tr("Published %1").arg(QFileInfo(path).fileName()));
    QStringList remarks;
    if (done.value.isSimplified) {
        remarks << tr("The model is large, so browsers get it with less detail.");
    }
    if (const auto clips = publish::ClipsForFewBrowsers(project_); !clips.empty()) {
        QStringList names;
        for (const auto& clip : clips) {
            names << QString::fromStdString(clip).toHtmlEscaped();
        }
        remarks << tr("Many browsers cannot play these clips: %1. MP4 works nearly everywhere.").arg(names.join(QStringLiteral(", ")));
    }
    if (!remarks.isEmpty()) {
        QMessageBox::information(this, tr("Published"), remarks.join(QStringLiteral("<br><br>")));
    }
}

void MainWindow::Share() {
    auto* dialog = findChild<ShareDialog*>();
    if (!dialog) {
        dialog = new ShareDialog(
            [this](const QString& folder) {
                const auto done = PublishTo(folder, false);
                return done ? QString() : QString::fromStdString(done.error);
            },
            PrivateNetworks(), this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    dialog->show(); // The user can go on working beside it.
    dialog->raise();
    dialog->activateWindow();
}

core::Result<publish::Published> MainWindow::PublishTo(const QString& path, bool asOneFile) {
    std::vector<std::size_t> steps(project_.steps.size());
    std::iota(steps.begin(), steps.end(), std::size_t{0});
    std::vector<std::string> views;
    for (const auto& picture : ModelIn(steps)) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        picture.save(&buffer, "PNG");
        views.push_back(bytes.toStdString());
    }
    const auto read = [](const char* name) {
        QFile file(QStringLiteral(":/browser/") + QLatin1String(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
    };
    const publish::ViewerFiles viewer{read("index.html"), read("viewer.css"), read("viewer.js")};
    const std::filesystem::path to(path.toStdU16String());
    return asOneFile ? publish::PublishFile(project_, views, viewer, to) : publish::PublishFolder(project_, views, viewer, to);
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
    view_->View().Select(ids);
    view_->Redraw();
}

void MainWindow::UpdateShownParts() {
    ShowPartsOf(followSteps_->isChecked() ? steps_->CurrentStep() : std::nullopt);
    view_->Redraw();
}

void MainWindow::ShowPartsOf(std::optional<std::size_t> step) {
    const auto missing = step ? project_.PartsStillMissing(*step) : std::set<std::string>();
    for (const auto* part : PartsOf(project_.model)) {
        view_->View().SetHidden(part->id, hidden_.contains(part->id) || missing.contains(part->id));
    }
}

} // namespace instructor::desktop
