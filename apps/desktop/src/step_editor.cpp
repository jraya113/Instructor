#include "step_editor.hpp"

#include "instructor/core/fasteners.hpp"
#include "media_file.hpp"
#include "media_list.hpp"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <initializer_list>

namespace instructor::desktop {

namespace {

constexpr int kIdRole = Qt::UserRole;
constexpr int kMediaRole = Qt::UserRole; // Of the name of a tool
constexpr int kLargestCount = 999;
constexpr QSize kToolPicture{48, 36};
constexpr auto kPictureFolderSetting = "lastPictureFolder";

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

QString CellText(const QTableWidget* table, int row, int column) {
    const auto* item = table->item(row, column);
    return item ? item->text() : QString();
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

QSpinBox* MakeCount(int value, QWidget* parent) {
    auto* count = new QSpinBox(parent);
    count->setRange(1, kLargestCount);
    count->setValue(value);
    return count;
}

int CountIn(const QTableWidget* table, int row, int column) {
    const auto* count = qobject_cast<const QSpinBox*>(table->cellWidget(row, column));
    return count ? count->value() : 1;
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
    connect(add, &QPushButton::clicked, this, &StepEditor::AddStep);
    connect(removeStep_, &QPushButton::clicked, this, &StepEditor::RemoveStep);
    connect(moveUp_, &QPushButton::clicked, this, [this] { MoveStep(-1); });
    connect(moveDown_, &QPushButton::clicked, this, [this] { MoveStep(1); });
    connect(steps_, &QListWidget::currentRowChanged, this, [this] {
        ShowCurrent();
        emit currentStepChanged();
    });
    connect(title_, &QLineEdit::textEdited, this, [this](const QString& text) {
        if (auto* step = Current()) {
            step->title = text.toStdString();
            steps_->currentItem()->setText(StepLabel(*CurrentStep(), *step));
            emit edited();
        }
    });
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

void StepEditor::AddStep() {
    if (!project_) {
        return;
    }
    const auto current = CurrentStep();
    const std::size_t position = current ? *current + 1 : 0;
    project_->AddStep(position);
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

void StepEditor::AddFastenerRow(const core::Fastener& fastener) {
    const QSignalBlocker quiet(fasteners_);
    const int row = fasteners_->rowCount();
    fasteners_->insertRow(row);
    fasteners_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(fastener.name)));
    fasteners_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(fastener.size)));
    fasteners_->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(fastener.torque)));
    auto* count = MakeCount(fastener.count, fasteners_);
    fasteners_->setCellWidget(row, 3, count);
    connect(count, &QSpinBox::valueChanged, this, &StepEditor::ReadFasteners);
}

void StepEditor::ReadFasteners() {
    auto* step = Current();
    if (!step) {
        return;
    }
    step->fasteners.clear();
    for (int row = 0; row < fasteners_->rowCount(); ++row) {
        step->fasteners.push_back({CellText(fasteners_, row, 0).toStdString(), CellText(fasteners_, row, 1).toStdString(),
                                   CellText(fasteners_, row, 2).toStdString(), CountIn(fasteners_, row, 3)});
    }
    emit edited();
}

void StepEditor::FillFasteners() {
    const auto* step = Current();
    if (!step) {
        return;
    }
    for (const auto& found : FastenersIn(project_->model, *step)) {
        const auto isSame = [&found](const auto& other) { return other.name == found.name && other.size == found.size; };
        if (std::none_of(step->fasteners.begin(), step->fasteners.end(), isSame)) { // What the user wrote stays.
            AddFastenerRow(found);
        }
    }
    ReadFasteners();
}

void StepEditor::AddToolRow(const core::Tool& tool) {
    const QSignalBlocker quiet(tools_);
    const int row = tools_->rowCount();
    tools_->insertRow(row);
    auto* name = new QTableWidgetItem(QString::fromStdString(tool.name));
    if (const auto picture = project_->media.find(tool.picture); picture != project_->media.end()) {
        name->setIcon(QIcon(QPixmap::fromImage(PictureFrom(picture->second, kToolPicture))));
        tools_->setRowHeight(row, kToolPicture.height() + 4);
    }
    name->setData(kMediaRole, QString::fromStdString(tool.picture));
    tools_->setItem(row, 0, name);
    tools_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(tool.setting)));
    auto* count = MakeCount(tool.count, tools_);
    tools_->setCellWidget(row, 2, count);
    connect(count, &QSpinBox::valueChanged, this, &StepEditor::ReadTools);
}

void StepEditor::ReadTools() {
    auto* step = Current();
    if (!step) {
        return;
    }
    step->tools.clear();
    for (int row = 0; row < tools_->rowCount(); ++row) {
        const auto* name = tools_->item(row, 0);
        step->tools.push_back({CellText(tools_, row, 0).toStdString(), CellText(tools_, row, 1).toStdString(), CountIn(tools_, row, 2),
                               name ? name->data(kMediaRole).toString().toStdString() : std::string()});
    }
    emit edited();
}

QString StepEditor::SetToolPicture(const QString& path) {
    auto* step = Current();
    const int row = tools_->currentRow();
    if (!step || row < 0) {
        return tr("Choose a tool first.");
    }
    MediaFile file;
    if (!path.isEmpty()) {
        if (const QString problem = ReadMediaFile(path, file); !problem.isEmpty()) {
            return problem;
        }
        if (file.kind != core::MediaKind::Picture) {
            return tr("%1 is not a picture.").arg(QFileInfo(path).fileName());
        }
    }
    step->tools[static_cast<std::size_t>(row)].picture = path.isEmpty() ? std::string() : project_->AddMedia(file.name.toStdString(), std::move(file.bytes));
    project_->RemoveUnusedMedia();
    ShowCurrent();
    tools_->selectRow(row);
    emit edited();
    return {};
}

void StepEditor::ChooseToolPicture() {
    const auto* step = Current();
    const int row = tools_->currentRow();
    if (step && row >= 0 && !step->tools[static_cast<std::size_t>(row)].picture.empty()) {
        QMessageBox box(QMessageBox::Question, tr("Picture of the tool"), tr("The tool already has a picture."), QMessageBox::Cancel, this);
        const auto* another = box.addButton(tr("Choose another"), QMessageBox::AcceptRole);
        const auto* remove = box.addButton(tr("Remove it"), QMessageBox::DestructiveRole);
        box.exec();
        if (box.clickedButton() == remove) {
            SetToolPicture({});
        }
        if (box.clickedButton() != another) {
            return;
        }
    }
    QSettings settings;
    const QString path = QFileDialog::getOpenFileName(this, tr("Picture of the tool"), settings.value(kPictureFolderSetting).toString(),
                                                      tr("Pictures (*.png *.jpg *.jpeg);;All files (*)"));
    if (path.isEmpty()) {
        return;
    }
    settings.setValue(kPictureFolderSetting, QFileInfo(path).absolutePath());
    if (const QString problem = SetToolPicture(path); !problem.isEmpty()) {
        QMessageBox::warning(this, tr("Not added"), problem.toHtmlEscaped());
    }
}

void StepEditor::AddNoteRow(const core::Note& note) {
    const QSignalBlocker quiet(notes_);
    const int row = notes_->rowCount();
    notes_->insertRow(row);
    auto* kind = new QComboBox(notes_);
    kind->addItem(tr("Info"), static_cast<int>(core::NoteKind::Info));
    kind->addItem(tr("Caution"), static_cast<int>(core::NoteKind::Caution));
    kind->addItem(tr("Warning"), static_cast<int>(core::NoteKind::Warning));
    kind->addItem(tr("Check"), static_cast<int>(core::NoteKind::Check));
    kind->setCurrentIndex(kind->findData(static_cast<int>(note.kind)));
    notes_->setCellWidget(row, 0, kind);
    notes_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(note.text)));
    connect(kind, &QComboBox::currentIndexChanged, this, &StepEditor::ReadNotes);
}

void StepEditor::ReadNotes() {
    auto* step = Current();
    if (!step) {
        return;
    }
    step->notes.clear();
    for (int row = 0; row < notes_->rowCount(); ++row) {
        const auto* kind = qobject_cast<const QComboBox*>(notes_->cellWidget(row, 0));
        step->notes.push_back({kind ? static_cast<core::NoteKind>(kind->currentData().toInt()) : core::NoteKind::Info,
                               CellText(notes_, row, 1).toStdString()});
    }
    emit edited();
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
