#include "checklist_dialog.hpp"

#include "checklist_editor.hpp"
#include "gage_table.hpp"
#include "records_page.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <utility>

namespace instructor::desktop {

using core::When;

namespace {

constexpr auto kShopSetting = "shopFolder";

std::filesystem::path PathFrom(const QString& path) {
    return path.toStdU16String();
}

QLabel* MakeHelp(const QString& text, QWidget* parent) {
    auto* help = new QLabel(text, parent);
    help->setWordWrap(true);
    return help;
}

} // namespace

ChecklistDialog::ChecklistDialog(const core::Project& project, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Checklists of this instruction"));
    auto* rows = new QVBoxLayout(this);
    rows->addWidget(MakeHelp(tr("All checklists are optional. These two belong to the shop, under \"Shifts, gages and records\":"), this));
    atStart_ = new QCheckBox(tr("Ask for the checklist at the start of a shift"), this);
    atStart_->setObjectName(QStringLiteral("atShiftStart"));
    atStart_->setChecked(project.shiftChecklists.atStart);
    atEnd_ = new QCheckBox(tr("Ask for the checklist at the end of a shift"), this);
    atEnd_->setObjectName(QStringLiteral("atShiftEnd"));
    atEnd_->setChecked(project.shiftChecklists.atEnd);
    rows->addWidget(atStart_);
    rows->addWidget(atEnd_);
    rows->addWidget(MakeHelp(tr("Add checklists for each unit here if you want them. The first text question is the serial number of the unit."), this));
    editor_ = new ChecklistEditor({When::UnitEnd, When::UnitStart}, project.stations, this);
    editor_->SetChecklists(project.checklists);
    rows->addWidget(editor_, 1);
    auto* end = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    rows->addWidget(end);
    resize(900, 560);
    connect(end, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(end, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

std::vector<core::Checklist> ChecklistDialog::Checklists() const {
    return editor_->Checklists();
}

core::ShiftChecklists ChecklistDialog::Shifts() const {
    return {atStart_->isChecked(), atEnd_->isChecked()};
}

ShopDialog::ShopDialog(const std::vector<core::Station>& stations, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Shifts, gages and records"));
    auto* rows = new QVBoxLayout(this);
    auto* top = new QHBoxLayout();
    where_ = new QLabel(this);
    where_->setTextFormat(Qt::PlainText);
    auto* choose = new QPushButton(tr("Shop folder..."), this);
    choose->setToolTip(tr("A folder on the network. Choose the same one in Operator on each device."));
    choose->setAutoDefault(false);
    top->addWidget(where_, 1);
    top->addWidget(choose);
    rows->addLayout(top);
    problem_ = new QLabel(this);
    problem_->setObjectName(QStringLiteral("shopProblem"));
    problem_->setTextFormat(Qt::PlainText);
    problem_->setWordWrap(true);
    rows->addWidget(problem_);

    tabs_ = new QTabWidget(this);
    auto* page = new QWidget(tabs_);
    auto* pageRows = new QVBoxLayout(page);
    pageRows->addWidget(MakeHelp(tr("Without a checklist of your own for the start or the end of a shift, Operator uses the standard one. If you want none, add an empty one."), page));
    checklists_ = new ChecklistEditor({When::ShiftStart, When::ShiftEnd}, stations, page);
    pageRows->addWidget(checklists_, 1);
    gages_ = new GageTable(tabs_);
    records_ = new RecordsPage(stations, tabs_);
    tabs_->addTab(page, tr("Checklists of a shift"));
    tabs_->addTab(gages_, tr("Gages"));
    tabs_->addTab(records_, tr("Records"));
    rows->addWidget(tabs_, 1);
    end_ = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    rows->addWidget(end_);
    resize(960, 640);

    connect(choose, &QPushButton::clicked, this, &ShopDialog::ChooseFolder);
    connect(end_, &QDialogButtonBox::accepted, this, &ShopDialog::accept);
    connect(end_, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] { Show(reading_.result()); });
    SetFolder(QSettings().value(kShopSetting).toString());
}

ShopDialog::~ShopDialog() {
    reading_.disconnect(this);
    reading_.waitForFinished();
}

void ShopDialog::ChooseFolder() {
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Shop folder"), QSettings().value(kShopSetting).toString());
    if (!folder.isEmpty()) {
        SetFolder(folder);
    }
}

void ShopDialog::SetFolder(const QString& folder) {
    QSettings().setValue(kShopSetting, folder);
    folder_ = PathFrom(folder);
    tabs_->setEnabled(false);
    end_->button(QDialogButtonBox::Save)->setEnabled(false);
    where_->setText(folder.isEmpty() ? tr("No shop folder yet") : QDir::toNativeSeparators(folder));
    problem_->setText(folder.isEmpty() ? tr("Choose a folder that all devices of the shop can reach.") : tr("Reading..."));
    problem_->show();
    if (!folder.isEmpty()) {
        const auto device = PathFrom(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)) / "shop";
        reading_.setFuture(QtConcurrent::run([shop = folder_, device] {
            return Content{checklists::ReadShop(shop, device), checklists::ReadRecords(checklists::RecordsIn(shop))};
        }));
    }
}

void ShopDialog::WaitUntilRead() {
    reading_.waitForFinished();
}

void ShopDialog::Show(const Content& content) {
    shop_ = content.shop;
    QStringList problems;
    for (const auto& problem : shop_.problems) {
        problems << QString::fromStdString(problem);
    }
    if (shop_.gages.hasOtherColumns) {
        problems << tr("The gage list has more columns than Author knows. Change gages.csv in a spreadsheet, so that they are not lost.");
    }
    problem_->setText(problems.join(QLatin1Char('\n')));
    problem_->setVisible(!problems.isEmpty());
    checklists_->SetChecklists(shop_.checklists);
    gages_->SetGages(shop_.gages);
    records_->SetRecords(content.records);
    tabs_->setEnabled(true);
    end_->button(QDialogButtonBox::Save)->setEnabled(!shop_.isCopy);
}

QString ShopDialog::Save() {
    const auto gages = gages_->Gages();
    if (!gages) {
        tabs_->setCurrentWidget(gages_);
        return QString::fromStdString(gages.error);
    }
    auto after = shop_;
    after.checklists = checklists_->Checklists();
    after.gages = gages.value;
    return QString::fromStdString(checklists::SaveChanges(shop_, after, folder_).error);
}

void ShopDialog::accept() {
    if (const QString problem = Save(); !problem.isEmpty()) {
        QMessageBox::warning(this, tr("Not saved"), problem.toHtmlEscaped());
        return;
    }
    QDialog::accept();
}

} // namespace instructor::desktop
