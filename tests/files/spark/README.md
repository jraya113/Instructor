# Files that Spark3D saved itself, for the tests

They are unchanged, and everything in them was made up for these tests. Spark3D wrote the ones in this folder before v0.8.0-review.14.

| File | What is in it |
| --- | --- |
| `Cover.SPARK` | A plate 10 mm thick in two versions: "Size 1" with a hole of 6 mm, which is the active one, and "Without hole" |
| `Two versions.SPARK` | An assembly with the cover in both versions, a copy of the cover, and a presentation of the assembly |
| `Presentation.SPARK` | A presentation of `Two versions.SPARK` in a file of its own |

## The folder `examples`

They come from the branch `claude/instructor-examples` of Spark3D, commit `007a5208`. A program made them there with Spark3D's own code, and the pictures, sound, video and drawing in them were made for this too. The `.expected.json` files are from there as well. They say what a program should show: the volume of each body in mm³, the corners of the box around it in mm, and the axes of its holes and screws.

| File | What is in it |
| --- | --- |
| `cover_instructions.SPARK` | A presentation of `cover_assembly.SPARK` with three steps: texts, fasteners, tools, notes, pictures, a video, a sound and a drawing |
| `cover_assembly.SPARK` | A housing, a gasket, a cover and four standard screws |
| `assembly_features.SPARK` | An assembly that makes shapes itself: cuts, patterns, a mirrored part, two joined parts, and a bracket that is folded and unfolded |
| The others | The parts of both assemblies |

## The folder `review14`

The finished program v0.8.0-review.14 opened copies of the files above, changed them and saved them. `expected.json` has what it then said about each body: the volume in cubic mm and the box around it in mm.

| File | What was changed |
| --- | --- |
| `post.SPARK` | 45 mm high instead of 30 mm |
| `assembly_features.SPARK` | A larger hole, 3 instead of 4 columns in a pattern, 8 instead of 6 screws in a circle. Its posts are the changed ones |
| `bracket_unfolded.SPARK` | 55 mm wide instead of 40 mm |
| `Cover.SPARK` | "Without hole" is its active version |
| `Two versions.SPARK` | Saved again after the cover |
| `new_base.SPARK` | The base with 210 mm instead of 200 mm, as a new file |
| `new_base.dxf` | A drawing that it made of the new base |
| `base.SPARK`, `bracket_folded.SPARK` | Nothing. The assembly needs them |
