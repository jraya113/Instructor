// The title of the instruction, above the steps

#include "main_window.hpp"

#include "media_list.hpp"
#include "step_editor.hpp"

#include <QFormLayout>
#include <QLineEdit>
#include <QVBoxLayout>

namespace instructor::desktop {

QWidget* MainWindow::MakeTitleField(QWidget* steps) {
    auto* panel = new QWidget(this);
    auto* rows = new QVBoxLayout(panel);
    rows->setContentsMargins(0, 0, 0, 0);
    auto* form = new QFormLayout();
    const auto margins = steps->layout()->contentsMargins();
    form->setContentsMargins(margins.left(), margins.top(), margins.right(), 0);
    titleField_ = new QLineEdit(panel);
    titleField_->setObjectName(QStringLiteral("instructionTitle"));
    titleField_->setToolTip(tr("The name of the instruction, as operators, browsers and the PDF show it. Without one, it is the name of the file."));
    titleField_->setEnabled(false);
    form->addRow(tr("Title of the instruction"), titleField_);
    rows->addLayout(form);
    rows->addWidget(steps, 1);
    connect(titleField_, &QLineEdit::textEdited, this, [this](const QString& typed) {
        const int place = titleField_->cursorPosition();
        SetTitle(typed);
        if (titleField_->text() != typed) { // On the way to a longer title, it can be the name of the model.
            titleField_->setText(typed);
            titleField_->setCursorPosition(place);
        }
    });
    return panel;
}

void MainWindow::SetTitle(const QString& title) {
    const auto wanted = title.trimmed().toStdString();
    project_.title = wanted.empty() ? project_.model.name : wanted;
    SetEdited(true);
    ShowFileState(); // The window has the title too.
}

void MainWindow::ShowTitle() {
    const bool isChosen = project_.title != project_.model.name;
    const QString title = isChosen ? QString::fromStdString(project_.title) : QString();
    if (titleField_->text().trimmed() != title) {
        titleField_->setText(title);
    }
    titleField_->setPlaceholderText(steps_->isEnabled() ? NameOfInstruction() : QString());
    titleField_->setEnabled(steps_->isEnabled());
    steps_->Media().SetInstructionName(NameOfInstruction());
}

} // namespace instructor::desktop
