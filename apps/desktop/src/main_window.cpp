#include "main_window.hpp"

#include "instructor/cad/open_model.hpp"
#include "model_tree.hpp"
#include "view_widget.hpp"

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
constexpr auto kFolderSetting = "lastFolder";

/// For the file dialog, such as "*.step *.stp"
QString Patterns() {
    QStringList patterns;
    for (const auto& ending : cad::ModelEndings()) {
        patterns << QStringLiteral("*") + QString::fromStdString(ending);
    }
    return patterns.join(QLatin1Char(' '));
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("Instructor"));
    resize(1280, 800);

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

    auto* dock = new QDockWidget(tr("Parts"), this);
    dock->setObjectName(QStringLiteral("parts"));
    tree_ = new ModelTree(dock);
    dock->setWidget(tree_);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
    resizeDocks({dock}, {300}, Qt::Horizontal);

    MakeActions();

    connect(explosion_, &QSlider::valueChanged, this, [this](int value) {
        view_->View().SetExplosion(static_cast<double>(value) / kSliderSteps);
        view_->Redraw();
    });
    connect(tree_, &ModelTree::shownChanged, this, [this](const QString& id, bool shown) {
        view_->View().SetHidden(id.toStdString(), !shown);
        view_->Redraw();
    });
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, &MainWindow::SelectionChanged);
    connect(view_, &ViewWidget::partClicked, tree_, &ModelTree::SelectId);
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] { Finish(reading_.result()); });

    statusBar()->showMessage(tr("Open a model to begin."));
}

MainWindow::~MainWindow() {
    reading_.disconnect(this);
    reading_.waitForFinished();
}

void MainWindow::MakeActions() {
    open_ = new QAction(tr("&Open model..."), this);
    open_->setShortcut(QKeySequence::Open);
    connect(open_, &QAction::triggered, this, &MainWindow::ChooseFile);

    hide_ = new QAction(tr("&Hide selected parts"), this);
    hide_->setShortcut(QKeySequence(Qt::Key_H));
    hide_->setEnabled(false);
    connect(hide_, &QAction::triggered, this, [this] {
        for (const auto& id : tree_->SelectedIds()) {
            tree_->SetShown(QString::fromStdString(id), false);
        }
    });

    auto* showAll = new QAction(tr("&Show all parts"), this);
    showAll->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_H));
    connect(showAll, &QAction::triggered, tree_, &ModelTree::ShowAll);

    auto* fit = new QAction(tr("&Fit view"), this);
    fit->setShortcut(QKeySequence(Qt::Key_F));
    connect(fit, &QAction::triggered, this, [this] {
        view_->View().Fit();
        view_->Redraw();
    });

    auto* quit = new QAction(tr("&Quit"), this);
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);

    auto* file = menuBar()->addMenu(tr("&File"));
    file->addAction(open_);
    file->addSeparator();
    file->addAction(quit);
    menuBar()->addMenu(tr("&View"))->addActions({hide_, showAll, fit});

    auto* tools = addToolBar(tr("Tools"));
    tools->setObjectName(QStringLiteral("tools"));
    tools->addActions({open_, hide_, showAll, fit});
}

void MainWindow::ChooseFile() {
    QSettings settings;
    const QString path = QFileDialog::getOpenFileName(this, tr("Open model"), settings.value(kFolderSetting).toString(),
                                                      tr("3D models (%1);;All files (*)").arg(Patterns()));
    if (!path.isEmpty()) {
        settings.setValue(kFolderSetting, QFileInfo(path).absolutePath());
        OpenFile(path);
    }
}

void MainWindow::OpenFile(const QString& path) {
    if (reading_.isRunning()) {
        return;
    }
    open_->setEnabled(false);
    setCursor(Qt::BusyCursor);
    statusBar()->showMessage(tr("Opening %1...").arg(QFileInfo(path).fileName()));
    reading_.setFuture(QtConcurrent::run([file = std::filesystem::path(path.toStdU16String())] { return cad::OpenModel(file); }));
}

void MainWindow::Finish(core::Result<core::Model> result) {
    open_->setEnabled(true);
    unsetCursor();
    if (!result) {
        const QString problem = QString::fromStdString(result.error);
        statusBar()->showMessage(problem);
        emit opened(problem);
        return;
    }
    ShowModel(std::move(result.value));
    emit opened({});
}

void MainWindow::ShowModel(core::Model model) {
    model_ = std::move(model);
    view_->View().SetModel(model_);
    tree_->SetModel(model_);
    explosion_->setValue(0);
    const auto parts = PartsOf(model_).size();
    explosion_->setEnabled(parts > 1);
    SelectionChanged();

    const QString name = QString::fromStdString(model_.name);
    setWindowTitle(tr("%1 - Instructor").arg(name));
    QString status = tr("%1: %n part(s)", nullptr, static_cast<int>(parts)).arg(name);
    if (!model_.warnings.empty()) {
        status += QStringLiteral(". ") + tr("%n part(s) or features could not be shown.", nullptr, static_cast<int>(model_.warnings.size()));
        QStringList all;
        for (const auto& warning : model_.warnings) {
            all << QString::fromStdString(warning);
        }
        auto* box = new QMessageBox(QMessageBox::Information, tr("Not everything is shown"), all.mid(0, 10).join(QStringLiteral("\n\n")),
                                    QMessageBox::Ok, this);
        box->setTextFormat(Qt::PlainText); // The names in it come from the file.
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
    }
    statusBar()->showMessage(status);
}

void MainWindow::SelectionChanged() {
    const auto ids = tree_->SelectedIds();
    hide_->setEnabled(!ids.empty());
    view_->View().Select(ids);
    view_->Redraw();
}

} // namespace instructor::desktop
