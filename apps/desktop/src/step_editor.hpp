#pragma once

#include "instructor/core/history.hpp"
#include "instructor/core/project.hpp"

#include <QSize>
#include <QString>
#include <QWidget>

#include <optional>
#include <set>
#include <string>
#include <vector>

class QComboBox;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTabWidget;
class QToolButton;

namespace instructor::desktop {

class MediaList;

/// Edits the steps of a project: their order, texts, parts, tools, notes, pictures, clips and sounds.
class StepEditor final : public QWidget {
    Q_OBJECT

public:
    explicit StepEditor(QWidget* parent = nullptr);

    /// Gives the selected tool a picture. An empty path takes it away. Gives what went wrong, or nothing.
    QString SetToolPicture(const QString& path);

    /// Edits this project from now on. It must live until the next call, or as long as the editor.
    void SetProject(core::Project* project);
    /// Shows the step again, after something else changed it or the names of the parts.
    void ShowAgain() { ShowCurrent(); }
    /// Shows all steps again and goes to this one, after undo or redo changed the project. The cursor goes to where the text
    /// is different.
    void ShowAgain(std::size_t step);
    /// Fills the list again, and selects the name of a phase.
    void SelectPhase(const std::string& id);
    /// The ID of the phase whose name is selected instead of a step
    [[nodiscard]] std::optional<std::string> SelectedPhase() const;
    /// The tab with what such a change is about. It stays for the others.
    void ShowTabOf(core::ChangeKind kind);
    /// The parts that "Add selected parts" takes.
    void SetSelectedParts(const std::set<std::string>& ids);
    [[nodiscard]] MediaList& Media() { return *media_; }
    void GoTo(std::size_t step);
    /// Adds a step behind the one that is shown.
    void AddStep(const QString& title = {});
    // These change the step that is shown.
    void SetTitle(const QString& title);
    /// A tool that the built-in library has gets the picture from there.
    void AddTool(core::Tool tool);
    void AddNote(const core::Note& note);
    /// What the selected note asks for. It becomes a check then. Without a question, it is only a tick.
    void SetQuestion(std::optional<core::Question> question);
    /// Changes the work stations of the whole project.
    void SetStations(std::vector<core::Station> stations);
    /// Begins a phase with the step that is shown. Behind the selected phase, or without steps, it is an empty one.
    void AddPhase();
    /// Lets the step that is shown wait for another one, or not any more.
    void SetWaitsFor(const std::string& id, bool waits);
    void Write(const QString& phrase); // At the end of the instruction

    /// The place of the step that is shown, among all steps. Empty when there are no steps, or when a phase is selected.
    [[nodiscard]] std::optional<std::size_t> CurrentStep() const;

signals:
    void edited();
    void currentStepChanged();
    /// The author chose from where a part comes, and wants to see it.
    void arrivalChosen();

private:
    static constexpr QSize kToolPicture{48, 36};
    static constexpr int kToolsTab = 2;
    static constexpr int kNotesTab = 3;

    [[nodiscard]] core::Step* Current();
    void FillSteps(int current);
    void ShowCurrent();
    void ShowParts(const core::Step& step);
    void RemoveStep();     // Or the selected phase, without its steps
    void MoveStep(int by); // Or the selected phase, with its steps
    void RowDragged(int from, int to); // The list has moved it already.
    // The list has a row for each step, and one above the steps of each phase with its name.
    // The rows of phases are in step_editor_phases.cpp.
    [[nodiscard]] int RowOf(std::size_t step) const;
    [[nodiscard]] std::size_t StepsAbove(int row) const; // How many
    [[nodiscard]] std::optional<std::string> PhaseIn(int row) const; // The ID. Nothing for the row of a step
    void AddRows();
    void PhaseNamed(const QListWidgetItem& item);
    void MovePhase(const std::string& id, int by);
    [[nodiscard]] QString LabelOf(std::size_t position) const; // In the list of steps
    void NameSteps();      // Again, because their numbers or places have changed
    void ShowPlaces();     // And which steps this one waits for
    void ChoosePlace();
    void FillAfterMenu();
    void DropLaterWaits(); // After the order has changed. A step cannot wait for a later one.
    void EditStations();
    void AddParts();
    void RemoveParts();
    void ShowArrival();   // Of the selected parts
    void ChooseArrival(); // For them
    void ReadTools();
    void ChooseTool(); // From the library
    void ChooseToolPicture();
    void ReadFasteners();
    void FillFasteners(); // From the parts of the step
    void ReadNotes();
    void ChooseQuestion(); // For the selected check
    void AddFastenerRow(const core::Fastener& fastener);
    void AddToolRow(const core::Tool& tool);
    void AddNoteRow(const core::Note& note);
    void UpdateButtons();
    void UpdateTabNames(); // They say how much is in them

    core::Project* project_ = nullptr;
    std::set<std::string> selected_;
    QListWidget* steps_ = nullptr;
    QWidget* details_ = nullptr;
    QLineEdit* title_ = nullptr;
    QPlainTextEdit* text_ = nullptr;
    QListWidget* parts_ = nullptr;
    QComboBox* arrival_ = nullptr;
    QComboBox* where_ = nullptr;   // Who does the step
    QToolButton* after_ = nullptr; // Which steps have to be finished first
    QTabWidget* tabs_ = nullptr;
    MediaList* media_ = nullptr;
    QTableWidget* fasteners_ = nullptr;
    QTableWidget* tools_ = nullptr;
    QTableWidget* notes_ = nullptr;
    QPushButton* removeStep_ = nullptr;
    QPushButton* moveUp_ = nullptr;
    QPushButton* moveDown_ = nullptr;
    QPushButton* addPhase_ = nullptr;
    QPushButton* addParts_ = nullptr;
};

} // namespace instructor::desktop
