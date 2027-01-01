// Where an operator is in an instruction, and what is done there: the rules for moving through the steps of one unit.
// Does the same as core::Progress in src/core, and tests/files/progress.json has examples that both are tested with.

const isCheck = (note) => note.kind === "check";

/// Whether a check needs an answer, such as a measured value, and not only a tick
export const asksForMore = (note) => isCheck(note) && Boolean(note.question);

/// Positions count all steps of the instruction from 0. Numbers count the steps for the place of the operator from 1.
export class Progress {
    /// `steps` as in instruction.js
    constructor(steps) {
        this.steps = steps;
        this.position = 0;
        this.own = []; // The positions of the steps for the place
        this.doneSteps = new Set(); // Their positions
        this.doneChecks = new Map(); // The places of the done checks in the notes, by the position of the step
        this.choosePlace();
    }

    /// Shows only the steps for this place. Those for everyone are at each place. Stays at the step when it is one of them.
    choosePlace(station = "", place = "") {
        const isHere = (each) => !station || !each.station || (each.station === station && (!place || !each.place || each.place === place));
        this.own = [...this.steps.keys()].filter((i) => isHere(this.steps[i]));
        if (this.number === 0) {
            this.goToFirst();
        }
    }

    goToFirst() {
        this.position = this.own[0] ?? this.steps.length;
    }

    /// Who goes forwards from a step where nothing is open has done it. The page does not go on while `isHeld`.
    goTo(position) {
        if (!this.steps[position]) {
            return;
        }
        if (position > this.position) {
            this.finishStep();
        }
        this.position = position;
    }

    /// Takes back everything that is done, and goes to the first step.
    startNextUnit() {
        this.doneSteps.clear();
        this.doneChecks.clear();
        this.goToFirst();
    }

    /// Counts the current step as done, unless something is open. For the last step, which nobody leaves forwards.
    finishStep() {
        if (this.step && !this.isHeld) {
            this.doneSteps.add(this.position);
        }
    }

    /// The operator has seen that the steps of others that this one waits for are finished.
    confirmOthers() {
        this.waitsFor.forEach((i) => this.doneSteps.add(i));
    }

    /// Ticks a check, or takes the tick back. `note` is the place in the notes of the step, from 0. Does nothing for other
    /// notes and for checks that ask for more.
    toggle(note) {
        const wanted = this.step?.notes[note];
        if (wanted && isCheck(wanted) && !asksForMore(wanted)) {
            this.setDone(note, !this.hasDone(note));
        }
    }

    /// Whether a check that asks for more has an answer with which the work may go on
    setAnswered(note, isAnswered) {
        const wanted = this.step?.notes[note];
        if (wanted && asksForMore(wanted)) {
            this.setDone(note, isAnswered);
        }
    }

    setDone(note, isDone) {
        const done = this.doneChecks.get(this.position) ?? new Set();
        if (isDone) {
            done.add(note);
        } else {
            done.delete(note);
        }
        this.doneChecks.set(this.position, done);
    }

    /// Whether this check of the current step is done
    hasDone(note) {
        return this.doneChecks.get(this.position)?.has(note) ?? false;
    }

    /// The current one. Undefined when there is no step for the place
    get step() {
        return this.steps[this.position];
    }

    /// Of the current step. 0 without one
    get number() {
        return this.own.indexOf(this.position) + 1;
    }

    get isLast() {
        return this.number === this.own.length;
    }

    /// The positions of the steps of others that have to be finished before this one
    get waitsFor() {
        const ids = this.step?.after ?? [];
        return [...this.steps.keys()].filter((i) => i !== this.position && ids.includes(this.steps[i].id) && !this.doneSteps.has(i));
    }

    get openChecks() {
        return this.step?.notes.filter((note, i) => isCheck(note) && !this.hasDone(i)).length ?? 0;
    }

    get isHeld() {
        return this.openChecks > 0 || this.waitsFor.length > 0;
    }
}
