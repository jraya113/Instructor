# Checklists

Status: `src/checklists` is built, with the types in `src/core/checklist.hpp`. Project files keep checklists and measurements. Operator shows them at their moments, asks for measurements in the steps, and keeps the records. Author edits them, the measurements of a check and the gage list, and shows the records. The browser viewer asks for the measurements in the steps too, without a record. Open: spoken answers, and the checklists in the browser viewer and the PDF.

Today a step can have checks that the operator ticks before going on. The ticks are gone when the project is closed. This design adds checklists for the shift, measurements and gages for quality, and records that stay.

## The checklists

| Checklist | Belongs to | When it opens | Blocks |
| --- | --- | --- | --- |
| Start of shift | Workstation | With the first instruction that is opened at the station in a shift | The steps |
| Before the job | Instruction | Before the first step of each unit. Optional | The steps |
| Checks in a step | Step | In the step, as today | The next step |
| Final inspection | Instruction | After the last step of each unit | Finishing the unit |
| End of shift | Workstation | When the operator chooses "End shift" | Nothing, because people have to be able to go home. The next start of shift shows what was left open |

**All of them are optional.** The author chooses for each instruction which ones it uses. The checklists for a unit are only there when the author adds them. Those for a shift are on until the author turns them off, and need a shop folder in Operator.

A shop can add its own to any of these moments.

**Standard and custom.** Spark Assembler comes with one standard checklist for each moment. They cannot be changed, so that an update can improve them. "Copy and customize" makes a copy that belongs to the shop. A copy never changes by itself. Until a shop has its own for the start or the end of a shift, Operator uses the standard one. A shop that does not want one saves it without questions.

## Questions

Every question has a text, a heading that groups it, and says what happens when the answer is not OK. The author chooses this for each question with a tick, also for a gage that is overdue:

- **Stop the work:** the operator corrects it, or a lead releases it with a name and a reason.
- **Ask for a note:** the operator writes what is wrong and goes on.

| Kind | Answer | Extra |
| --- | --- | --- |
| `ok` | OK or not OK | A picture |
| `measure` | A number | Lowest and highest value, unit, and the gage to use. Outside the limits is not OK |
| `text` | Any text, such as a serial number or a batch | |
| `gage` | Here or missing | The ID of a gage. Overdue calibration is not OK, whatever the operator taps |
| `tools` | OK or not OK for each tool | Stands for all tools of the instruction, so nobody has to type them. Comes from `NeededFor` |

Not planned at first: photos as an answer, and questions that depend on other answers.

## Gages and calibration

The shop keeps one list of its gages and torque wrenches: ID, name, date of the next calibration, and status (`in use` or `out of use`). It is a CSV file, so that it can be edited in Excel or exported from calibration software.

- A gage may be used up to and including the day that it is due. The app warns from 7 days before. The shop can change the number.
- Author edits the list. A list with more columns than the four is only shown there, because saving it would lose the others. When two people change the same checklist or the gage list at the same time, the second one is told and nothing is overwritten.
- An overdue gage, one that is out of use, and one that is not in the list are not OK. The operator can use another gage and types its ID, or a lead releases it.
- A measurement in a step or an inspection looks at the same list.
- A shop without any gage list can still use gages: the answer of the operator counts, and the app asks to look at the calibration label. A list that was there and cannot be read is not OK.
- Records name the gage of each measurement. When a gage turns out to be wrong, the shop can find all units that were measured with it.
- The date comes from the clock of the tablet. A clock that is wrong gives wrong answers, so the app refuses to judge gages when its clock is before the day on which the file was last changed.

## Records

Finishing a checklist writes a record, which the app never changes afterwards: the checklist and its questions as they were, all answers, gages, notes and releases, the name of the operator, station, unit, instruction, and the time with its time zone. A correction is a new record that names the old one.

- The serial number of a unit is the answer to the first question of the kind `text` in a checklist before or after the unit. Nobody types it twice.
- A number with one comma and exactly three digits after it, such as `1,234`, is not accepted, because it can mean two values. The operator types it again.
- Names are typed, without a password. A record shows who said they did the check, but does not prove it. Customers with rules for electronic signatures need more than this.
- Author finds records by date, station, unit, gage and name, and exports them as CSV. PDF comes later.
- Names of people are in the records, so they stay in the shop folder and are never part of a project or of published instructions.

## Where it is stored

**In the project (`.winst`),** what belongs to the instruction:

```json
"checklists": [
  { "id": "checklist-1", "title": "Final inspection", "when": "unit-end", "standard": "", "stations": [], "nextQuestion": 2,
    "questions": [
      { "id": "q1", "heading": "Measurements", "text": "Shaft stands out on the left",
        "kind": "measure", "min": 19.8, "max": 20.2, "unit": "mm", "gage": "CAL-14", "stop": true }
    ] }
]
```

- `when` is `unit-start` or `unit-end` here. In the shop folder it is `shift-start` or `shift-end`. Records of measurements in a step have `step`.
- A check in a step stays a note of the kind `check`. It can have a `question` with the fields above, except `heading` and `text`. Its `id` is random, as those of stations are. Without it, it is a tick as today.
- `stations` are the IDs of the stations that the checklist is for. Empty means all.
- `id` is never used again in the same checklist, because records and answers refer to it.
- A project that has `checklists` or a `question` is saved as `version` 2, and all others as 1. An older Operator would skip an inspection without a word, so it has to refuse the file. Its list `needs` then has `"checklists"`. A program refuses a project that needs something it does not know. Flexible parts use the same rule with `"flexible"`, so the two can be released separately.

**In the shop folder,** what belongs to a station. It is a folder on the network that Author and the Operators of a shop share:

| Entry | What it is |
| --- | --- |
| `checklists/<id>.json` | One checklist, in the format above, with the `stations` that it is for. Empty means all |
| `gages.csv` | `id,name,due,status`. `due` is a date such as `2027-04-30`. `4/30/2027` works too, because Excel in the USA writes it that way, and always means the month first. A row with a mistake makes the app refuse the list and name the row |
| `feedback/` | Notes from operators to the author, see `feedback.md` |
| `records/2026-12/<UTC time>_<station>_<random>.json` | One record each, in the folder of its local month. No file is ever written by two devices, so nothing has to be locked |

Stations, shifts and their times come from the design for dividing work between stations. A shift begins when its first checklist is finished at a station, and ends with "End shift". If nobody ends it, it is over after 16 hours.

**A unit that passes several stations:** without a network between them, a device cannot know what the others have finished. So a `unit-end` checklist opens at its own station after the last step there, and begins with the question whether the other stations, which it names, have finished the unit.

When several people work at different places of a station, each of them sees the final inspection of the unit.

**Without a network** a tablet uses its last copy of the checklists and the gage list, and says how old it is. It keeps new records and copies them when the folder is back. It deletes its own copy only after it has read the copied one back.

## On the screens

- **Operator:** large OK and Not OK buttons (64 points), one line for each question, and a count of what is open. "Finish" marks open lines, as Next does today. A note for the next shift is part of the end of shift, and the next start of shift shows it.
- **Voice:** "check done" answers the next open question with OK. Later: "not OK", and a number for a measurement, which the screen repeats and the operator confirms.
- **Author:** a window for the checklists of the instruction (`ChecklistDialog`), and one for those of the shop, the gage list and the records (`ShopDialog`). The search in the records finds, for example, all units that a gage has measured.
- **Browser viewer, checks in a step:** `question.js` asks for the value and `answers.js` judges it. It follows `Run::Judge` and `Run::Unfinished`, and `tests/files/answers.json` has examples that both are tested with. A change of the rules goes into both, with an example. The page knows no gage list, and a lead cannot release an answer, because nobody would find out later who did it.
- **Browser viewer, checklists (open):** shows the checklists and takes answers, but cannot keep records at first, because sharing is read only. The page has to say so. A checklist that must leave a record needs Operator.
- **PDF export:** prints the checklists with empty boxes, for use on paper.

## Parts of the program

| Part | What it does |
| --- | --- |
| `src/checklists` (new, no Qt) | Questions, judging answers, the gage list, records, the standard checklists, and the shop folder |
| `src/core` | `Project::checklists`, the `question` of a note, and `version` 2 |
| `apps/tablet` | `ChecklistRunner` beside `Player`, and `ChecklistView.qml` |
| `apps/desktop` | `ChecklistEditor`, `QuestionDialog`, `GageTable` and `RecordsPage`, in the two windows of `checklist_dialog.hpp` |

`src/core` has the types of a checklist, because projects contain them. `src/checklists` uses `src/core`, not the other way round.

## Order of work

1. `src/checklists` and the file formats, with tests: limits, due dates on the day itself and across years, a gage that is not in the list, records that cannot be written.
2. Checks with measurements and the final inspection, in Operator and Author.
3. Start and end of shift, the gage list and the handover note. After stations exist.
4. Records in Author, with export. Then voice, browser viewer and PDF.

## The standard checklists

**Start of shift**
- *Tools:* each tool of the instruction is here and not damaged. (stop)
- *Gages and calibration:* each gage of the instruction is here, and its calibration is not due. (stop)
- *Station:* Protective equipment is on. (stop) Guards and emergency stop work. (stop) Bench is clean and clear. Screws and other supplies are filled up. The right revision of the instruction is open. (stop)

**Before the job**
- Serial number or batch. (text, stop) All parts of the parts list are here. (stop) No part is damaged. (stop)

**Final inspection**
- Serial number. (text, stop) All steps are done. (stop) All screws are tightened to their torque. (stop) Moving parts move freely. (stop) No scratches, chips or burrs. (stop) Label is on and can be read. (stop)

**End of shift**
- *Put away:* each tool is back in its place. Torque wrenches are set to their lowest value. Gages are clean and in their cases. Damaged tools are marked and reported.
- *Ready for the next shift:* Unfinished units are labeled with their next step. Supplies are filled up, or what is missing is in the note. Bench and floor are clean, and waste is out. Air and power are off where they should be.
- The note for the next shift is part of the record and can stay empty.

These lists are our own wording. A shop has to check them against its own safety and quality rules.
