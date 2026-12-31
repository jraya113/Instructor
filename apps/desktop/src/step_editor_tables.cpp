// The tables of fasteners, tools and notes in the step editor

#include "step_editor.hpp"

#include "instructor/core/fasteners.hpp"
#include "media_file.hpp"
#include "question_dialog.hpp"
#include "tool_dialog.hpp"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QVariant>

#include <algorithm>
#include <optional>

namespace instructor::desktop {

namespace {

constexpr int kMediaRole = Qt::UserRole; // Of the name of a tool
constexpr int kQuestionRole = Qt::UserRole; // Of the text of a note
constexpr int kLargestCount = 999;
constexpr auto kPictureFolderSetting = "lastPictureFolder";

QString CellText(const QTableWidget* table, int row, int column) {
    const auto* item = table->item(row, column);
    return item ? item->text() : QString();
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

} // namespace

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
    auto* text = new QTableWidgetItem(QString::fromStdString(note.text));
    text->setData(kQuestionRole, QVariant::fromValue(note.question));
    notes_->setItem(row, 1, text);
    auto* question = new QTableWidgetItem(note.question ? DescriptionOf(*note.question) : QString());
    question->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable); // It has a window of its own.
    notes_->setItem(row, 2, question);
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
                               CellText(notes_, row, 1).toStdString(),
                               notes_->item(row, 1)->data(kQuestionRole).value<std::optional<core::Question>>()});
    }
    emit edited();
}

void StepEditor::ChooseQuestion() {
    const auto* step = Current();
    const int row = notes_->currentRow();
    if (!step || row < 0) {
        QMessageBox::information(this, tr("Checks"), tr("Choose a check first."));
        return;
    }
    if (QuestionDialog dialog(step->notes[static_cast<std::size_t>(row)].question, CellText(notes_, row, 1), this); dialog.exec() == QDialog::Accepted) {
        SetQuestion(dialog.Question());
    }
}

void StepEditor::SetQuestion(std::optional<core::Question> question) {
    auto* step = Current();
    const int row = notes_->currentRow();
    if (!step || row < 0) {
        return;
    }
    if (question && question->id.empty()) {
        question->id = core::RandomId();
    }
    auto& note = step->notes[static_cast<std::size_t>(row)];
    note.kind = question ? core::NoteKind::Check : note.kind;
    note.question = std::move(question);
    ShowCurrent();
    notes_->selectRow(row);
    emit edited();
}

void StepEditor::ChooseTool() {
    const auto* step = Current();
    ToolDialog dialog(this);
    if (!step || dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto choice = dialog.Choice();
    const auto kind = std::ranges::find(tools::ToolKinds(), choice.kind, &tools::ToolKind::id);
    core::Tool tool{kind->name, choice.size, 1, {}};
    if (!kind->isSizeTheSetting && !step->fasteners.empty() && !step->fasteners.front().torque.empty()) {
        tool.setting = step->fasteners.front().torque;
    }
    const QByteArray picture = PictureOfTool(choice);
    tool.picture = project_->AddMedia(tools::PictureFile(choice), picture.toStdString());
    AddTool(std::move(tool));
}

void StepEditor::AddTool(core::Tool tool) {
    if (Current()) {
        if (const auto known = tools::FindTool(tool.name, tool.setting); known && tool.picture.empty()) {
            tool.picture = project_->AddMedia(tools::PictureFile(*known), PictureOfTool(*known).toStdString());
        }
        AddToolRow(tool);
        ReadTools();
        tabs_->setCurrentIndex(kToolsTab);
    }
}

void StepEditor::AddNote(const core::Note& note) {
    if (Current()) {
        AddNoteRow(note);
        ReadNotes();
        tabs_->setCurrentIndex(kNotesTab);
    }
}

} // namespace instructor::desktop
