# Undo and redo in Author

Author can take back every change that is saved in the instruction. `core::History` remembers how the project was, and `apps/desktop/src/undoing.cpp` has the menu, the keys, and how the window shows the other state.

## What a new feature has to do

1. Keep what the author chose in `core::Project` or something in it, with an `operator==` that compares it. The defaulted one does.
2. When an action has changed the project completely, report it once: call `MainWindow::SetEdited(true)`, or emit the signal `edited` that leads there. Each report is one step back. Never change the project without a report.
3. Show it from the project in `StepEditor::ShowCurrent`, `FillSteps` or `MainWindow::UpdateShownParts`, which run after undo. What none of them shows needs a line in `MainWindow::ShowOtherState`.
4. The rows in the list of steps are steps and phases. After undo, the list goes to `Change::step` or `Change::phase`, and to the phase that was selected when a change is about neither.
5. Keep no pointers into the project from one event to the next, because undo replaces its lists.
6. For words of its own in the menu, add a `ChangeKind`, a line in `history.cpp` and a name in `undoing.cpp`. Without that, it is called "step 3" or "last change".

## How it works

- **States and not commands.** `History::Record` compares the project with the last state, and keeps a copy when something is different. So no feature can forget a part of what it changed, such as a part that also left another step.
- **What a copy costs.** Shapes are shared, and the tree of the model too, until it changes. The files of pictures and videos are never copied: `Project::RemoveUnusedMedia` moves those that nothing uses to `Project::removedMedia`, and undo takes them back from there. They are never saved. No other file gets the name of a removed one, so a name always means the same file.
- **How far it goes.** 200 changes. `History` drops the files that only forgotten states used.
- **Typing** in the titles and in the instruction of a step is one change until there is a pause of a second.
- **IDs of steps** are not used again, also after undo, because notes of operators and records name them. So `nextStep` never goes back.
- **The saved state** is remembered. The window shows no unsaved changes when undo comes back to it.
- **AI programs:** `History` knows which changes are theirs. Their tool `take_back` undoes the last change only when it is one of these.
- **The link to the model file:** Author corrects it by itself when a vault has moved the file. That is no change of the author, so `History::UpdateSource` corrects it in all states.

## Keys

Every text field of Qt has an undo of its own and takes Ctrl+Z. `MainWindow::eventFilter` keeps the keys for the menu, except in the cell of a table while it is edited, and in the answer to an operator. Neither is in the project yet.

## Cables

The first point of a new cable is not in the project. While the author draws, undo takes back one point after the other, and the drawing goes on from the last point that is left.
