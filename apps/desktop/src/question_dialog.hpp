#pragma once

#include "instructor/core/checklist.hpp"

#include <QDialog>

#include <optional>

class QCheckBox;
class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;

namespace instructor::desktop {

/// "OK or not OK", "Number" and so on, as the author reads it
[[nodiscard]] QString NameOf(core::AnswerKind kind);

/// The limits of a measurement or the kind of answer, and the gage
[[nodiscard]] QString DescriptionOf(const core::Question& question);

/// Edits one question of a checklist, or what a check in a step asks for.
class QuestionDialog final : public QDialog {
    Q_OBJECT

public:
    /// For a checklist
    QuestionDialog(const core::Question& question, QWidget* parent);
    /// For a check in a step, whose text is in the note. Without a question it is only a tick.
    QuestionDialog(const std::optional<core::Question>& question, const QString& check, QWidget* parent);

    /// As it was when the dialog was accepted. Nothing for a check that is only a tick.
    [[nodiscard]] const std::optional<core::Question>& Question() const { return question_; }

    void accept() override; // Stays open and says what is wrong when something is

private:
    void MakeFields(bool isInStep);
    void Fill();
    void ShowFields(); // Only those that the kind of answer needs
    [[nodiscard]] QString Read(core::Question& question) const; // Gives what is wrong, or nothing

    std::optional<core::Question> question_;
    QFormLayout* form_ = nullptr;
    QLineEdit* heading_ = nullptr; // This and the text are null for a check in a step.
    QLineEdit* text_ = nullptr;
    QComboBox* kind_ = nullptr;
    QLineEdit* min_ = nullptr;
    QLineEdit* max_ = nullptr;
    QLineEdit* unit_ = nullptr;
    QLineEdit* gage_ = nullptr;
    QCheckBox* stop_ = nullptr;
    QLabel* problem_ = nullptr;
};

} // namespace instructor::desktop
