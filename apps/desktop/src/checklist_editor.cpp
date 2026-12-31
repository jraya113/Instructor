#include "checklist_editor.hpp"

#include "instructor/checklists/standard.hpp"
#include "question_dialog.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace instructor::desktop {

using core::When;

namespace {

constexpr int kStopColumn = 3;

QString MomentName(When when) {
    switch (when) {
    case When::UnitStart: return ChecklistEditor::tr("Before each unit");
    case When::UnitEnd: return ChecklistEditor::tr("After the last step of each unit");
    case When::ShiftStart: return ChecklistEditor::tr("Start of a shift");
    case When::ShiftEnd: return ChecklistEditor::tr("End of a shift");
    case When::Step: break; // Only in records
    }
    return {};
}

} // namespace

ChecklistEditor::ChecklistEditor(std::vector<When> moments, std::vector<core::Station> stations, QWidget* parent)
    : QWidget(parent), moments_(std::move(moments)), stations_(std::move(stations)) {
    auto* columns = new QHBoxLayout(this);
    columns->setContentsMargins(0, 0, 0, 0);
    MakeList();
    MakeDetails();
    ShowCurrent();
}

void ChecklistEditor::MakeList() {
    auto* rows = new QVBoxLayout();
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("checklists"));
    rows->addWidget(list_, 1);
    auto* add = new QToolButton(this);
    add->setObjectName(QStringLiteral("addChecklist"));
    add->setText(tr("Add"));
    add->setPopupMode(QToolButton::InstantPopup);
    add_ = new QMenu(add);
    add->setMenu(add_);
    remove_ = new QPushButton(tr("Remove"), this);
    remove_->setAutoDefault(false);
    auto* buttons = new QHBoxLayout();
    buttons->addWidget(add);
    buttons->addWidget(remove_);
    buttons->addStretch();
    rows->addLayout(buttons);
    static_cast<QHBoxLayout*>(layout())->addLayout(rows, 1);
    FillAddMenu();
    connect(list_, &QListWidget::currentRowChanged, this, &ChecklistEditor::ShowCurrent);
    connect(remove_, &QPushButton::clicked, this, &ChecklistEditor::RemoveChecklist);
}

void ChecklistEditor::FillAddMenu() {
    for (const auto& standard : checklists::StandardChecklists()) {
        if (std::ranges::find(moments_, standard.when) != moments_.end()) {
            add_->addAction(tr("Standard: %1").arg(QString::fromStdString(standard.title)), this, [this, &standard] { AddCopy(standard); });
        }
    }
    add_->addAction(tr("Empty checklist"), this, &ChecklistEditor::AddEmpty);
}

void ChecklistEditor::MakeDetails() {
    details_ = new QWidget(this);
    auto* rows = new QVBoxLayout(details_);
    rows->setContentsMargins(0, 0, 0, 0);
    auto* form = new QFormLayout();
    title_ = new QLineEdit(details_);
    title_->setObjectName(QStringLiteral("checklistTitle"));
    form->addRow(tr("Title"), title_);
    when_ = new QComboBox(details_);
    when_->setObjectName(QStringLiteral("checklistWhen"));
    for (const auto moment : moments_) {
        when_->addItem(MomentName(moment), static_cast<int>(moment));
    }
    form->addRow(tr("Opens"), when_);
    where_ = new QToolButton(details_);
    where_->setObjectName(QStringLiteral("checklistWhere"));
    where_->setPopupMode(QToolButton::InstantPopup);
    where_->setMenu(new QMenu(where_));
    form->addRow(tr("Where"), where_);
    rows->addLayout(form);

    questions_ = new QTreeWidget(details_);
    questions_->setObjectName(QStringLiteral("questions"));
    questions_->setRootIsDecorated(false);
    questions_->setHeaderLabels({tr("Group"), tr("Question"), tr("Answer"), tr("Stops the work")});
    questions_->header()->setStretchLastSection(false);
    questions_->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    questions_->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    rows->addWidget(questions_, 1);

    auto* add = new QPushButton(tr("Add question..."), details_);
    edit_ = new QPushButton(tr("Change..."), details_);
    removeQuestion_ = new QPushButton(tr("Remove"), details_);
    up_ = new QPushButton(tr("Up"), details_);
    down_ = new QPushButton(tr("Down"), details_);
    up_->setObjectName(QStringLiteral("questionUp"));
    removeQuestion_->setObjectName(QStringLiteral("removeQuestion"));
    auto* buttons = new QHBoxLayout();
    for (auto* button : {add, edit_, removeQuestion_, up_, down_}) {
        button->setAutoDefault(false);
        buttons->addWidget(button);
    }
    buttons->addStretch();
    rows->addLayout(buttons);
    static_cast<QHBoxLayout*>(layout())->addWidget(details_, 3);

    connect(title_, &QLineEdit::textEdited, this, [this](const QString& title) {
        Current()->title = title.toStdString();
        list_->currentItem()->setText(title);
    });
    connect(when_, &QComboBox::activated, this, [this] { Current()->when = static_cast<When>(when_->currentData().toInt()); });
    questions_->headerItem()->setToolTip(kStopColumn, tr("Work waits until the item is OK or a lead releases it. Without a tick, the operator writes a note and goes on."));
    connect(questions_, &QTreeWidget::itemDoubleClicked, this, [this](const QTreeWidgetItem*, int column) {
        if (column != kStopColumn) { // Two quick clicks on the tick
            EditQuestion();
        }
    });
    connect(questions_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item) { SetStops(*item); });
    connect(questions_, &QTreeWidget::currentItemChanged, this, &ChecklistEditor::UpdateButtons);
    connect(add, &QPushButton::clicked, this, &ChecklistEditor::AskForNewQuestion);
    connect(edit_, &QPushButton::clicked, this, &ChecklistEditor::EditQuestion);
    connect(removeQuestion_, &QPushButton::clicked, this, &ChecklistEditor::RemoveQuestion);
    connect(up_, &QPushButton::clicked, this, [this] { MoveQuestion(-1); });
    connect(down_, &QPushButton::clicked, this, [this] { MoveQuestion(1); });
}

void ChecklistEditor::SetChecklists(std::vector<core::Checklist> checklists) {
    checklists_ = std::move(checklists);
    FillList(0);
}

core::Checklist* ChecklistEditor::Current() {
    const int row = list_->currentRow();
    return row < 0 ? nullptr : &checklists_[static_cast<std::size_t>(row)];
}

void ChecklistEditor::FillList(int current) {
    {
        const QSignalBlocker quiet(list_);
        list_->clear();
        for (const auto& checklist : checklists_) {
            list_->addItem(QString::fromStdString(checklist.title));
        }
        list_->setCurrentRow(std::min(current, list_->count() - 1));
    }
    ShowCurrent();
}

void ChecklistEditor::Add(core::Checklist checklist) {
    checklists_.push_back(std::move(checklist));
    FillList(static_cast<int>(checklists_.size()) - 1);
}

void ChecklistEditor::AddCopy(const core::Checklist& checklist) {
    Add(checklists::CopyOf(checklist, core::RandomId(), checklist.title));
}

void ChecklistEditor::AddEmpty() {
    core::Checklist checklist;
    checklist.id = core::RandomId();
    checklist.title = tr("New checklist").toStdString();
    checklist.when = moments_.front();
    Add(std::move(checklist));
    title_->setFocus();
    title_->selectAll();
}

void ChecklistEditor::RemoveChecklist() {
    if (Current()) {
        const int row = list_->currentRow();
        checklists_.erase(checklists_.begin() + row);
        FillList(row);
    }
}

void ChecklistEditor::ShowCurrent() {
    const auto* checklist = Current();
    details_->setEnabled(checklist != nullptr);
    remove_->setEnabled(checklist != nullptr);
    title_->setText(checklist ? QString::fromStdString(checklist->title) : QString());
    when_->setCurrentIndex(checklist ? when_->findData(static_cast<int>(checklist->when)) : -1);
    FillStationMenu();
    ShowQuestions(0);
}

void ChecklistEditor::FillStationMenu() {
    auto* menu = where_->menu();
    menu->clear();
    const auto* checklist = Current();
    const std::vector<std::string> chosen = checklist ? checklist->stations : std::vector<std::string>();
    QStringList names;
    for (const auto& station : stations_) {
        auto* action = menu->addAction(QString::fromStdString(station.name));
        action->setCheckable(true);
        action->setChecked(std::ranges::find(chosen, station.id) != chosen.end());
        if (action->isChecked()) {
            names << action->text();
        }
        connect(action, &QAction::triggered, this, [this, id = station.id](bool isFor) { SetStation(id, isFor); });
    }
    if (const auto others = static_cast<qsizetype>(chosen.size()) - names.size(); others > 0) {
        names << tr("%n station(s) of other instructions", nullptr, static_cast<int>(others));
    }
    where_->setText(names.isEmpty() ? tr("At all stations") : names.join(QStringLiteral(", ")));
    where_->setEnabled(!stations_.empty());
}

void ChecklistEditor::SetStation(const std::string& id, bool isFor) {
    if (auto* checklist = Current()) {
        std::erase(checklist->stations, id);
        if (isFor) {
            checklist->stations.push_back(id);
        }
        // Not now, because the menu is still open.
        QMetaObject::invokeMethod(this, &ChecklistEditor::FillStationMenu, Qt::QueuedConnection);
    }
}

void ChecklistEditor::ShowQuestions(int current) {
    const QSignalBlocker quiet(questions_);
    questions_->clear();
    if (const auto* checklist = Current()) {
        for (const auto& question : checklist->questions) {
            auto* item = new QTreeWidgetItem(questions_, {QString::fromStdString(question.heading), QString::fromStdString(question.text), DescriptionOf(question)});
            item->setCheckState(kStopColumn, question.stop ? Qt::Checked : Qt::Unchecked);
        }
    }
    questions_->setCurrentItem(questions_->topLevelItem(std::min(current, questions_->topLevelItemCount() - 1)));
    UpdateButtons();
}

void ChecklistEditor::AddQuestion(const core::Question& question) {
    if (auto* checklist = Current()) {
        checklist->Add(question);
        ShowQuestions(static_cast<int>(checklist->questions.size()) - 1);
    }
}

void ChecklistEditor::AskForNewQuestion() {
    const auto* checklist = Current();
    if (!checklist) {
        return;
    }
    core::Question question;
    question.heading = checklist->questions.empty() ? std::string() : checklist->questions.back().heading;
    question.stop = checklist->when != When::ShiftEnd; // People have to be able to go home.
    if (QuestionDialog dialog(question, this); dialog.exec() == QDialog::Accepted) {
        AddQuestion(*dialog.Question());
    }
}

void ChecklistEditor::EditQuestion() {
    const int row = questions_->indexOfTopLevelItem(questions_->currentItem());
    if (row < 0) {
        return;
    }
    auto& question = Current()->questions[static_cast<std::size_t>(row)];
    if (QuestionDialog dialog(question, this); dialog.exec() == QDialog::Accepted) {
        question = *dialog.Question();
        ShowQuestions(row);
    }
}

void ChecklistEditor::SetStops(QTreeWidgetItem& item) {
    const int row = questions_->indexOfTopLevelItem(&item);
    if (auto* checklist = Current(); checklist && row >= 0) {
        checklist->questions[static_cast<std::size_t>(row)].stop = item.checkState(kStopColumn) == Qt::Checked;
    }
}

void ChecklistEditor::RemoveQuestion() {
    const int row = questions_->indexOfTopLevelItem(questions_->currentItem());
    if (row >= 0) {
        auto& questions = Current()->questions;
        questions.erase(questions.begin() + row);
        ShowQuestions(row);
    }
}

void ChecklistEditor::MoveQuestion(int by) {
    const int row = questions_->indexOfTopLevelItem(questions_->currentItem());
    if (row >= 0 && row + by >= 0 && row + by < questions_->topLevelItemCount()) {
        auto& questions = Current()->questions;
        std::swap(questions[static_cast<std::size_t>(row)], questions[static_cast<std::size_t>(row + by)]);
        ShowQuestions(row + by);
    }
}

void ChecklistEditor::UpdateButtons() {
    const int row = questions_->indexOfTopLevelItem(questions_->currentItem());
    edit_->setEnabled(row >= 0);
    removeQuestion_->setEnabled(row >= 0);
    up_->setEnabled(row > 0);
    down_->setEnabled(row >= 0 && row + 1 < questions_->topLevelItemCount());
}

} // namespace instructor::desktop
