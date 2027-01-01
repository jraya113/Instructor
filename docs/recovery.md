# Work that was not saved

When Author crashes, or the power fails, the author loses at most the last seconds of work. Author keeps a copy of changes that are not saved, and offers it at the next start. It never saves into the file of the author by itself: that file may belong to a vault, or others may already build from it.

## How it works

1. Every change leads to `MainWindow::SetEdited` or through undo, and from there to `Recovery::Changed`. Ten seconds later, Author writes a copy. More changes do not put it off.
2. `core::ProjectCopier` copies the project, and another thread saves that copy with `core::SaveProject`. So the author can go on, also with a large model. Each shape is copied only once, until it changes.
3. Saving, undoing all changes, opening something else and closing Author remove the copy. So there is one only while there is something to lose.
4. At the start, `MainWindow::OfferRecovery` asks about each copy that no running Author uses: open it, ask again at the next start, or delete it. A file that Author was started with opens afterwards.
5. An opened copy is the same instruction with the same file, and counts as not saved. Its copy stays until the author saves.

Large instructions make the pause longer: ten times as long as the last copy took, but at most two minutes.

## Where the copies are

In `recovery` in the local data folder of Author, which is `%LOCALAPPDATA%\Instructor\Instructor Author\recovery` on Windows and `~/.local/share/Instructor/Instructor Author/recovery` on Linux. These folders keep the old name of the program. Only the user can read them. Each copy has a folder of its own:

| File | What it is |
| --- | --- |
| `copy-3.winst` | The instruction, as a normal project file. The number goes up with each copy |
| `copy.json` | Which of them is valid, and what a project file cannot have: the path of the author's file, what was in it, and where the model file is, also on another drive |
| `lock` | Held by the Author that writes here. The system lets go of it when the program ends, in whatever way |

`copy.json` is replaced at once, and only after the new project file is on the disk. So a crash at any moment leaves a whole copy.

## When the file of the author has changed

The copy remembers what was in the file (`core::MarkOf`). If that is different after the crash, the question says so, and **Save** asks before it replaces the file, as always.

## When no copy is possible

Such as on a full disk: the status bar says **Changes are not protected against a crash**, with the reason as its tip. Author tries again by itself.

## Not kept

- The list of changes to undo.
- What is not in the project yet: the text in a cell of a table that is being edited, the first point of a cable, and a recording that is running.
- Checklists for shifts, gages and answers to operators. They belong to the shop and have files of their own.

`--self-test` and the tests never use the folder of the user, because only `StartRecovery` turns this on.
