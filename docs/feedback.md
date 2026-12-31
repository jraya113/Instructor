# Feedback from operators

An operator who finds something wrong in an instruction tells the author about it, on the step where it is. The author sees the note beside that step, changes the instruction, and answers.

## In Operator

**Report a problem** is a button at the top. It is also there while a picture or a video covers the screen.

1. Operator takes a picture of the screen as it is: the model from where the operator looks at it, the instruction, tools, fasteners, a drawing or a picture. The operator circles the item on it with a finger. A tap makes a ring, which is easier with gloves. **Take back** removes the last mark.
2. The operator chooses what is the matter: out of sequence, wrong tool, wrong fastener, wrong part, not clear, something else, or an idea.
3. They can describe what needs to be changed, and choose the tools, fasteners and parts that it is about. A part that they circle in the model is chosen by itself.
4. **Send**. The name is not required.

A note needs a kind, and at least one of these: a mark, a chosen item or a text. So nobody has to type with gloves on.

Notes of all devices are shown at the end of the instruction of their step, so that nobody reports the same thing twice. The answer of the author is shown there too, and goes away 7 days later.

Operators never change the instruction, and a note does not stop the work. Checklists do that.

## In Author

**Feedback** is a panel beside **Parts**, so the steps stay in view. Its title has the number of open notes. Author looks for new ones every minute.

- A click on a note goes to its step, also when the step has moved since. When it was changed, the page says which step it was then. Notes on steps that are gone stay in the list.
- The picture opens large in a window of its own.
- **Done** and **Leave as it is** close the note, with an answer if the author likes. **Open again** takes that back.
- **All instructions** also shows the notes on others.

## Where it is stored

In the shop folder, which the checklists use too (see `checklists.md`). The project file does not change, because operators may only have a copy that is read-only.

| Entry | What it is |
| --- | --- |
| `feedback/notes/<id>.json` | One note |
| `feedback/pictures/<id>.jpg` | Its picture, with the marks in it. At most 1600 pixels wide |
| `feedback/answers/<id>.json` | One answer. `note` is the ID of the note. The latest answer says whether the note is open |

The ID has the UTC time, the station and a random number, as that of a record. No file is ever changed, and none is written by two devices, so nothing has to be locked.

```json
{
 "format": "Instructor note", "version": 1, "id": "20261231T120000Z_a1_0f3c9a7e",
 "kind": "tool", "text": "It needs 30 Nm", "about": ["Torque wrench, 25 Nm"], "name": "Sam",
 "instruction": "Stand", "step": "step-2", "stepTitle": "Post", "stepNumber": 2, "place": "Station 1, Left side",
 "picture": true, "written": "2026-12-31T07:00:00-05:00"
}
```

- `kind` is `wrong`, `order`, `tool`, `fastener`, `part`, `unclear` or `idea`. The `state` of an answer is `open`, `done` or `declined`.
- A note belongs to an instruction by its title, and to a step by its ID, which is never used again in the same project. A project has no ID of its own. So two instructions with the same title share their notes.
- `stepTitle` and `stepNumber` are as they were when the note was written.
- Names of people are only in the shop folder, never in a project or in published instructions.

**Without a network** the note waits on the device, and Operator says so. It is sent when the folder is back, and deleted from the device only after the copy was read back. A device without a shop folder keeps its notes until someone chooses one.

## Parts of the program

| Part | What it does |
| --- | --- |
| `src/feedback` (no Qt) | The files: notes, answers, and sending them from the device to the shop |
| `apps/shared/src/shop_place.hpp` | Which shop folder this device uses |
| `apps/tablet` | `FeedbackBox` writes and sends, `MarkedPicture` takes the marks, `FeedbackView.qml` is the screen, and `OperatorNotes.qml` the list on the step |
| `apps/desktop` | `FeedbackPage`, which `feedback_panel.cpp` puts into the window |

## Not built yet

- **The browser viewer** cannot send notes. Sharing is read only: the server takes nothing from a browser, by design (see `browser_viewer.md`). It would need one address that takes a note of limited size, only with the access code, and writes it into the shop folder of the computer that shares. A page that was opened without a network cannot send anything.
- Speaking a note instead of typing it.
