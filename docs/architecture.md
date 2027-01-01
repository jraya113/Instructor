# Architecture

Two apps share the libraries in `src/`. The apps have the windows, and the libraries know nothing about Qt. An arrow means "uses".

```mermaid
graph TD
    desktop[apps/desktop: Author] --> cad
    desktop --> viewer
    tablet[apps/tablet: Operator] --> cad
    tablet --> viewer
    cad[src/cad: opens a model file] --> spark[src/spark: reads .SPARK files]
    cad --> core
    spark --> core[src/core: model, project, saving]
    viewer[src/viewer: 3D view with VTK] --> core
    desktop --> shared[apps/shared: sound, spoken commands, drawings]
    tablet --> shared
    shared --> media[src/media: file kinds, WAV]
    media --> core
    shared --> voice[src/voice: spoken commands]
    desktop --> drawings[src/drawings: DXF to SVG]
    drawings --> core
    desktop --> motion[src/motion: how parts arrive]
    tablet --> motion
    motion --> core
    motion --> flexible
    viewer --> flexible[src/flexible: parts that bend]
    flexible --> core
    desktop --> tools[src/tools: hand tools in 3D]
    desktop --> assistant[src/assistant: AI and CAD programs]
    assistant --> tools
    assistant --> core
    tools --> core
    checklists[src/checklists: answers, gages, records] --> core
    feedback[src/feedback: notes to the author] --> checklists
    desktop --> feedback
    tablet --> feedback
    core --> s3d[third_party/spark3d: unchanged modules of Spark3D]
```

## The parts

| Part | What it does | Start reading at |
| --- | --- | --- |
| `src/core` | The model (a tree of named parts), the project (steps, tools, notes, media), and `.winst` files | `project.hpp`, `model.hpp` |
| `src/spark` | Turns a `.SPARK` file into a model | `spark_model.hpp` |
| `src/cad` | Picks the reader for a file ending | `open_model.hpp` |
| `src/viewer` | Shows a model, hides and selects parts, explodes, turns the camera | `model_view.hpp` |
| `src/publish` | Writes a project for browsers, as a folder or one file | `publish.hpp` |
| `src/share` | Lets browsers on the private network read a published folder, and takes pictures from the author's phone, see `camera.md` | `server.hpp`, `phone_inbox.hpp` |
| `src/media` | Tells pictures, videos, sounds and drawings by their first bytes, and writes WAV files | `media_type.hpp`, `wav.hpp` |
| `src/drawings` | Turns the lines, texts and dimensions of a DXF file into an SVG picture | `dxf_drawing.hpp` |
| `src/motion` | Finds from which side each part of a step can come without moving through others, and how flexible parts change their shape | `arrival.hpp`, `shape_changes.hpp` |
| `src/checklists` | Judges the answers of a checklist, knows which gages are due for calibration, and keeps records. Operator uses it through `ChecklistRunner` | `run.hpp`, `records.hpp`, `shop.hpp` |
| `src/feedback` | Keeps the notes of operators and the answers of the author as files in the shop folder. See `feedback.md` | `feedback.hpp` |
| `src/flexible` | Bends cables, sheets and seals to other shapes. See `flexible_parts.md`. The 3D view draws them | `middle_line.hpp`, `line.hpp`, `bending.hpp` |
| `src/tools` | Makes 3D models of common hand tools, which are our own designs. See `tools.md` | `tool_library.hpp` |
| `src/assistant` | Lets AI programs fetch models from CAD programs and draft the steps. See `assistant.md` | `mcp_server.hpp`, `cad_programs.hpp` |
| `src/voice` | Turns spoken words into commands or dictated text, see `voice.md` | `commands.hpp`, `conversation.hpp` |
| `apps/shared` | What both apps need from Qt: plays clips from memory, records, converts to WAV, listens for commands, and draws the pages of drawings | `clip_player.hpp`, `audio_recorder.hpp`, `voice_control.hpp`, `drawing_pages.hpp` |
| `apps/desktop` | Qt Widgets. `MainWindow` owns the project, `StepEditor` changes it. See [The window of Author](#the-window-of-author) | `main_window.hpp` |
| `apps/tablet` | Qt Quick. `Player` knows the step, `ModelItem` draws it, the `.qml` files are the screens | `player.hpp`, `Main.qml` |
| `tools` | Programs for developers: `instructor_model_info` checks model files, `instructor_make_sample` makes the sample | |
| `third_party/spark3d` | Copies of Spark3D's modules. `scripts/update_spark3d.ps1` renews them. Never edit them | `README.md` there |

## How things work

- **Opening a file** runs on a second thread in both apps, because large models take seconds. The result is a `Project`, or a sentence that says what is wrong.
- **Errors** come back as `core::Result`, with a text for the user. Exceptions do not leave a library.
- **IDs of parts** connect steps with the model. For models from Spark3D they are Spark3D's body IDs, so steps can go back to Spark3D later. For others they are the path of names.
- **Which parts a step shows:** a part is hidden until the step that adds it. A part that no step adds is always there, and so is an assembly fixture (see `fixtures.md`). `Project::PartsStillMissing` has this rule for both apps. A step can also hide parts that are there, or make them see-through. `core::SightIn` has that rule, see `step_sight.md`.
- **Moving through the steps:** `core::Progress` knows which steps are for the place of the operator, what is ticked and done, and what holds a step back. `Player` asks it. Browsers have the same rules in `apps/browser/viewer/progress.js`. A change goes into both, with an example in `tests/files/progress.json`, which both are tested with.
- **Projects contain the model**, so the tablet needs only one file. See `project_file.md`.
- **Undo and redo:** `core::History` keeps the project as it was before each change. Whoever changes the project calls `MainWindow::SetEdited(true)` once afterwards, and nothing else. See `undo.md`.
- **Work that is not saved:** `desktop::Recovery` keeps a copy of it while there are changes, and Author offers it after a crash. See `recovery.md`.
- **The model file changes later:** a project has its own copy of the model, and a link to the file. Author compares the two and offers the newer model. See `model_link.md`.
- **FBX files:** `src/cad` reads them with Assimp. All other mesh files go through the copied Spark3D code.
- **Files of other CAD programs:** `src/cad` starts the program cadmpeg, which turns them into STEP. It is only looked for beside the app.
- **Drawings** are attachments of a step, with the page that the step begins with. `DrawingPages` draws PDF, SVG and pictures for both apps. DXF becomes SVG when it is added. What cannot be shown, such as hatches, is counted, and Author says so.
- **How parts arrive:** `SidesOfArrival` first takes what the author chose. Otherwise it tries the side of the exploded view, then the six sides of the model, and takes the one where the least of the part is blocked by parts that are there already. It looks along the way with a grid of heights, so it knows holes and pockets. It only knows straight ways, and parts of the same step do not block each other. An assembly that a step adds as a whole moves as one.
- **PDF export:** `ExportPdf` writes A4 or Letter pages with the same look as the picture of a step (`step_sheet.hpp`): what is needed, the steps, and the pages of drawings that the steps begin with. `MainWindow::ModelIn` makes the pictures of the model. For the PDF and for browsers they show it as Operator opens it, unless the author chooses the view of Author in `PdfDialog`. New parts are blue there, as in Operator.
- **The name of an instruction:** a new one has the name of its model as `Project::title`. `core::NameOf` gives the name of the file until someone sets a title, in the field above the steps in Author or with an AI program. Everything that shows a name asks `NameOf`. Notes of operators are found by the title or the name of the model, see `core::IsNamed`.
- **Shared files:** `SaveProject` never replaces a read-only file. `StateOf` remembers the time and size of a file, so that Author notices when someone else has changed it.
- **3D on the tablet:** VTK may be touched only on the thread that draws. `ModelItem::Change` sends each change there. Qt Quick must draw with OpenGL, which `main.cpp` sets before the app starts.

## The window of Author

`MainWindow` has the menus and the panels, and lets them work together. Its functions are in several files, one for each subject, such as `undoing.cpp`, `saving.cpp` and `pictures.cpp`. What can stand alone is a class of its own, so that the window has less to remember:

| Class | What it knows |
| --- | --- |
| `StepDisplay` | What the 3D view shows of a step: parts, tools and movement, and which parts the author hid |
| `SavedFile` | Where the instruction is saved, and whether someone else has changed that file |
| `FileReader` | Reads a project or a model in the background |
| `ModelWatch` | Whether the file of the model has changed, see `model_link.md` |
| `Recovery` | The copy of work that is not saved, see `recovery.md` |

These classes ask and tell nobody. Windows with questions and messages belong to `MainWindow`. Put a new feature into a class like these when it has something to remember.

## The browser viewer

`src/publish` turns a project into a folder for browsers, `src/share` shares it on the shop network, and `apps/browser` has the page. `apps/browser/phone` is another page, for taking pictures with a phone (see `camera.md`). `cmake/BrowserViewer.cmake` packs the page's script together with three.js. `browser_viewer.md` has the design and its reasons.

`edges.md` describes the dark lines around the parts, which the apps and the browser viewer draw in the same way.

## Decisions

| Decision | Why |
| --- | --- |
| The same libraries and versions as Spark3D | Files and shapes mean the same in both, and the built libraries can be shared |
| Copies of Spark3D's modules, not links to its folder | This project builds without Spark3D, and a change there breaks nothing here |
| Only the modules without GPL code | Spark Assembler can stay closed source |
| Finished shapes are read from `.SPARK` files, and never calculated again. Only standard parts are made from their tables, as Spark3D does it | Calculating the others needs modules that use GPL code |
| Warnings are errors, and one script builds and tests | The same check for everyone, without rented computers |

## Known limits

- Mirrored parts and cuts that were made in a Spark3D assembly are not shown when the file was saved before v0.8.0-review.14. Patterns are, unless they leave copies out. Copies get the name of their part, not of the pattern. In STEP files they are found by their shape, see `src/cad/src/copy_names.hpp`. The IDs still come from the names in the file.
- Of a Spark3D presentation, the steps and the model are read. Its animation, arrows and texts are not.
- An assembly with presentations in its own file opens with the steps of the first one that has steps. The others are named in a warning.
