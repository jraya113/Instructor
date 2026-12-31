# Files that Spark3D saved itself, for the tests

They are unchanged, and everything in them was made up for these tests. Spark3D wrote them before v0.8.0-review.14.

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
