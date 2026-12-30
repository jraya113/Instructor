# Changes wanted in Spark3D

What Spark3D should change, so that it works better with Instructor. The owner decides when they are made. Nothing here has been changed in Spark3D.

Checked against Spark3D v0.8.0-review.13. Add an entry as soon as a gap is found, and say how it was found. When a change is in a release of Spark3D, write that release under "State".

"Needed" means that something is missing or wrong without the change. "Helpful" means that there is a way around it.

| # | Change | Importance | For phase | State |
| --- | --- | --- | --- | --- |
| 1 | Save finished shapes for what an assembly makes itself | Needed | 2 | Open |
| 2 | Save finished shapes of sheet metal that is unfolded | Helpful | 2 | Open |
| 3 | Room for instructions in the steps of a presentation | Needed | 6 | Open |
| 4 | Keep values that Spark3D does not know in a presentation | Needed | 6 | Open |
| 5 | Put the library of standard parts in a module of its own | Helpful | Any | Open |

## 1. Finished shapes in assemblies

- **Now:** Spark3D stores no finished bodies in an assembly, because the files of its parts have them. But patterns, mirrors and cuts that are made in the assembly itself are in no part.
- **Effect:** Instructor cannot show them. It says so, and asks for a STEP export.
- **Change:** Store the finished shape of each body that an assembly feature makes or changes, with a mark that tells which version of the parts it was made from.
- **Where:** `core/document/src/stored_bodies.cpp`, and "The finished bodies" in `core/package/FILE_FORMAT.md`.

## 2. Unfolded sheet metal

- **Now:** A part that was unfolded and not folded back is saved without finished bodies.
- **Effect:** Instructor cannot show it.
- **Way around:** Fold the part back before saving, or export STEP.
- **Change:** Store the finished bodies here too.
- **Where:** The same as for 1.

## 3. Instructions in presentation steps

- **Now:** A step of a presentation has a `title` and its `bodies`, and nothing else.
- **Effect:** Text, tools with torque, warnings, checks, pictures, video and audio cannot go to Spark3D. An export would lose them.
- **Change:** Add optional values to a step: `text`, `tools`, `notes` and `attachments`, with the same names and meaning as in Instructor's `project_file.md`, and a folder for the media. Showing them in Spark3D can come later.
- **To decide:** Whether this raises the version of the presentation. An older Spark3D would open the file, but lose the values when it saves.
- **Where:** `core/document/src/presentation_file.cpp`, `PresentationStep` in its header, and "Presentations" in `FILE_FORMAT.md`.

## 4. Unknown values in presentations

- **Now:** Spark3D reads the values it knows, and writes only those when it saves.
- **Effect:** Anything that Instructor adds is gone after someone saves the presentation in Spark3D. This also holds for values that come after change 3.
- **Change:** Keep unknown values of the file, its views and its steps, and write them back. `FILE_FORMAT.md` should ask this of every program.
- **Where:** `ViewsFrom`, `LoadPresentation` and `SavePresentation` in `core/document/src/presentation_file.cpp`.

## 5. Library of standard parts

- **Now:** The screws, nuts and bearings are in `core/generators`. One other file of that module, `rocket_shapes`, needs `core/rocketry`, which has code for OpenRocket files.
- **Effect:** Instructor copies a list of single files, and has a build file of its own for them. The list can go out of date.
- **Change:** Move the library to a module such as `core/standard_parts`, which needs only `core/kernel`. Or move `rocket_shapes` out of `core/generators`.

## Not a change, but needed

- **Same version on both sides:** Spark3D v0.8.0-review.12 cannot open files that review.13 saved. Computers that use both programs need review.13 or newer.
