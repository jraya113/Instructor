# The project file (`.winst`)

A project is a ZIP file, so any ZIP program can look inside. It holds everything that the tablet app needs, also the model.

| Entry | What it is |
| --- | --- |
| `project.json` | The title, the tree of the model, and the steps. UTF-8 JSON |
| `model/1.brep`, ... | The shape of one part each, in its place in the model, in the BREP format of Open CASCADE |
| `media/...` | Pictures, video, audio and drawings of the steps |

## `project.json`

- `format` is `"Instructor project"`, after the name that the program had until Trial 11, and `version` is 1 or 2. A program must refuse a newer version. The version goes up when an older program could misread a new file, or lose something when it saves it.
- `needs` is a list of words, and only there in version 2. Each stands for something that the project uses, and that a program must know to open it: `stations`, `checklists`, `flexible`, `drawn-cables`, `plugs`, `connectors`, `stretching`, `not-shown`, `fixtures`, `hidden-in-step`, `see-through`, `phases` or `source-document`. A program refuses a project that needs something it does not know. When it saves, it writes the words for what the project uses then. Without any, the file has version 1.
- `stations` are the work stations, when the work is divided. One has an `id`, a `name` and `places`, which is a list with an `id` and a `name` for each place where one person works. These IDs are random, so that the same ID always means the same station.
- `phases` group the steps. One has an `id`, which is random too, and a `name`. They are in order, and can be empty. It is only there when there are phases.
- `model` has the `name`, the `file` name that it came from (without the folder), and `nodes`. It can have `source`, the link to that file, see `model_link.md`. That is not in `needs`, because the project is whole without it. `sourceDocument` beside it names the document in that file, when it is not the main one. Then `source-document` is in `needs`, because Trial 8 knows `source` only, and would take over the main model. `chosenNames` has the parts and assemblies that the author renamed: the ID and the name of each. The nodes have these names already, and the list only keeps them when a new version of the model is taken over. It is not in `needs`: when an older program saves the project, the names stay, but they go back to those of the CAD file once a newer model is taken over. It can have `notShown`, a list with the names of parts that the CAD file places but that have no shape here. Then `not-shown` is in `needs`, and every program has to say so where people build from the model. It can have `fixtures`, a list with the IDs of the parts and assemblies that only hold the product, see `fixtures.md`. Then `fixtures` is in `needs`. A node has an `id`, a `name`, and can have a `color` (red, green and blue from 0 to 1), a `shape` (the name of its entry) and `children`.
- `steps` are in order. A step has an `id`, `title`, `text`, `parts`, `fasteners`, `tools`, `notes` and `attachments`.
  - `parts` are the IDs of the nodes that are added in the step. An assembly stands for all parts in it. IDs that the model does not have are kept, because they can come back with another version of the model.
  - `fasteners` can be missing in files of the first version of the app. One has a `name`, a `size` such as `M6 x 45`, a `torque` such as `10 Nm`, and a `count`.
  - A tool has a `name`, a `setting` such as `25 Nm`, and a `count`. It can have a `picture`, which is the name of a file in `media/`.
  - A note has a `text` and a `kind`: `info`, `caution`, `warning` or `check`. A check that asks for more than a tick has a `question`, see `checklists.md`.
  - `arrivals` is only there when the author chose from where parts come to their places. It has a direction `[x, y, z]` in the model for the ID of each such part. `[0, 0, 0]` is for a part that does not move.
  - `hidden` and `seeThrough` are lists with the IDs of parts and assemblies that would cover the work, see `step_sight.md`. They are only there when the step has some, and then `hidden-in-step` or `see-through` is in `needs`.
  - `station` and `place` are the IDs of who does the step. Without `station`, it is for everyone, and without `place`, for everyone at the station. The steps of one person are done in the order of the list. Different people work at the same time.
  - `after` is a list of the IDs of steps that other people have to finish first.
  - `phase` is the ID of the phase that the step is in. The steps are in the order of the phases, and those without one come first. A program that reads another order sorts them so, and drops a phase that is not in `phases`.
  - An attachment has a `kind` (`picture`, `video`, `audio` or `drawing`), a `caption`, and the name of its file in `media`. A drawing is a PDF file, an SVG file or a picture. It can have a `page`, counted from 1, which the step begins with. Without it, that is the first one. DXF files become SVG when they are added.
- The name of a file in `media` has only letters, digits, `-`, `_` and `.`. No two differ only in capital letters.
- `flexible` says which parts can bend, by their IDs, and `shapes` in a step says how they change their shape there. `flexible_parts.md` has their format.
- `checklists` are what an operator checks before or after each unit. `checklists.md` has their format.
- `shiftChecklists` says whether the instruction uses the shop's checklists at the `start` and the `end` of a shift. It is only there when one of them is `false`.
- `look` has the colors, the font and the text size of the instruction, as far as they differ from the standard. `look.md` has its format.
- `nextStep` is the number for the ID of the next new step.

The ID of a node is the name of its body for models from Spark3D, such as `body_3`, and the path of names for others, such as `Pump/Shaft`. A part keeps its ID when a newer version of the model is taken over in which it has another name, so an ID can have a name from before.
