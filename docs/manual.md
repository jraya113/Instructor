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

## With every change and every version

1. A change of a screen changes the manual in the same commit.
2. For a new version, set its number at the start of the manual, and bring "What is new" up to date.
3. Take new pictures of the screens that changed.

## The system requirements

The chapter "System requirements" keeps measured figures apart from estimates. Correct it when somebody measures on Windows, or when a change needs clearly more memory. The figures of 2 January 2027 come from release builds on Linux with a virtual screen:

- Author and Operator opened each model with `--self-test --picture=file.png`, Operator also with `--step=` and the number of the last step, because it draws only the parts up to the current step. The figure is the most memory that the program had (`VmHWM`), with the pictures drawn by the processor.
- The STEP assemblies had 100, 1,000 and 5,000 parts. Every second part was a plate of its own shape with 12 to 18 holes, the others were four kinds of screws. Each part had a step of its own.
- Speech was `instructor_hear` with 5 seconds of sound.
- The size of the installed programs is that of the unpacked ZIP file of Trial 11.
