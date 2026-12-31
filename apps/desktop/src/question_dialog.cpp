#include "question_dialog.hpp"

#include "instructor/checklists/number.hpp"
#include "instructor/checklists/run.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>

namespace instructor::desktop {

using core::AnswerKind;

namespace {

constexpr int kOnlyATick = -1;

QString NumberText(const std::optional<double>& number) {
    return number ? QString::fromStdString(checklists::NumberText(*number)) : QString();
}

std::string TextIn(const QLineEdit* field) {
    return field->text().trimmed().toStdString();
}

} // namespace

QString NameOf(AnswerKind kind) {
    switch (kind) {
    case AnswerKind::Ok: return QuestionDialog::tr("OK or not OK");
    case AnswerKind::Measure: return QuestionDialog::tr("Number");
    case AnswerKind::Text: return QuestionDialog::tr("Text, such as a serial number");
    case AnswerKind::Gage: return QuestionDialog::tr("Gage is here and calibrated");
    case AnswerKind::Tools: return QuestionDialog::tr("Each tool of the instruction");
    }
    return {};
}

QString DescriptionOf(const core::Question& question) {
    const auto limits = QString::fromStdString(checklists::LimitsOf(question));
    const auto gage = QString::fromStdString(question.gage);
    QStringList parts{limits.isEmpty() ? NameOf(question.kind) : limits, gage};
    parts.removeAll(QString());
    return parts.join(QStringLiteral(", "));
}

QuestionDialog::QuestionDialog(const core::Question& question, QWidget* parent) : QDialog(parent), question_(question) {
    setWindowTitle(tr("Question"));
    MakeFields(false);
    Fill();
}

QuestionDialog::QuestionDialog(const std::optional<core::Question>& question, const QString& check, QWidget* parent) : QDialog(parent), question_(question) {
    setWindowTitle(tr("What the check asks for"));
    MakeFields(true);
    auto* name = new QLabel(check, this);
    name->setTextFormat(Qt::PlainText);
    name->setWordWrap(true);
    form_->insertRow(0, tr("Check"), name);
    Fill();
}

void QuestionDialog::MakeFields(bool isInStep) {
    form_ = new QFormLayout(this);
    const auto add = [this](const QString& label, const char* name, const QString& hint) {
        auto* field = new QLineEdit(this);
        field->setObjectName(QString::fromLatin1(name));
        field->setPlaceholderText(hint);
        form_->addRow(label, field);
        return field;
    };
    if (!isInStep) {
        heading_ = add(tr("Group"), "questionGroup", tr("Such as \"Put away\". Can stay empty"));
        text_ = add(tr("Question"), "questionText", tr("Such as \"The bench is clean\""));
    }
    kind_ = new QComboBox(this);
    kind_->setObjectName(QStringLiteral("questionKind"));
    if (isInStep) {
        kind_->addItem(tr("Only a tick"), kOnlyATick);
    }
    for (const auto kind : {AnswerKind::Ok, AnswerKind::Measure, AnswerKind::Text, AnswerKind::Gage, AnswerKind::Tools}) {
        if (!isInStep || kind != AnswerKind::Tools) {
            kind_->addItem(NameOf(kind), static_cast<int>(kind));
        }
    }
    form_->addRow(tr("Answer"), kind_);
    min_ = add(tr("Lowest value"), "questionMin", tr("Empty for no limit"));
    max_ = add(tr("Highest value"), "questionMax", tr("Empty for no limit"));
    unit_ = add(tr("Unit"), "questionUnit", tr("Such as mm or in"));
    gage_ = add(tr("Gage"), "questionGage", {});
    stop_ = new QCheckBox(tr("Stops the work when it is not OK"), this);
    stop_->setObjectName(QStringLiteral("questionStop"));
    stop_->setToolTip(tr("Otherwise the operator writes what is wrong, and goes on."));
    form_->addRow(QString(), stop_);
    problem_ = new QLabel(this);
    problem_->setObjectName(QStringLiteral("questionProblem"));
    problem_->setWordWrap(true);
    problem_->hide();
    form_->addRow(problem_);
    auto* end = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    form_->addRow(end);
    setMinimumWidth(460);
    connect(kind_, &QComboBox::currentIndexChanged, this, &QuestionDialog::ShowFields);
    connect(end, &QDialogButtonBox::accepted, this, &QuestionDialog::accept);
    connect(end, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void QuestionDialog::Fill() {
    const auto question = question_.value_or(core::Question());
    if (text_) {
        heading_->setText(QString::fromStdString(question.heading));
        text_->setText(QString::fromStdString(question.text));
    }
    kind_->setCurrentIndex(kind_->findData(question_ ? static_cast<int>(question.kind) : kOnlyATick));
    min_->setText(NumberText(question.min));
    max_->setText(NumberText(question.max));
    unit_->setText(QString::fromStdString(question.unit));
    gage_->setText(QString::fromStdString(question.gage));
    stop_->setChecked(question.stop);
    ShowFields();
}

void QuestionDialog::ShowFields() {
    const int kind = kind_->currentData().toInt();
    const bool isNumber = kind == static_cast<int>(AnswerKind::Measure);
    const bool isGage = kind == static_cast<int>(AnswerKind::Gage);
    for (auto* field : {min_, max_, unit_}) {
        form_->setRowVisible(field, isNumber);
    }
    form_->setRowVisible(gage_, isNumber || isGage);
    gage_->setPlaceholderText(isGage && text_ ? tr("Its ID, or empty for each gage of the instruction") : tr("The ID that is written on it, such as CAL-14"));
    form_->setRowVisible(stop_, kind != kOnlyATick);
}

QString QuestionDialog::Read(core::Question& question) const {
    if (text_) {
        question.heading = TextIn(heading_);
        question.text = TextIn(text_);
        if (question.text.empty()) {
            return tr("Write the question first.");
        }
    }
    question.kind = static_cast<AnswerKind>(kind_->currentData().toInt());
    question.stop = stop_->isChecked();
    const bool isNumber = question.kind == AnswerKind::Measure;
    question.min = isNumber ? checklists::NumberFrom(TextIn(min_)) : std::nullopt;
    question.max = isNumber ? checklists::NumberFrom(TextIn(max_)) : std::nullopt;
    question.unit = isNumber ? TextIn(unit_) : std::string();
    question.gage = isNumber || question.kind == AnswerKind::Gage ? TextIn(gage_) : std::string();
    if (isNumber && ((!question.min && !TextIn(min_).empty()) || (!question.max && !TextIn(max_).empty()))) {
        return tr("Write each limit as a plain number, such as 19.8.");
    }
    if (question.min && question.max && *question.min > *question.max) {
        return tr("The lowest value is above the highest one.");
    }
    if (!text_ && question.kind == AnswerKind::Gage && question.gage.empty()) {
        return tr("Write the ID of the gage.");
    }
    return {};
}

void QuestionDialog::accept() {
    if (kind_->currentData().toInt() == kOnlyATick) {
        question_.reset();
        QDialog::accept();
        return;
    }
    auto question = question_.value_or(core::Question());
    const QString wrong = Read(question);
    problem_->setText(wrong);
    problem_->setVisible(!wrong.isEmpty());
    if (wrong.isEmpty()) {
        question_ = std::move(question);
        QDialog::accept();
    }
}

} // namespace instructor::desktop
