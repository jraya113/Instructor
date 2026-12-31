#include "step_editor.hpp"

#include "instructor/core/fixtures.hpp"
#include "instructor/voice/conversation.hpp"
#include "instruction_text.hpp"
#include "media_list.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <initializer_list>

namespace instructor::desktop {

namespace {

constexpr int kIdRole = Qt::UserRole;
constexpr int kRoomAroundText = 24; // In a narrow button

/// From where a part can come. The names fit the view that a model opens with.
struct Side {
    const char* name;
    core::Direction direction;
};
constexpr std::array kSides{Side{QT_TRANSLATE_NOOP("StepEditor", "from above"), {0, 0, 1}},   Side{QT_TRANSLATE_NOOP("StepEditor", "from below"), {0, 0, -1}},
                            Side{QT_TRANSLATE_NOOP("StepEditor", "from the front"), {0, -1, 0}}, Side{QT_TRANSLATE_NOOP("StepEditor", "from the back"), {0, 1, 0}},
                            Side{QT_TRANSLATE_NOOP("StepEditor", "from the right"), {1, 0, 0}},  Side{QT_TRANSLATE_NOOP("StepEditor", "from the left"), {-1, 0, 0}},
                            Side{QT_TRANSLATE_NOOP("StepEditor", "without moving"), {0, 0, 0}}};
constexpr int kAutomatic = 0; // In the list of choices. The sides come after it.

QTableWidget* MakeTable(const QStringList& headers, int wideColumn, const QString& name) {
    auto* table = new QTableWidget(0, static_cast<int>(headers.size()));
    table->setObjectName(name);
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setSectionResizeMode(wideColumn, QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    return table;
}

/// A table or list with buttons below it
QWidget* MakePage(QWidget* table, std::initializer_list<QWidget*> all) {
    auto* box = new QWidget();
    auto* rows = new QVBoxLayout(box);
    rows->addWidget(table);
    auto* buttons = new QHBoxLayout();
    for (auto* button : all) {
        buttons->addWidget(button);
    }
    buttons->addStretch();
    rows->addLayout(buttons);
    return box;
}

void RemoveSelectedRows(QTableWidget* table) {
    for (int row = table->rowCount() - 1; row >= 0; --row) {
        if (table->selectionModel()->isRowSelected(row)) {
            table->removeRow(row);
        }
    }
}

} // namespace

StepEditor::StepEditor(QWidget* parent) : QWidget(parent) {
    auto* rows = new QVBoxLayout(this);

    steps_ = new QListWidget(this);
    steps_->setObjectName(QStringLiteral("steps"));
    steps_->setDragDropMode(QAbstractItemView::InternalMove);
    steps_->setToolTip(tr("Drag a step to move it. Double-click the name of a phase to change it."));
    rows->addWidget(steps_, 1);

    auto* add = new QPushButton(tr("Add step"), this);
    add->setObjectName(QStringLiteral("addStep"));
    removeStep_ = new QPushButton(tr("Remove"), this);
    removeStep_->setObjectName(QStringLiteral("removeStep"));
    moveUp_ = new QPushButton(tr("Up"), this);
    moveUp_->setObjectName(QStringLiteral("moveUp"));
    moveDown_ = new QPushButton(tr("Down"), this);
    moveDown_->setObjectName(QStringLiteral("moveDown"));
    auto* stepButtons = new QHBoxLayout();
    auto* stations = new QPushButton(tr("Stations..."), this);
    stations->setObjectName(QStringLiteral("stations"));
    stations->setToolTip(tr("Divides the work between stations and people"));
    addPhase_ = new QPushButton(tr("Add phase"), this);
    addPhase_->setObjectName(QStringLiteral("addPhase"));
    addPhase_->setToolTip(tr("Groups the steps: begins a phase with this step"));
    for (auto* button : {add, removeStep_, moveUp_, moveDown_, addPhase_, stations}) {
        stepButtons->addWidget(button);
    }
    for (auto* button : {moveUp_, moveDown_}) { // Short words. The 3D view needs the room more.
        button->setFixedWidth(button->fontMetrics().horizontalAdvance(button->text()) + kRoomAroundText);
    }
    rows->addLayout(stepButtons);

    details_ = new QWidget(this);
    auto* details = new QVBoxLayout(details_);
    details->setContentsMargins(0, 0, 0, 0);
    auto* form = new QFormLayout();
    title_ = new QLineEdit(details_);
    title_->setObjectName(QStringLiteral("stepTitle"));
    text_ = new InstructionText(details_);
    text_->setObjectName(QStringLiteral("stepText"));
    text_->setTabChangesFocus(true);
    form->addRow(tr("Title"), title_);
    form->addRow(tr("Instruction"), text_);
    where_ = new QComboBox(details_);
    where_->setObjectName(QStringLiteral("where"));
    after_ = new QToolButton(details_);
    after_->setObjectName(QStringLiteral("after"));
    after_->setToolTip(tr("Steps of other people that have to be finished before this one"));
    after_->setPopupMode(QToolButton::InstantPopup);
    after_->setMenu(new QMenu(after_));
    auto* who = new QHBoxLayout();
    who->addWidget(where_, 1);
    who->addWidget(after_);
    form->addRow(tr("Who"), who);
    details->addLayout(form, 1);

    parts_ = new QListWidget(details_);
    parts_->setObjectName(QStringLiteral("stepParts"));
    parts_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    addParts_ = new QPushButton(tr("Add selected parts"), details_);
    addParts_->setObjectName(QStringLiteral("addParts"));
    auto* removeParts = new QPushButton(tr("Remove"), details_);
    tabs_ = new QTabWidget(details_);
    arrival_ = new QComboBox(details_);
    arrival_->setObjectName(QStringLiteral("arrival"));
    arrival_->setToolTip(tr("From where the selected parts come to their places"));
    arrival_->addItem(tr("Comes: automatic"));
    for (const auto& side : kSides) {
        arrival_->addItem(tr("Comes: %1").arg(tr(side.name)));
    }
    tabs_->addTab(MakePage(parts_, {addParts_, removeParts, arrival_}), {});

    fasteners_ = MakeTable({tr("Fastener"), tr("Size"), tr("Torque"), tr("Count")}, 0, QStringLiteral("fasteners"));
    auto* fill = new QPushButton(tr("Find in parts"), details_);
    fill->setObjectName(QStringLiteral("fillFasteners"));
    fill->setToolTip(tr("Adds the screws, nuts and washers among the parts of this step"));
    auto* addFastener = new QPushButton(tr("Add"), details_);
    auto* removeFastener = new QPushButton(tr("Remove"), details_);
    tabs_->addTab(MakePage(fasteners_, {fill, addFastener, removeFastener}), {});

    tools_ = MakeTable({tr("Tool"), tr("Setting"), tr("Count")}, 0, QStringLiteral("tools"));
    auto* addTool = new QPushButton(tr("Add tool"), details_);
    addTool->setObjectName(QStringLiteral("addTool"));
    auto* library = new QPushButton(tr("From library..."), details_);
    library->setObjectName(QStringLiteral("toolLibrary"));
    library->setToolTip(tr("Adds a common hand tool with its picture"));
    auto* toolPicture = new QPushButton(tr("Picture..."), details_);
    toolPicture->setToolTip(tr("Shows the selected tool with a picture"));
    auto* removeTool = new QPushButton(tr("Remove"), details_);
    tools_->setIconSize(kToolPicture);
    tabs_->addTab(MakePage(tools_, {library, addTool, toolPicture, removeTool}), {});

    notes_ = MakeTable({tr("Kind"), tr("Text"), tr("Asks for")}, 1, QStringLiteral("notes"));
    auto* addNote = new QPushButton(tr("Add note"), details_);
    addNote->setObjectName(QStringLiteral("addNote"));
    auto* removeNote = new QPushButton(tr("Remove"), details_);
    auto* question = new QPushButton(tr("Asks for..."), details_);
    question->setToolTip(tr("Lets the selected check ask for a measurement or an answer"));
    tabs_->addTab(MakePage(notes_, {addNote, question, removeNote}), {});

    media_ = new MediaList(details_);
    tabs_->addTab(media_, {});
    details->addWidget(tabs_, 2);
    rows->addWidget(details_, 3);

    connect(this, &StepEditor::edited, this, &StepEditor::UpdateTabNames);
    connect(media_, &MediaList::edited, this, &StepEditor::edited);
    connect(add, &QPushButton::clicked, this, [this] { AddStep(); });
    connect(removeStep_, &QPushButton::clicked, this, &StepEditor::RemoveStep);
    connect(moveUp_, &QPushButton::clicked, this, [this] { MoveStep(-1); });
    connect(moveDown_, &QPushButton::clicked, this, [this] { MoveStep(1); });
    connect(steps_->model(), &QAbstractItemModel::rowsMoved, this, [this](const QModelIndex&, int from, int, const QModelIndex&, int before) {
        RowDragged(from, before > from ? before - 1 : before);
    });
    connect(steps_, &QListWidget::itemChanged, this, [this](const QListWidgetItem* item) { PhaseNamed(*item); });
    connect(addPhase_, &QPushButton::clicked, this, &StepEditor::AddPhase);
    connect(steps_, &QListWidget::currentRowChanged, this, [this] {
        ShowCurrent();
        emit currentStepChanged();
    });
    connect(stations, &QPushButton::clicked, this, &StepEditor::EditStations);
    connect(where_, &QComboBox::activated, this, &StepEditor::ChoosePlace);
    connect(after_->menu(), &QMenu::aboutToShow, this, &StepEditor::FillAfterMenu);
    connect(title_, &QLineEdit::textEdited, this, &StepEditor::SetTitle);
    connect(text_, &QPlainTextEdit::textChanged, this, [this] {
        if (auto* step = Current()) {
            step->text = text_->toPlainText().toStdString();
            emit edited();
        }
    });
    connect(parts_, &QListWidget::itemSelectionChanged, this, &StepEditor::ShowArrival);
    connect(arrival_, &QComboBox::activated, this, &StepEditor::ChooseArrival);
    connect(addParts_, &QPushButton::clicked, this, &StepEditor::AddParts);
    connect(removeParts, &QPushButton::clicked, this, &StepEditor::RemoveParts);
    connect(fasteners_, &QTableWidget::cellChanged, this, &StepEditor::ReadFasteners);
    connect(fill, &QPushButton::clicked, this, &StepEditor::FillFasteners);
    connect(addFastener, &QPushButton::clicked, this, [this] {
        AddFastenerRow({tr("New fastener").toStdString(), {}, {}, 1});
        ReadFasteners();
        fasteners_->editItem(fasteners_->item(fasteners_->rowCount() - 1, 0));
    });
    connect(removeFastener, &QPushButton::clicked, this, [this] {
        RemoveSelectedRows(fasteners_);
        ReadFasteners();
    });
    connect(tools_, &QTableWidget::cellChanged, this, &StepEditor::ReadTools);
    connect(notes_, &QTableWidget::cellChanged, this, &StepEditor::ReadNotes);
    connect(addTool, &QPushButton::clicked, this, [this] {
        AddToolRow({tr("New tool").toStdString(), {}, 1, {}});
        ReadTools();
        tools_->editItem(tools_->item(tools_->rowCount() - 1, 0));
    });
    connect(library, &QPushButton::clicked, this, &StepEditor::ChooseTool);
    connect(toolPicture, &QPushButton::clicked, this, &StepEditor::ChooseToolPicture);
    connect(removeTool, &QPushButton::clicked, this, [this] {
        RemoveSelectedRows(tools_);
        ReadTools();
        if (project_) {
            project_->RemoveUnusedMedia();
        }
    });
    connect(addNote, &QPushButton::clicked, this, [this] {
        AddNoteRow({core::NoteKind::Warning, {}});
        ReadNotes();
        notes_->editItem(notes_->item(notes_->rowCount() - 1, 1));
    });
    connect(question, &QPushButton::clicked, this, &StepEditor::ChooseQuestion);
    connect(removeNote, &QPushButton::clicked, this, [this] {
        RemoveSelectedRows(notes_);
        ReadNotes();
    });
    ShowCurrent();
}

void StepEditor::SetProject(core::Project* project) {
    project_ = project;
    FillSteps(0);
}

void StepEditor::ShowAgain(std::size_t step) {
    const QString before = text_->toPlainText();
    int cursor = text_->textCursor().position();
    const bool isSameStep = CurrentStep() == step;
    FillSteps(static_cast<int>(step));
    if (!isSameStep) {
        return;
    }
    if (const QString now = text_->toPlainText(); now != before) {
        const auto same = std::ranges::mismatch(before, now).in2 - now.begin();
        const auto rest = std::min(before.size(), now.size()) - same;
        qsizetype end = 0; // How much is the same behind the difference
        while (end < rest && before[before.size() - 1 - end] == now[now.size() - 1 - end]) {
            ++end;
        }
        cursor = static_cast<int>(now.size() - end);
    }
    auto place = text_->textCursor();
    place.setPosition(cursor);
    text_->setTextCursor(place);
}

void StepEditor::ShowTabOf(core::ChangeKind kind) {
    using core::ChangeKind;
    constexpr std::array kTabs{ChangeKind::StepParts, ChangeKind::StepFasteners, ChangeKind::StepTools, ChangeKind::StepNotes, ChangeKind::StepMedia};
    if (const auto tab = std::ranges::find(kTabs, kind); tab != kTabs.end()) {
        tabs_->setCurrentIndex(static_cast<int>(tab - kTabs.begin()));
    }
}

void StepEditor::SetSelectedParts(const std::set<std::string>& ids) {
    selected_ = ids;
    UpdateButtons();
}

std::optional<std::size_t> StepEditor::CurrentStep() const {
    const int row = steps_->currentRow();
    if (!project_ || row < 0 || PhaseIn(row)) {
        return std::nullopt;
    }
    const std::size_t step = StepsAbove(row);
    return step < project_->steps.size() ? std::optional(step) : std::nullopt;
}

core::Step* StepEditor::Current() {
    const auto position = CurrentStep();
    return position ? &project_->steps[*position] : nullptr;
}

void StepEditor::FillSteps(int current) {
    {
        const QSignalBlocker quiet(steps_);
        steps_->clear();
        AddRows();
        const int count = project_ ? static_cast<int>(project_->steps.size()) : 0;
        steps_->setCurrentRow(count == 0 ? 0 : RowOf(static_cast<std::size_t>(std::clamp(current, 0, count - 1))));
    }
    ShowCurrent();
    emit currentStepChanged();
}

void StepEditor::ShowCurrent() {
    const QSignalBlocker quietText(text_);
    const QSignalBlocker quietFasteners(fasteners_);
    const QSignalBlocker quietTools(tools_);
    const QSignalBlocker quietNotes(notes_);
    const core::Step none;
    const auto* step = Current();
    details_->setEnabled(step != nullptr);
    const auto& shown = step ? *step : none;
    title_->setText(QString::fromStdString(shown.title));
    text_->setPlainText(QString::fromStdString(shown.text));
    ShowPlaces();
    ShowParts(shown);
    fasteners_->setRowCount(0);
    for (const auto& fastener : shown.fasteners) {
        AddFastenerRow(fastener);
    }
    tools_->setRowCount(0);
    for (const auto& tool : shown.tools) {
        AddToolRow(tool);
    }
    notes_->setRowCount(0);
    for (const auto& note : shown.notes) {
        AddNoteRow(note);
    }
    media_->Show(project_, Current());
    UpdateButtons();
    UpdateTabNames();
}

void StepEditor::ShowParts(const core::Step& step) {
    parts_->clear();
    for (const auto& id : step.parts) {
        const auto* node = FindNode(project_->model, id);
        auto* item = new QListWidgetItem(node ? QString::fromStdString(node->name) : tr("%1 (not in the model)").arg(QString::fromStdString(id)));
        item->setData(kIdRole, QString::fromStdString(id));
        parts_->addItem(item);
    }
    ShowArrival();
}

void StepEditor::ShowArrival() {
    const auto* step = Current();
    const auto* item = parts_->selectedItems().value(0);
    arrival_->setEnabled(step && item);
    int choice = kAutomatic;
    if (step && item) {
        if (const auto chosen = step->arrivals.find(item->data(kIdRole).toString().toStdString()); chosen != step->arrivals.end()) {
            const auto side = std::ranges::find(kSides, chosen->second, &Side::direction);
            choice = side == kSides.end() ? -1 : static_cast<int>(side - kSides.begin()) + 1; // -1 shows nothing
        }
    }
    arrival_->setCurrentIndex(choice);
}

void StepEditor::ChooseArrival() {
    auto* step = Current();
    if (!step) {
        return;
    }
    const int choice = arrival_->currentIndex();
    for (const auto* item : parts_->selectedItems()) {
        const auto id = item->data(kIdRole).toString().toStdString();
        if (choice == kAutomatic) {
            step->arrivals.erase(id);
        } else {
            step->arrivals[id] = kSides.at(static_cast<std::size_t>(choice - 1)).direction;
        }
    }
    emit edited();
    emit arrivalChosen();
}

void StepEditor::GoTo(std::size_t step) {
    if (project_ && step < project_->steps.size()) {
        steps_->setCurrentRow(RowOf(step));
    }
}

void StepEditor::SetTitle(const QString& title) {
    if (auto* step = Current()) {
        step->title = title.toStdString();
        steps_->currentItem()->setText(LabelOf(*CurrentStep()));
        if (title_->text() != title) { // The cursor stays when the title comes from there.
            title_->setText(title);
        }
        emit edited();
    }
}

void StepEditor::Write(const QString& phrase) {
    if (const auto* step = Current()) {
        const auto added = voice::WithPhrase(step->text, phrase.toStdString()).substr(step->text.size());
        auto cursor = text_->textCursor();
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(QString::fromStdString(added)); // The user can undo this.
        text_->setTextCursor(cursor);
        text_->ensureCursorVisible();
    }
}

void StepEditor::AddStep(const QString& title) {
    if (!project_) {
        return;
    }
    const auto current = CurrentStep();
    const auto phase = PhaseIn(steps_->currentRow());
    const std::size_t position = current ? *current + 1 : phase ? StepsAbove(steps_->currentRow()) : 0;
    project_->AddStep(position).title = title.toStdString();
    if (phase) {
        project_->steps[position].phase = *phase; // Right below its name
    }
    FillSteps(static_cast<int>(position));
    title_->setFocus();
    emit edited();
}

void StepEditor::AddParts() {
    auto* step = Current();
    if (!step) {
        return;
    }
    for (const auto& id : selected_) {
        if (core::IsFixture(project_->model, id)) {
            continue; // No step adds it.
        }
        for (auto& other : project_->steps) { // A part is put on only once.
            std::erase(other.parts, id);
            other.arrivals.erase(id);
        }
        step->parts.push_back(id);
    }
    ShowParts(*step);
    emit edited();
}

void StepEditor::RemoveParts() {
    if (auto* step = Current()) {
        for (const auto* item : parts_->selectedItems()) {
            const auto id = item->data(kIdRole).toString().toStdString();
            std::erase(step->parts, id);
            step->arrivals.erase(id);
        }
        ShowParts(*step);
        emit edited();
    }
}

void StepEditor::UpdateTabNames() {
    const auto* step = Current();
    const auto name = [](const QString& text, std::size_t count) {
        return count == 0 ? text : QStringLiteral("%1 (%2)").arg(text).arg(count);
    };
    tabs_->setTabText(0, name(tr("Parts"), step ? step->parts.size() : 0));
    tabs_->setTabText(1, name(tr("Fasteners"), step ? step->fasteners.size() : 0));
    tabs_->setTabText(2, name(tr("Tools"), step ? step->tools.size() : 0));
    tabs_->setTabText(3, name(tr("Checks"), step ? step->notes.size() : 0));
    tabs_->setTabText(4, name(tr("Media"), step ? step->attachments.size() : 0));
}

void StepEditor::UpdateButtons() {
    const int row = steps_->currentRow();
    const bool hasStep = CurrentStep().has_value();
    const auto phase = PhaseIn(row);
    removeStep_->setEnabled(hasStep || phase);
    moveUp_->setEnabled(phase ? *phase != project_->phases.front().id : hasStep && row > 0);
    moveDown_->setEnabled(phase ? *phase != project_->phases.back().id : hasStep && row + 1 < steps_->count());
    const auto isProduct = [this](const auto& id) { return !core::IsFixture(project_->model, id); };
    addParts_->setEnabled(hasStep && std::ranges::any_of(selected_, isProduct));
}

} // namespace instructor::desktop
