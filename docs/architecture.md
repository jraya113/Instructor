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
    core --> s3d[third_party/spark3d: unchanged modules of Spark3D]
```

## The parts

| Part | What it does | Start reading at |
| --- | --- | --- |
| `src/core` | The model (a tree of named parts), the project (steps, tools, notes, media), and `.winst` files | `project.hpp`, `model.hpp` |
| `src/spark` | Turns a `.SPARK` file into a model | `spark_model.hpp` |
| `src/cad` | Picks the reader for a file ending | `open_model.hpp` |
| `src/viewer` | Shows a model, hides and selects parts, explodes, turns the camera | `model_view.hpp` |
| `apps/desktop` | Qt Widgets. `MainWindow` owns the project, `StepEditor` changes it | `main_window.hpp` |
| `apps/tablet` | Qt Quick. `Player` knows the step, `ModelItem` draws it, the `.qml` files are the screens | `player.hpp`, `Main.qml` |
| `tools` | Programs for developers: `instructor_model_info` checks model files, `instructor_make_sample` makes the sample | |
| `third_party/spark3d` | Copies of Spark3D's modules. `scripts/update_spark3d.ps1` renews them. Never edit them | `README.md` there |

## How things work

- **Opening a file** runs on a second thread in both apps, because large models take seconds. The result is a `Project`, or a sentence that says what is wrong.
- **Errors** come back as `core::Result`, with a text for the user. Exceptions do not leave a library.
- **IDs of parts** connect steps with the model. For models from Spark3D they are Spark3D's body IDs, so steps can go back to Spark3D later. For others they are the path of names.
- **Which parts a step shows:** a part is hidden until the step that adds it. A part that no step adds is always there. `Project::PartsStillMissing` has this rule for both apps.
- **Projects contain the model**, so the tablet needs only one file. See `project_file.md`.
- **3D on the tablet:** VTK may be touched only on the thread that draws. `ModelItem::Change` sends each change there. Qt Quick must draw with OpenGL, which `main.cpp` sets before the app starts.

## Decisions

| Decision | Why |
| --- | --- |
| The same libraries and versions as Spark3D | Files and shapes mean the same in both, and the built libraries can be shared |
| Copies of Spark3D's modules, not links to its folder | This project builds without Spark3D, and a change there breaks nothing here |
| Only the modules without GPL code | Instructor can stay closed source |
| Finished shapes are read from `.SPARK` files, and never calculated again | Calculating them needs modules that use GPL code |
| Warnings are errors, and one script builds and tests | The same check for everyone, without rented computers |

## Known limits

- Standard parts from Spark3D's library, such as screws and nuts, are not in a `.SPARK` file as shapes. The app says which ones are missing. A STEP export from Spark3D has them.
- Patterns, mirrors and cuts that were made in a Spark3D assembly are not shown.
- Of a Spark3D presentation, the steps and the model are read. Its animation, arrows and texts are not.
