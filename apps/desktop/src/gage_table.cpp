#include "gage_table.hpp"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <chrono>

namespace instructor::desktop {

using checklists::GageState;

namespace {

enum Column { kId, kName, kDue, kUse, kState, kColumns };

QDate DateOf(checklists::Day day) {
    return {static_cast<int>(day.year()), static_cast<int>(static_cast<unsigned>(day.month())), static_cast<int>(static_cast<unsigned>(day.day()))};
}

checklists::Day DayOf(const QDate& date) {
    return std::chrono::year{date.year()} / std::chrono::month{static_cast<unsigned>(date.month())} / std::chrono::day{static_cast<unsigned>(date.day())};
}

QString NameOf(GageState state) {
    switch (state) {
    case GageState::Ready: return GageTable::tr("Ready");
    case GageState::DueSoon: return GageTable::tr("Due soon");
    case GageState::Overdue: return GageTable::tr("Overdue");
    case GageState::OutOfUse: return GageTable::tr("Out of use");
    case GageState::Unknown: break;
    }
    return {};
}

} // namespace

GageTable::GageTable(QWidget* parent) : QWidget(parent) {
    auto* rows = new QVBoxLayout(this);
    auto* help = new QLabel(tr("Operator stops a check when the gage for it is overdue, out of use or not in this list. Without any gage here, it only asks to look at the calibration label."), this);
    help->setWordWrap(true);
    rows->addWidget(help);
    table_ = new QTableWidget(0, kColumns, this);
    table_->setObjectName(QStringLiteral("gages"));
    table_->setHorizontalHeaderLabels({tr("ID on the gage"), tr("Name"), tr("Calibration due"), tr("Use"), tr("Today")});
    table_->verticalHeader()->hide();
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(kName, QHeaderView::Stretch);
    rows->addWidget(table_, 1);
    auto* add = new QPushButton(tr("Add"), this);
    auto* remove = new QPushButton(tr("Remove"), this);
    auto* buttons = new QHBoxLayout();
    for (auto* button : {add, remove}) {
        button->setAutoDefault(false);
        buttons->addWidget(button);
    }
    buttons->addStretch();
    rows->addLayout(buttons);
    connect(add, &QPushButton::clicked, this, [this] {
        AddGage({{}, {}, DayOf(QDate::currentDate()), true}); // Due today, so that a forgotten date is noticed tomorrow
        table_->setCurrentCell(table_->rowCount() - 1, kId);
        table_->editItem(table_->currentItem());
    });
    connect(remove, &QPushButton::clicked, this, [this] { table_->removeRow(table_->currentRow()); });
}

void GageTable::SetGages(const checklists::GageList& list) {
    list_ = list;
    table_->setRowCount(0);
    for (const auto& gage : list.gages) {
        AddGage(gage);
    }
    setEnabled(!list.hasOtherColumns && list.state != checklists::ListState::Missing);
}

void GageTable::AddGage(const checklists::Gage& gage) {
    const int row = table_->rowCount();
    table_->insertRow(row);
    table_->setItem(row, kId, new QTableWidgetItem(QString::fromStdString(gage.id)));
    table_->setItem(row, kName, new QTableWidgetItem(QString::fromStdString(gage.name)));
    auto* due = new QDateEdit(DateOf(gage.due), table_);
    due->setCalendarPopup(true);
    due->setDisplayFormat(QStringLiteral("yyyy-MM-dd")); // As in the file, and the same in every country
    table_->setCellWidget(row, kDue, due);
    auto* use = new QComboBox(table_);
    use->addItems({tr("In use"), tr("Out of use")});
    use->setCurrentIndex(gage.inUse ? 0 : 1);
    table_->setCellWidget(row, kUse, use);
    auto* state = new QTableWidgetItem();
    state->setFlags(Qt::ItemIsEnabled);
    table_->setItem(row, kState, state);
    ShowState(row);
    const auto update = [this, state] { ShowState(state->row()); };
    connect(due, &QDateEdit::dateChanged, this, update);
    connect(use, &QComboBox::currentIndexChanged, this, update);
}

void GageTable::ShowState(int row) {
    checklists::GageList one;
    one.warnDays = list_.warnDays;
    one.gages = {{"this", {}, DayOf(qobject_cast<const QDateEdit*>(table_->cellWidget(row, kDue))->date()),
                  qobject_cast<const QComboBox*>(table_->cellWidget(row, kUse))->currentIndex() == 0}};
    const auto state = one.StateOf("this", DayOf(QDate::currentDate()));
    auto* cell = table_->item(row, kState);
    cell->setText(NameOf(state));
    auto font = cell->font();
    font.setBold(state == GageState::Overdue || state == GageState::DueSoon);
    cell->setFont(font);
}

core::Result<checklists::GageList> GageTable::Gages() const {
    using Out = core::Result<checklists::GageList>;
    auto list = list_;
    list.gages.clear();
    for (int row = 0; row < table_->rowCount(); ++row) {
        const auto text = [this, row](int column) { return table_->item(row, column)->text().trimmed().toStdString(); };
        const auto id = text(kId);
        if (id.empty()) {
            return Out::Failure(tr("The gage in row %1 has no ID.").arg(row + 1).toStdString());
        }
        if (list.Find(id)) {
            return Out::Failure(tr("The gage %1 is in the list twice.").arg(QString::fromStdString(id)).toStdString());
        }
        list.gages.push_back({id, text(kName), DayOf(qobject_cast<const QDateEdit*>(table_->cellWidget(row, kDue))->date()),
                              qobject_cast<const QComboBox*>(table_->cellWidget(row, kUse))->currentIndex() == 0});
    }
    return Out::Success(std::move(list));
}

} // namespace instructor::desktop
