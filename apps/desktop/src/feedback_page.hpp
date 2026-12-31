#pragma once

#include "instructor/core/project.hpp"
#include "instructor/feedback/feedback.hpp"

#include <QFutureWatcher>
#include <QTimer>
#include <QWidget>

#include <cstddef>
#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

namespace instructor::desktop {

/// Shows what operators have written about the instruction, beside its steps, and takes the author's answers.
/// See docs/feedback.md.
class FeedbackPage final : public QWidget {
    Q_OBJECT

public:
    explicit FeedbackPage(QWidget* parent = nullptr);
    ~FeedbackPage() override;

    /// Shows the notes for this project from now on. It must live until the next call, or as long as the page.
    void SetProject(const core::Project* project);
    /// Reads the shop folder in the background. Also does it by itself from time to time.
    void Refresh();
    void WaitUntilRead();
    /// The notes in the list
    [[nodiscard]] std::vector<feedback::Message> Shown() const;
    /// Answers the selected note, with the text and the name that are typed. Gives what went wrong, or nothing.
    QString GiveAnswer(feedback::State state);

protected:
    void resizeEvent(QResizeEvent* event) override;

signals:
    /// The selected note is about the step at this place.
    void stepWanted(std::size_t step);
    /// How many notes on this instruction are open, after they were read
    void counted(int open);

private:
    void ChooseFolder();
    void Take(feedback::Found found);
    void ShowList();
    void ShowNote();
    void SizePicture(); // As wide as there is room
    void ShowWhole(); // The picture in a window of its own
    void Answer(feedback::State state);
    [[nodiscard]] const feedback::Message* Selected() const;
    [[nodiscard]] bool IsOfProject(const feedback::Note& note) const;
    /// Where the step of the note is now. Nothing when it is gone, or belongs to another instruction.
    [[nodiscard]] std::optional<std::size_t> StepOf(const feedback::Note& note) const;

    const core::Project* project_ = nullptr;
    std::vector<feedback::Message> messages_;
    std::vector<std::size_t> shown_; // Their places in messages_
    QFutureWatcher<feedback::Found> reading_;
    QTimer timer_;
    QComboBox* which_ = nullptr; // Open ones or all
    QCheckBox* everywhere_ = nullptr;
    QTreeWidget* list_ = nullptr;
    QLabel* problem_ = nullptr;
    QPushButton* folder_ = nullptr;
    QWidget* details_ = nullptr;
    QLabel* text_ = nullptr;
    QPushButton* picture_ = nullptr;
    QLineEdit* answer_ = nullptr;
    QLineEdit* name_ = nullptr;
    QPushButton* done_ = nullptr;
    QPushButton* decline_ = nullptr;
    QPushButton* reopen_ = nullptr;
};

} // namespace instructor::desktop
