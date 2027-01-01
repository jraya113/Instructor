# Design of the tablet app

The tablet app takes the tablet mode of Spark3D v0.8.0-review.13 as its model, so that someone who knows one app finds their way in the other. The screens are written new for Spark Assembler. Spark3D's own tablet code depends on its document module, which cannot be copied here (see `spark3d_review.md`).

## Taken over from Spark3D

- The 3D model fills the screen, and the tools are in light floating panels with round corners.
- The name of the document is at the top left and opens the file menu. Panels are chosen at the top right and open below. The main menu is a narrow column at the left.
- Buttons have an icon with a short label. Nothing to tap is smaller than 46 points.
- The app shows few tools at a time: those that fit what is selected.
- Numbers are typed on a keypad on the screen.
- Press and hold a button to see what it does. A button that cannot be used is gray and says why.

| Gesture | What it does |
| --- | --- |
| Tap | Select a part |
| Drag with one finger | Turn the view |
| Drag or pinch with two fingers | Move and zoom |
| Swipe left or right with three fingers | Undo or redo, only while editing |

## Different in Spark Assembler

- **Steps come first.** A bar at the bottom shows the title and number of the step, with large Previous and Next buttons.
- **Swiping between steps** works on that bar and on the instruction panel. On the model, one finger already turns the view.
- **Larger controls** for operators, who may wear gloves: at least 64 points for Previous, Next and the microphone. The microphone looks like the buttons beside it, but a tap just next to it counts too.
- **All steps are in a list at the left**, with the current one highlighted, those that are done ticked, and a line that shows how far the work is. A tap goes to a step. A step is done when the operator went on from it with all checks ticked. On a narrow screen, **Steps** opens the list.
- **Work stations:** when the work is divided, Operator first asks where the operator works, and then shows only the steps for that place. A step that has to wait for others says for which, and goes on when the operator confirms that they are finished.
- **Tools and instruction are always visible together**, in one panel beside the model that is open from the start. Nobody should have to switch between what to do and what to do it with. **Drawing** has a button of its own when the step has one, and opens it beside the model on half of the screen. Warnings show by themselves when a step opens.
- **A tool** can have a picture. A tap on it shows it large.
- **Checks** have a box to tick. While one is open, Next opens the instruction and marks what is missing. The ticks are kept until the project is opened again, and are not saved. Autoplay does not wait for them. A check that asks for a measurement or an answer opens its question instead of taking a tick.
- **Checklists** cover the screen, because the work waits for them. On the last step, Next becomes **Finish unit**. **Shop folder** chooses the folder for the checklists of a shift, and **End shift** takes its place while a shift runs. See `checklists.md`.
- **Report a problem** takes a picture of the screen, on which the operator circles what is wrong, and sends it to the author. See `feedback.md`.
- **Display** changes the colors, the main color, the text size and the font of this device. Without a choice, the screen has the look that the author gave the instruction. See `look.md`.
- **Microphone:** one tap starts listening, and the screen shows what was understood. See `voice.md`.
- **Viewing is the normal state.** Editing is switched on, so that nobody changes an instruction by accident.
