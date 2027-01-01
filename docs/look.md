# Colors and fonts

Author, Operator and the finished instructions can each look different. There are three choices, and none changes the steps.

| What | Who chooses it | Where | Where it is kept |
| --- | --- | --- | --- |
| The look of an instruction | The author | Author: View, Look of this instruction | In the project file |
| The look of Author | Each user | Author: View, Look of Author | In the settings of the computer |
| The look of Operator | Whoever uses the device | Operator: Display | In the settings of the device |

## The look of an instruction

The author chooses a main color, the colors of the text, the panels and the background, a font, and a text size from 80 to 160 %. There are ready looks to begin with, and an example shows the result. **New instructions begin with this look too** keeps it for the next ones on this computer.

`core::Look` in `src/core` holds these values, and `core::ColorsOf` works out all other colors, such as lines and the text on buttons. Everything that shows an instruction uses it, so that it looks the same everywhere:

- **Operator**, until someone chooses another look on the device.
- **The page for browsers.** `instruction.js` has the colors, and `viewer.js` puts them into the style of the page.
- **The PDF and the picture of a step.** Paper stays white to save ink. The text and the titles get the chosen colors when they can be read on white.

What stays the same:

- **Warnings, cautions and good answers** (`kWarningColor`, `kWarningStrong` and the others in `look.hpp`) keep their colors and dark text in every look, because they have a meaning.
- **The view of the model** keeps its light background.

The dialog says when a color is hard to read. It uses the contrast that WCAG 2 defines: at least 4.5 for text, and 3 for buttons.

Spark Assembler brings no fonts. The author can choose any font of their computer. A device that does not have it shows its own one, so common fonts are the safe choice.

### In the project file

`look` in `project.json` is only there when something differs from the standard, and has only what differs:

| Name | What it is |
| --- | --- |
| `main`, `text`, `panel`, `page` | Colors such as `"#1f6fe5"` |
| `font` | The name of a font family |
| `textPercent` | The size of the text, 100 for the usual one |

`look` is not among the `needs` of the file. Programs from before it, up to Trial 3, open the file and show the same steps in the standard look. When such a program saves the file, the look is gone, but nothing of the work. A value that cannot be read counts as the standard.

## The look of the apps

- **Author** follows the system, or takes the colors of a ready look. The main color, the font and the size can be chosen too. Every choice shows at once, and Cancel takes it back. See `apps/desktop/src/app_look.hpp`.
- **Operator** begins with the look of the instruction. The colors, the main color and the font can be replaced one by one, and a larger text size is added to that of the author. It offers only main colors that can be seen in the chosen colors. `Appearance` in `apps/tablet/src` works it out, and `Theme.qml` gives it to the screens. New screens take every color and font from `Theme`, and text sizes from `Theme.px()`.
