# The user manual

The manual is for the people who use Spark Assembler. Author shows it under **Help > User manual** or with F1, Operator with the button **Help** on the start screen and in the bar at the top. Both work without a network, because the manual is built into the programs.

## Where it is

| Path | Purpose |
| --- | --- |
| `apps/shared/manual/manual.md` | The whole text. Nothing else holds a copy |
| `apps/shared/manual/images` | The pictures |
| `apps/shared/src/manual.cpp` | Splits the text into topics and searches them |
| `apps/shared/src/manual_text.cpp` | Sizes of headings, tables and pictures |
| `apps/desktop/src/manual_window.cpp` | The window in Author |
| `apps/tablet/src/manual_pages.cpp`, `qml/ManualView.qml` | The screen in Operator. It has the chapters that matter on the shop floor |

## Rules for the text

- Every heading has an ID: `## Checklists {#checklists}`. Links use it, so keep it when you change the heading.
- Every heading has text of its own below it.
- Names of buttons and menus are bold and spelled as on the screen.
- Say what does not work yet, and what nobody has tried.
- Pictures are `![What it shows](images/name.png)`, taken at twice the size of the screen, and saved with 256 colors to keep the programs small. No names of people, customers or folders in them.

The tests in `tests/apps/manual_tests.cpp` find missing IDs, links that lead nowhere, missing pictures and pictures that nobody uses.

## With every change and every trial

1. A change of a screen changes the manual in the same commit.
2. For a trial, set the name of the trial at the start of the manual, and bring "What is new" up to date.
3. Take new pictures of the screens that changed.
