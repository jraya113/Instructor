#pragma once

#include "instructor/core/project.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <string_view>
#include <vector>

namespace instructor::core {

/// Where an operator is in an instruction, and what is done there: the rules for moving through the steps of one unit.
/// Operator uses it through `Player`. The page for browsers has the same rules in apps/browser/viewer/progress.js, and
/// tests/files/progress.json has examples that both are tested with.
///
/// Positions count all steps of the project from 0. Numbers count the steps for the place of the operator from 1.
class Progress {
public:
    Progress() = default; ///< Without a project, which is like one without steps
    explicit Progress(std::shared_ptr<const Project> project);

    /// Shows only the steps for this place, see Project::StepsAt. Stays at the step when it is one of them.
    void ChoosePlace(std::string_view station, std::string_view place);

    /// Who goes forwards from a step where nothing is open has done it. The apps do not go on while IsHeld.
    void GoTo(std::size_t position);

    /// Begins in the middle, as if everything before this step was done.
    void StartAt(std::size_t position);

    /// Takes back everything that is done, and goes to the first step.
    void StartNextUnit();

    /// Counts the current step as done, unless something is open. For the last step, which nobody leaves forwards.
    void FinishStep();

    /// The operator has seen that the steps of others that this one waits for are finished.
    void ConfirmOthers();

    /// Ticks a check, or takes the tick back. The place counts all notes of the step from 0. Does nothing and gives false for
    /// other notes and for checks that ask for more.
    bool Toggle(std::size_t note);

    /// Ticks the first check that is open and asks for nothing more. False without one
    bool TickNext();

    /// Whether a check that asks for more has an answer with which the work may go on
    void SetAnswered(std::size_t note, bool isAnswered);

    [[nodiscard]] const Step* Current() const; ///< Null without one, such as when there is no step for the place
    [[nodiscard]] std::size_t Position() const { return position_; }
    [[nodiscard]] std::size_t Number() const; ///< Of the current step. 0 without one
    [[nodiscard]] const std::vector<std::size_t>& Own() const { return own_; } ///< The positions of the steps for the place
    [[nodiscard]] bool IsDone(std::size_t position) const { return doneSteps_.contains(position); }
    [[nodiscard]] std::vector<std::size_t> NotDone() const; ///< The positions of those for the place
    [[nodiscard]] std::vector<std::size_t> WaitsFor() const; ///< The positions of the steps of others that have to be finished first
    [[nodiscard]] std::set<std::size_t> DoneChecks() const; ///< The places of the done checks in the notes of the current step
    [[nodiscard]] std::size_t OpenChecks() const;
    [[nodiscard]] bool IsHeld() const { return OpenChecks() > 0 || !WaitsFor().empty(); }

private:
    void GoToFirst();

    std::shared_ptr<const Project> project_;
    std::size_t position_ = 0;
    std::vector<std::size_t> own_;
    std::set<std::size_t> doneSteps_;
    std::map<std::size_t, std::set<std::size_t>> doneChecks_; // By the position of the step
};

} // namespace instructor::core
