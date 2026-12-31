# Review of Spark3D

What Instructor can take over from Spark3D, and what "compatible" means. The review was done by reading only.

- **Reviewed:** the source of Spark3D v0.8.0-review.13, commit `6d7c7e4ba8dc694831b311c62bae572de4038566`.
- **Not used as a base:** the working copy in the local Spark3D folder. It is much older (about version 0.7.5) and does not have the `.SPARK` file format.

## License

Spark3D is published under GPL-3.0-only. Its notices name Gmsh, SolveSpace (libslvs) and CGAL as the reason. Some of its rocket code is also a rewrite of OpenRocket, which is GPL.

The owner has confirmed that the code in Spark3D is either their own or open source, and may be used here. That covers the owner's own code. It cannot change the license of GPL code by others, so Instructor takes only modules that are free of it.

A module is cleared when it includes no headers of a GPL library, its build file links none, it depends only on cleared modules, and its files carry no copyright notice of others.

| Spark3D module | What it does | Third-party libraries | Result |
| --- | --- | --- | --- |
| `core/package` | Reads and writes `.SPARK` files | zlib, nlohmann-json | Cleared |
| `core/kernel` | Geometry operations | Open CASCADE | Cleared |
| `core/io` | STEP, IGES, BREP, STL, OBJ, PLY, glTF, 3MF, DXF, SVG, PDF line art, AVI | Open CASCADE, lib3mf, libharu | Cleared |
| `core/assembly` | Parts lists, constraints, clearance checks | Open CASCADE | Cleared |
| `core/drawing` | Drawing sheets, used by the assembly manual | Open CASCADE | Cleared |
| `core/process` | Starts other programs | None | Cleared |
| `core/presentation` | Work instructions, step order, parts lists, assembly manual | Open CASCADE, libharu, nlohmann-json | Cleared |
| `services/voice` | Microphone sound to phrases, phrases to text, text to commands | whisper.cpp, nlohmann-json | Cleared |
| `services/mcp` | Connection for AI programs | nlohmann-json, and `core/document`, which is not cleared | Not copied. `src/assistant` follows its design with code of its own |
| `core/document` | The full parametric model | Depends on `core/scan` (CGAL) and `core/rocketry` (OpenRocket) | **Do not copy** |
| `core/generators`, library of standard parts | Screws, nuts, bearings and others from tables | `core/kernel` only | Cleared. `scripts/update_spark3d.ps1` lists the files |
| `core/generators`, the rest | Gears, frames, rockets | One file depends on `core/rocketry` | **Do not copy** |
| `core/sketch` | Sketches | SolveSpace | **Do not copy** |
| `core/meshing` | Meshes for simulation | Gmsh | **Do not copy** |

Any other module has to be checked the same way before code is copied from it.

## Components

| Component | Version | License | Usefulness | Recommendation |
| --- | --- | --- | --- | --- |
| Open CASCADE | 8.0.1 | LGPL-2.1 with exception | CAD import, geometry, collision checks | Use |
| VTK | 9.3.0 (ParaView 5.12.1) | BSD-3-Clause | 3D view on desktop and tablet | Use instead of Open CASCADE's own viewer |
| Qt Base, Declarative, SVG | 6.12.0 | LGPL-3.0 | Both user interfaces, pictures, SVG | Use, linked dynamically |
| Qt Multimedia | 6.12.0 | LGPL-3.0 | Microphone, playing audio and video | Use, linked dynamically |
| whisper.cpp | 1.8.6 | MIT | Speech recognition without internet | Use |
| lib3mf | 2.5.0 | BSD-2-Clause | 3MF import | Use |
| libharu | 2.4.6 | Zlib | PDF export | Use |
| nlohmann-json | 3.12.0 | MIT | Project files | Use |
| zlib | 1.4 | Zlib | Packed project files | Use |
| QtKeychain | 0.18.0 | BSD-3-Clause | Stores AI keys safely | Use |
| GoogleTest | 1.18.0 | BSD-3-Clause | Tests | Use |
| Gmsh, libslvs, CGAL, libdxfrw, LibreDWG | - | GPL | Not needed | Do not use |

The versions are those of the vcpkg baseline that Spark3D pins. Instructor pins the same one.

## Presentation tools worth reusing

- `AutoSequenceParts` and `CheckInsertionSweep` find an order in which parts can be taken out without running into each other. This is the start of the rule-based planner.
- `PlanSteps` proposes manual steps: equal parts go on together, and screws come after what they hold.
- `DrawManual` draws the assembly manual as pages, with a picture for each step.
- `GenerateMbom` and `GenerateBop` make the parts list and the process list.
- The data types already have tools, torque, consumables and callouts for each step.
- `AviWriter` saves a video without any video library.

## Voice control

`services/voice` turns microphone sound into phrases, sends them to whisper.cpp, and reads commands from the text with fixed rules. The sound handling and recognition can be reused as they are. The commands are about CAD, such as "extrude ten millimeters", so Instructor needs a command list of its own, such as "next step" or "add a warning". Recognition uses the Whisper model `small.en` (English only, 190 MB, MIT).

## What "compatible" means

The file format is described in Spark3D's `core/package/FILE_FORMAT.md`. A `.SPARK` file is a ZIP file with a manifest and checksums.

**Instructor will**

- open `.SPARK` parts, assemblies and presentations, and the older endings,
- keep the names of the bodies, so that steps still fit after the model changes,
- export its steps as a Spark3D presentation that Spark3D opens,
- never overwrite a Spark3D model.

**Limits**

- Files keep finished 3D shapes beside the design history. Instructor shows the shapes and cannot rebuild a model from its history, because that needs `core/document`. When shapes are missing, the user saves the file again in Spark3D.
- An assembly has no shapes of its own. They come from the files of its parts.
- A Spark3D presentation step holds only a title and its bodies, and Spark3D drops anything else when it saves. Tools, torque, text, pictures, video and audio therefore stay in Instructor's `.winst` file.
- Spark3D versions before review.13 cannot open the files that review.13 saves.

## Missing in Spark3D

See `THIRD_PARTY.md`. None of these has to be added to Spark3D for the two apps to stay compatible.
