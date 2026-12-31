#include "step_editor.hpp"

#include "instructor/voice/conversation.hpp"
#include "media_list.hpp"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <initializer_list>

namespace instructor::desktop {

namespace {

constexpr int kIdRole = Qt::UserRole;

QString StepLabel(std::size_t position, const core::Step& step) {
    const QString title = step.title.empty() ? StepEditor::tr("Without a title") : QString::fromStdString(step.title);
    return QStringLiteral("%1. %2").arg(position + 1).arg(title);
}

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
QWidget* MakePage(QWidget* table, std::initializer_list<QPushButton*> all) {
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
    rows->addWidget(steps_, 1);

    auto* add = new QPushButton(tr("Add step"), this);
    add->setObjectName(QStringLiteral("addStep"));
    removeStep_ = new QPushButton(tr("Remove"), this);
    moveUp_ = new QPushButton(tr("Up"), this);
    moveUp_->setObjectName(QStringLiteral("moveUp"));
    moveDown_ = new QPushButton(tr("Down"), this);
    auto* stepButtons = new QHBoxLayout();
    for (auto* button : {add, removeStep_, moveUp_, moveDown_}) {
        stepButtons->addWidget(button);
    }
    rows->addLayout(stepButtons);

    details_ = new QWidget(this);
    auto* details = new QVBoxLayout(details_);
    details->setContentsMargins(0, 0, 0, 0);
    auto* form = new QFormLayout();
    title_ = new QLineEdit(details_);
    title_->setObjectName(QStringLiteral("stepTitle"));
    text_ = new QPlainTextEdit(details_);
    text_->setObjectName(QStringLiteral("stepText"));
    text_->setTabChangesFocus(true);
    form->addRow(tr("Title"), title_);
    form->addRow(tr("Instruction"), text_);
    details->addLayout(form, 1);

    parts_ = new QListWidget(details_);
    parts_->setObjectName(QStringLiteral("stepParts"));
    parts_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    addParts_ = new QPushButton(tr("Add selected parts"), details_);
    addParts_->setObjectName(QStringLiteral("addParts"));
    auto* removeParts = new QPushButton(tr("Remove"), details_);
    tabs_ = new QTabWidget(details_);
    tabs_->addTab(MakePage(parts_, {addParts_, removeParts}), {});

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
    auto* toolPicture = new QPushButton(tr("Picture..."), details_);
    toolPicture->setToolTip(tr("Shows the selected tool with a picture"));
    auto* removeTool = new QPushButton(tr("Remove"), details_);
    tools_->setIconSize(kToolPicture);
    tabs_->addTab(MakePage(tools_, {addTool, toolPicture, removeTool}), {});

    notes_ = MakeTable({tr("Kind"), tr("Text")}, 1, QStringLiteral("notes"));
    auto* addNote = new QPushButton(tr("Add note"), details_);
    addNote->setObjectName(QStringLiteral("addNote"));
    auto* removeNote = new QPushButton(tr("Remove"), details_);
    tabs_->addTab(MakePage(notes_, {addNote, removeNote}), {});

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
    connect(steps_, &QListWidget::currentRowChanged, this, [this] {
        ShowCurrent();
        emit currentStepChanged();
    });
    connect(title_, &QLineEdit::textEdited, this, &StepEditor::SetTitle);
    connect(text_, &QPlainTextEdit::textChanged, this, [this] {
        if (auto* step = Current()) {
            step->text = text_->toPlainText().toStdString();
            emit edited();
        }
    });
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

void StepEditor::SetSelectedParts(const std::set<std::string>& ids) {
    selected_ = ids;
    UpdateButtons();
}

std::optional<std::size_t> StepEditor::CurrentStep() const {
    const int row = steps_->currentRow();
    if (!project_ || row < 0 || static_cast<std::size_t>(row) >= project_->steps.size()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(row);
}

core::Step* StepEditor::Current() {
    const auto position = CurrentStep();
    return position ? &project_->steps[*position] : nullptr;
}

void StepEditor::FillSteps(int current) {
    {
        const QSignalBlocker quiet(steps_);
        steps_->clear();
        for (std::size_t i = 0; project_ && i < project_->steps.size(); ++i) {
            steps_->addItem(StepLabel(i, project_->steps[i]));
        }
        steps_->setCurrentRow(std::min(current, steps_->count() - 1));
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
}

void StepEditor::GoTo(std::size_t step) {
    if (project_ && step < project_->steps.size()) {
        steps_->setCurrentRow(static_cast<int>(step));
    }
}

void StepEditor::SetTitle(const QString& title) {
    if (auto* step = Current()) {
        step->title = title.toStdString();
        steps_->currentItem()->setText(StepLabel(*CurrentStep(), *step));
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
    const std::size_t position = current ? *current + 1 : 0;
    project_->AddStep(position).title = title.toStdString();
    FillSteps(static_cast<int>(position));
    title_->setFocus();
    emit edited();
}

void StepEditor::RemoveStep() {
    if (const auto position = CurrentStep()) {
        project_->RemoveStep(*position);
        project_->RemoveUnusedMedia();
        FillSteps(static_cast<int>(*position));
        emit edited();
    }
}

void StepEditor::MoveStep(int by) {
    const int from = steps_->currentRow();
    const int to = from + by;
    if (CurrentStep() && to >= 0 && to < steps_->count()) {
        project_->MoveStep(static_cast<std::size_t>(from), static_cast<std::size_t>(to));
        FillSteps(to);
        emit edited();
    }
}

void StepEditor::AddParts() {
    auto* step = Current();
    if (!step) {
        return;
    }
    for (const auto& id : selected_) {
        for (auto& other : project_->steps) { // A part is put on only once.
            std::erase(other.parts, id);
        }
        step->parts.push_back(id);
    }
    ShowParts(*step);
    emit edited();
}

void StepEditor::RemoveParts() {
    if (auto* step = Current()) {
        for (const auto* item : parts_->selectedItems()) {
            std::erase(step->parts, item->data(kIdRole).toString().toStdString());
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
    removeStep_->setEnabled(hasStep);
    moveUp_->setEnabled(hasStep && row > 0);
    moveDown_->setEnabled(hasStep && row + 1 < steps_->count());
    addParts_->setEnabled(hasStep && !selected_.empty());
}

} // namespace instructor::desktop
