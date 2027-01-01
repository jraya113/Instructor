# Changes wanted in Spark3D

What Spark3D should change, so that it works better with Spark Assembler. The owner decides when they are made. Spark Assembler's side changes nothing in Spark3D itself.

Found with Spark3D v0.8.0-review.13. Add an entry as soon as a gap is found, and say how it was found. When a change is in a release of Spark3D, write that release under "State".

"Needed" means that something is missing or wrong without the change. "Helpful" means that there is a way around it.

| # | Change | Importance | For phase | State |
| --- | --- | --- | --- | --- |
| 1 | Save finished shapes for what an assembly makes itself | Needed | 2 | In v0.8.0-review.14 |
| 2 | Save finished shapes of unfolded sheet metal and of molded parts | Helpful | 2 | In v0.8.0-review.14 |
| 3 | Room for instructions in the steps of a presentation | Needed | 6 | In v0.8.0-review.14 |
| 4 | Keep values that Spark3D does not know in a presentation | Needed | 6 | In v0.8.0-review.14 |
| 5 | Put the library of standard parts in a module of its own | Helpful | Any | In v0.8.0-review.14 |
| 6 | Read texts and dimensions from DXF files | Helpful | 3 | In v0.8.0-review.14 |
| 7 | Save the shapes of parts that are placed in another version | Needed | 2 | In v0.8.0-review.14 |
| 8 | Spark Vault lists an instruction with its assembly | Needed | Any | Built, not released yet |
| 9 | Give mirrored and repeated parts the name of their part | Helpful | Any | Built, not released yet |
| 10 | Spark Vault knows the name Spark Assembler | Helpful | Any | Partly written, not tested or released yet |

Spark3D v0.8.0-review.14, made from commit `c3d6edfa`, has 1 to 7. Spark Assembler reads its files. Files that Spark3D made itself are among the tests, and some of them were changed and saved with the finished program: parts in several versions, an assembly with cuts, patterns, a mirrored part and unfolded sheet metal, and a presentation with instructions and media. Volumes, boxes and steps are compared with what Spark3D says they should be.

## What Spark3D made of it

Compared with the branch `claude/instructor-changes` on 31 December 2026, by reading its code. The branch is part of the main branch now, and the file format did not change on the way. The points about `ContentIn`, versions of parts, media, joined steps and mirrored texts come from the notes of the Spark3D project, and were not checked in its code yet. Where this differs from the wishes below, this counts. The full description is in its `FILE_FORMAT.md`.

- **1, bodies that are there several times:** Only the first one has a `file`. Others have `copyOf`, with the ID of the first one, and `place`, which says where the copy is. This keeps files with patterns small, and Spark Assembler can place shapes too. A copy never names another copy.
- **1, checksums:** `package::ContentIn` gives the checksum of a document in a file that is already open, such as a copy in `linked/`.
- **3, media:** A file in `media` also stays when a text anywhere in the unknown values is exactly its name. So later values of Spark Assembler can name files.
- **4, joined steps:** When someone joins two steps, unknown objects with the same name are merged. The first step wins for a member that both have. The `id` of the second step is gone, so other steps can name one that is not there.
- **5:** The code for rockets left `core/generators`, which now needs only `core/kernel`.
- **6:** Texts in mirrored blocks can be read too.
- **7:** Each component with `configuration` is in `bodies`, also when the version is the active one of its file. An assembly that was saved earlier has none of them, so Spark Assembler shows a component with `configuration` that is not in `bodies` only when the file of the part has that version as its active one. Otherwise it says that the part is missing.

## What the Spark3D project says about them

From its notes on 30 December 2026, not from a check of its code. Nothing speaks against any of the changes. It plans them after its BIM work and before its refactoring, and works from this file.

- **1 and 2:** The shapes were left out on purpose, to keep the files small and because the parts of an assembly hold their own. The mark for the versions of the parts is a must. Without it, an old shape could be shown.
- **3 and 4:** Spark Vault compares files, so a document that did not change must be saved as exactly the same bytes. Unknown values have to be written back unchanged and in a fixed order. Make 4 before 3 or together with it.
- **1 to 3:** They may raise the version of the file, and an older Spark3D then refuses it. So make them in one release.
- **Accepted on 30 December 2026:** `shapes/shapes.json` gets version 3 for assemblies, unfolded sheet metal and molded parts. A presentation gets version 3 when a step has one of the new values, and stays at 2 otherwise. Molded parts belong to 2. That project says so before it merges if its code speaks against any of this.
- **5:** It fits the refactoring that is planned there.
- **6:** Approved on 30 December 2026. It is built together with 1 to 5. That project says which version has them.

## 1. Finished shapes in assemblies

- **Now:** Spark3D stores no finished bodies in an assembly, because the files of its parts have them. But patterns, mirrors and cuts that are made in the assembly itself are in no part.
- **Effect:** Spark Assembler cannot show them. It says so, and asks for a STEP export.
- **Change:** Store the bodies that the features of the assembly make or change, and only those. Leave out an assembly that has no such features.
- **Where:** `CanKeepBodies`, `StoreBodies` and `ReadBodies` in `core/document/src/stored_bodies.cpp`, and "The finished bodies" in `core/package/FILE_FORMAT.md`.

`shapes/shapes.json` of such an assembly has these values:

| Value | Type | Meaning |
| --- | --- | --- |
| `version` | Integer | 3. Versions 1 and 2 stay for all other documents |
| `history` | Text | As in version 2 |
| `displayOnly` | Boolean | `true`: only for showing the model. Spark3D itself can go on building the bodies when it opens the document |
| `parts` | Object | For each `component` of an active feature, exactly as the feature writes it: the checksum of the content that the shapes were made from, as `package::ContentAt` gives it. Standard parts are left out, because their name says all |
| `bodies` | List | The bodies that the assembly made or changed. `id`, `name` and `file` as in version 2, in their place in the assembly. `faces`, `edges` and `lostIds` can be missing |
| `removed` | List of texts | The IDs of bodies that come from a part and that the assembly used up, for example by joining them to another one. Can be missing |

A program that shows the assembly takes all bodies of the parts, leaves out those in `removed`, and puts those in `bodies` in the place of the ones with the same `id`, or beside them.

- **The version must go up.** An older Spark3D would take the list for all bodies of the assembly. With version 3 it ignores the folder and builds the bodies, as it does now. The version of `document.json` stays.
- **When the shapes count:** only when `history` fits, and when every part that the program is about to show has the checksum in `parts`. Otherwise it must not show them, and says that they are missing. This is the mark that keeps an old shape from being shown. `history` alone is not enough, because it does not change when a part in the same file does.

## 2. Unfolded sheet metal and molded parts

- **Now:** Two kinds of parts are saved without finished bodies: sheet metal that was unfolded and not folded back, and parts with a `MoldedPart` feature. `CanKeepBodies` leaves out both. `FILE_FORMAT.md` names only the sheet metal.
- **Effect:** Spark Assembler cannot show them.
- **Way around:** Fold the part back before saving, or export STEP.
- **Change:** Store the finished bodies here too, with `version` 3 and `displayOnly`, as in 1. `bodies` then has all bodies of the part, and `parts` and `removed` are missing. Spark3D can go on building these parts when it opens them, because it needs what is not in the shape, such as the open bends.
- **Where:** The same as for 1.

## 3. Instructions in presentation steps

- **Now:** A step of a presentation has a `title` and its `bodies`, and nothing else.
- **Effect:** Text, fasteners, tools, warnings, checks, pictures, video and audio cannot go to Spark3D. An export would lose them.
- **Change:** Add the values below to a step, and a folder for the media. Showing them in Spark3D can come later. Keeping them cannot.
- **Where:** `PresentationStep`, `ToJson`, `ViewsFrom`, `SavePresentation` and `LoadPresentation` in `core/document/src/presentation_file.cpp` and its header, `SaveEntries`, and "Presentations" in `FILE_FORMAT.md`.

### The values of a step

All names and types are settled. They are the same as in Spark Assembler's `project_file.md`. If Spark Assembler's code turns out to differ, the code changes and not this list.

| Value | Type | Meaning | State in Spark Assembler |
| --- | --- | --- | --- |
| `title` | Text | As now | Tested |
| `bodies` | List of texts | As now | Tested |
| `id` | Text | Names the step, so that it is found again after steps were moved. No two steps of a view have the same one | Tested |
| `text` | Text | What to do | Tested |
| `fasteners` | List of objects | Screws, nuts and the like that are put in | Tested |
| `tools` | List of objects | What the operator needs | Tested |
| `notes` | List of objects | Warnings, checks and hints | Tested |
| `attachments` | List of objects | Pictures, video, audio and drawings | Pictures, video and audio are tested. Drawings are in Phase 3 |

A **fastener**:

| Value | Type | Meaning |
| --- | --- | --- |
| `name` | Text | `Socket head cap screw ISO 4762` |
| `size` | Text | `M6 x 45`. Can be empty |
| `torque` | Text, with its unit | `10 Nm`. Can be empty |
| `count` | Integer from 1 | How many |

A **tool**:

| Value | Type | Meaning |
| --- | --- | --- |
| `name` | Text | `Torque wrench` |
| `setting` | Text, with its unit | `25 Nm`, `5 mm`. Can be empty. The torque that a tool is set to is here |
| `count` | Integer from 1 | How many |
| `picture` | Text | Optional. A picture of the tool: the name of its file in the folder `media`, without the folder |

A **note**. A check is a note of the kind `check`:

| Value | Type | Meaning |
| --- | --- | --- |
| `kind` | Text | `info`, `caution` (something can be damaged), `warning` (someone can be hurt) or `check` (to be checked before going on) |
| `text` | Text | What it says |

An **attachment**:

| Value | Type | Meaning |
| --- | --- | --- |
| `kind` | Text | `picture`, `video`, `audio` or `drawing` |
| `media` | Text | The name of its file in the folder `media`, without the folder |
| `caption` | Text | Can be empty |
| `page` | Integer from 1 | Only for a drawing, and optional: the page that the step begins with, counted from 1. Without it, that is the first one. In a PDF file it is the place of the page in the file, and not a number printed on it. In a Spark3D drawing with several sheets it is the place of the sheet in the file. DXF, SVG and pictures have one page. When the file has fewer pages, the last one is shown |

```json
{
 "attachments": [
  {"caption": "The seal in its groove", "kind": "picture", "media": "seal.png"},
  {"caption": "How to seat it", "kind": "video", "media": "seat_the_seal.mp4"}
 ],
 "bodies": ["body_3", "body_4"],
 "fasteners": [
  {"count": 2, "name": "Socket head cap screw ISO 4762", "size": "M6 x 45", "torque": "10 Nm"}
 ],
 "id": "step-2",
 "notes": [
  {"kind": "warning", "text": "Wear gloves."},
  {"kind": "check", "text": "The block sits flat on the plate."}
 ],
 "text": "Put the block on the plate.\nTighten both screws in turns.",
 "title": "Fasten the block",
 "tools": [
  {"count": 1, "name": "Torque wrench", "setting": "10 Nm"}
 ]
}
```

### Rules for the values

- **Texts** are plain UTF-8 without formatting. Lines end with `\n`.
- **Lists** keep their order.
- **A missing value** is an empty text or an empty list, and 1 for `count`. In a note and an attachment `kind` must be there, and in an attachment also `media`.
- **An empty value is not written.** `title` and `bodies` always are, as now. So a presentation without instructions gives the same bytes as before. Inside a fastener, tool, note or attachment, all values are always written, except for the `picture` of a tool, which is only written when there is one.
- **A kind that a program does not know** is kept. It shows such a note like `info`, and leaves out such an attachment.
- **An attachment whose file is missing** is kept, and is not shown.

### The media files

- They are in the folder `media` beside `presentation.json`: `media/seal.png` for the main document, and `presentations/Pump/media/seal.png` for the presentation "Pump".
- A name has only the letters A to Z and a to z, digits, `-`, `_` and `.`, and does not start with a dot. No two in a folder differ only in capital letters.
- Several attachments and tools can use one file. A file that no attachment, no tool and no unknown value of any view uses is left out when the presentation is saved.
- The first bytes of a file say what it is, not its ending. Spark Assembler takes PNG and JPEG pictures, MP4, MOV, MKV, WebM, AVI and WMV videos, and WAV, MP3, M4A, AAC, FLAC and OGG sounds.
- Video clips can have some hundred megabytes. Read them when they are played, not when the presentation is opened.
- `SavePresentation` now writes only `presentation.json`, and everything else in its folder is gone after a save. It has to write the media files again, in the order of their names.
- The manifest lists them like every entry. Their `role` can be `media`.

### The version

`FILE_FORMAT.md` lets the version stay when an older program can leave out a new value. Here it cannot: it would lose warnings and media without a word when it saves. So it is `version` 3 for a presentation in which a step has one of the new values, and 2 for all others. Older versions of Spark3D then refuse only the presentations that they would damage. The Spark3D project has accepted this. Spark Assembler has to accept version 3 first, which is a small change.

A step can also have a value that this Spark3D does not know, such as `shapes` for flexible parts. Then the presentation is saved with `version` 3 too, and the value is kept (see 4). If the version depended only on the values that Spark3D knows, it would go back to 2, and an older Spark3D could open the file and drop the value. This helps only from the version of Spark3D that has 3 and 4 on. Earlier ones, such as v0.8.0-review.13, are kept out by the version number alone. Accepted by the Spark3D project on 30 December 2026, before a check against its code.

## 4. Unknown values in presentations

- **Now:** Spark3D reads the values it knows, and writes only those when it saves.
- **Effect:** Anything that Spark Assembler adds is gone after someone saves the presentation in Spark3D. This also holds for values that come after change 3.
- **Change:** Keep unknown values, and write them back. `FILE_FORMAT.md` should ask this of every program.
- **Where:** `ViewsFrom`, `ToJson`, `LoadPresentation` and `SavePresentation` in `core/document/src/presentation_file.cpp`. `SerializeViews` and `ParseViews` need it too, because the views are in a record while a presentation is open.

The rules:

- **Where unknown values are kept:** in the presentation itself, in each view, in its `camera`, in each step, and in each fastener, tool, note and attachment. The actions of `animation` are the same as in `document.json`, and are not part of this change.
- **They belong to their object.** They move with it when the order changes, go with it when it is deleted, and are copied with it. A copied step gets a new `id`.
- **They are not changed**, whatever their type is: text, number, boolean, null, list or object.
- **The order is fixed.** All values of an object are written in the order of their names, known and unknown together. The JSON library that Spark3D uses does this already. So an unchanged presentation gives exactly the same bytes, which Spark Vault needs.
- **Unknown files** in the folder of the presentation are kept too, except for unused ones in `media`.
- **Tests that would show it:** load and save a presentation with an unknown value in each of these places, and compare the bytes with those of the first save. Then move, copy and delete a step.

## 5. Library of standard parts

- **Now:** The screws, nuts and bearings are in `core/generators`. One other file of that module, `rocket_shapes`, needs `core/rocketry`, which has code for OpenRocket files.
- **Effect:** Spark Assembler copies a list of single files, and has a build file of its own for them. The list can go out of date. The copy is from review.13, which added many standard parts.
- **Change:** Move the library to a module such as `core/standard_parts`, which needs only `core/kernel`. Or move `rocket_shapes` out of `core/generators`.

## 6. Texts and dimensions of DXF files

`IoPipeline::ImportDxf` gives the lines and curves of a drawing, and counts texts and dimensions as `skipped`. A drawing without its dimensions is of little use on the shop floor. Author says that they are missing, and suggests a PDF file.

Wanted, only for showing the drawing as it looks:

- A list `texts` in `Sketch2DData`, each with its words, place, height and angle, for TEXT, MTEXT, and the texts inside of the blocks that belong to DIMENSION entities.
- The lines and arrows inside of those blocks, like the other lines of the drawing.

Not needed: the value of a dimension as a number, and the points that it measures. Spark Assembler shows a dimension and does not calculate with it. Sketches can go on ignoring the texts.

## 7. Parts placed in another version

- **Now:** A part can have versions, such as lengths of 50 mm and 80 mm. A component says in `configuration` which one it places. The file of the part has only the finished bodies of its active version, and the assembly does not store the others. `FILE_FORMAT.md` does not mention `configuration`.
- **Effect:** The shape is in no file. A program that follows `FILE_FORMAT.md` shows the active version in its place, without a word.
- **Way around:** Export the assembly as STEP.
- **Change:** Store the body of such a component in the assembly like one that the assembly made, as in 1. The first one has a `file`, and others of the same version have `copyOf`. Do this also when the assembly has no features of its own. Describe `configuration` in `FILE_FORMAT.md`.
- **Where:** `IsAsPlaced` and `BodiesToKeep` in `core/document/src/shown_bodies.cpp`, on the branch with the changes 1 to 6.
- **How it was found:** By reading the code of both programs. No such file was tried yet.

## 8. Instructions in Spark Vault

- **Now:** Spark Vault stores `.winst` files, but it knows only the links in the files of Spark3D. It does not say which instruction belongs to which assembly.
- **Effect:** Someone who changes an assembly does not see in the vault that an instruction was made from it. A link can break when the vault renames or moves one of the two files.
- **Change:** Read `model.source` from the project in the `.winst` file. List the instruction with its assembly, and correct the path after a rename or a move.
- **Where:** The part of `services/pdm` that finds the links of a file. The format and the rules for a vault are in `model_link.md`.
- **Found:** By the question of the owner whether instructions can be stored in the vault and linked to the assembly.
- **Until then:** Author follows the link by itself as long as both files keep their places, and the user can choose the file again after that.
- **State:** Built on the branch `claude/spark-vault-instructions` of Spark3D, and not released yet. This comes from the Spark3D project, and was not checked in its code.

## 9. Names of mirrored and repeated parts in STEP files

- **Now:** The STEP export calls a mirrored part after the feature, such as "Mirror1", and all copies of a pattern after the pattern.
- **Effect:** Whoever gets the file cannot see which part it is. In an instruction, the operator reads "Mirror3".
- **Change:** Give copies the name of their part, with a number or "(mirrored)". Do the same with the `name` of these bodies in `shapes.json`.
- **Way around:** Spark Assembler looks for the part with the same shape, and takes its name. That fails when two different parts have the same shape. The author can also rename parts.
- **Found:** By the operator test of 2026-12-31, faults 114 and 135.
- **State:** Built in Spark3D, and not released yet. A copy of "Coupler:1" is called "Coupler:2", or the next free number, in STEP, 3MF and `shapes.json`. Spark Assembler uses these names, and steps keep parts that got a new name. Tested with files that Spark3D exported before and after this change, in `tests/files/copy_names`.

## 10. The name Spark Assembler in Spark Vault

- **Now:** Spark Vault looks for the programs `InstructorAuthor` and `InstructorOperator`, and calls them Instructor.
- **Effect:** An installed Spark Assembler is found, because its installer also writes the old names to the registry. The programs from the ZIP file are not found, because their files have the new names. The vault shows a name that users no longer see anywhere else.
- **Change:** Look for `SparkAssemblerAuthor` and `SparkAssemblerOperator` first, and then for the old names. Show "Spark Assembler". Use the new name in the buttons, the manual and the texts of the installer too.
- **What stays:** The old names go on working, so that the vault still finds Trial 11 and older. `names.md` lists where else the old name stays, such as `format` in the files.
- **Where:** `FileNamesOf` in `ui/vault_app/src/programs.cpp`.
- **Found:** When Instructor was renamed to Spark Assembler.
- **Way around:** Install Spark Assembler with its installer.
- **State:** Written on the branch `claude/spark-designer` of Spark3D, and not tested or released yet. The vault looks for new names first and then for the old ones, but the branch still has to take over the names above. Programs from the ZIP file have to be chosen once by hand in the vault. This comes from the Spark3D project, and was not checked in its code.

## Not a change, but needed

- **Same version on both sides:** Spark3D v0.8.0-review.12 cannot open files that review.13 saved. Computers that use both programs need review.13 or newer.
