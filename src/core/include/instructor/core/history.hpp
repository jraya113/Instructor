#pragma once

#include "instructor/core/project.hpp"

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Undo and redo for a whole project. docs/undo.md has the design.
namespace instructor::core {

/// What a change is about, for the words in the menu. New fields of a project can be undone without a kind of their own.
enum class ChangeKind {
    Other,
    Title,
    Look,
    Checklists,
    Stations,
    Model,     // Other parts, such as after a newer model was taken over
    ModelLink, // Another model file
    Cable,     // One that the author drew
    PartName,
    Fixtures,
    Bending, // How a part can bend
    PhaseAdded,
    PhaseRemoved,
    PhaseMoved,
    PhaseName,
    Phases, // Several of them
    StepAdded,
    StepRemoved,
    StepMoved,
    Steps, // Several of them
    Step,  // Several things in one step, or something without a kind of its own
    StepTitle,
    StepText,
    StepPlace, // Who does it, and what it waits for
    StepParts,
    StepFasteners,
    StepTools,
    StepNotes,
    StepMedia,
    StepShapes, // Of flexible parts
    StepSight,  // Parts that it hides or makes see-through
};

struct Change {
    ChangeKind kind = ChangeKind::Other;
    std::string step{};       // The ID of the step that it is about, or of the first one in the phase. Empty for the others
    std::string phase{};      // The ID of the phase that it is about
    std::size_t position = 0; // Of that step. For one that was removed, where it was
    bool byAssistant = false; // An AI program made it.
};

/// What is different in `now`
[[nodiscard]] Change DescribeChange(const Project& before, const Project& now);

/// Remembers how a project was before each change. It compares the whole project, so whoever changes something only has to
/// call Record afterwards. Files are not copied: those that nothing uses wait in Project::removedMedia.
class History {
public:
    using Clock = std::chrono::steady_clock;

    /// Forgets everything. The project is as in its file now.
    void Start(Project& project);
    /// Call it after each change. Typing without a pause counts as one change. The project is the same afterwards. It is not
    /// const, because its model and files are put aside for a moment. False when nothing has changed.
    bool Record(Project& project, bool byAssistant = false, Clock::time_point now = Clock::now());

    // What the next call would undo or redo. Nothing when there is nothing.
    [[nodiscard]] std::optional<Change> NextUndo() const;
    [[nodiscard]] std::optional<Change> NextRedo() const;
    /// Puts the project back to how it was before the last change. That can be one that was not recorded yet. Gives what
    /// was undone.
    std::optional<Change> Undo(Project& project);
    std::optional<Change> Redo(Project& project);
    /// Whether anything that Undo reaches came from an AI program
    [[nodiscard]] bool HasChangeOfAssistant() const;

    void MarkSaved(); // The project is in its file as it is now.
    /// No state is the one in the file, such as after unsaved work was opened again.
    void MarkNotSaved() { saved_.reset(); }
    [[nodiscard]] bool IsSaved() const { return saved_ == now_; }

    /// Also changes the link to the model file in the states from before. For what the program found out about it, which is
    /// no change of the author.
    void UpdateSource(const ModelSource& before, const ModelSource& now);

private:
    struct State {
        Project project;                    // Without the model, the files and the number of the next step
        std::shared_ptr<const Model> model; // Most states share it.
        Change change{};                    // The one that led here
        Clock::time_point time{};
    };

    [[nodiscard]] static State StateOf(Project& project);
    [[nodiscard]] static Change Describe(const State& before, const State& now);
    [[nodiscard]] static bool AreSame(const State& a, const State& b);
    void Add(State state, Project& project);
    void GoTo(std::size_t state, Project& project);
    void DropFiles(Project& project) const; // Those that no state uses

    std::vector<State> states_; // First to last. The project is always as one of them, or was changed since.
    std::size_t now_ = 0;       // Which one
    std::optional<std::size_t> saved_ = 0;
    bool isTyping_ = false; // The next change may belong to the last one.
};

} // namespace instructor::core
