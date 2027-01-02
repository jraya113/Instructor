# Spark Assembler: rules for every contributor, human or AI

Spark Assembler is a C++ application for writing step-by-step assembly work instructions (desktop "Author") and for viewing them on the shop floor (tablet "Operator"). It works with models and presentations made in Spark3D.

Users see the name Spark Assembler everywhere. Until Trial 11 it was Instructor, and that name stays in the code, in this repository, in the folder on the computer, and in files and settings that have to go on working. `docs/names.md` lists where and why. Do not rename those.

## Hard constraints

1. **Workspace.** All work happens in `C:\Instructor`. Other folders may be read where the work needs it, never changed.
2. **Spark3D is read-only.** `C:\SPARK3D` and the Spark3D repository and releases may be read and copied from. Never create, edit, move, delete, build or run git commands inside `C:\SPARK3D`. Nothing in this project may refer to a path inside it.
3. **Installs.** Programs installed on the computer are listed for the owner first. Open-source libraries that vcpkg fetches into the build folder need no extra approval, but must be in `docs/THIRD_PARTY.md`.
4. **Licensing.** Spark Assembler must stay usable as a closed-source product.
   - Allowed: MIT, BSD, Apache-2.0, Zlib and similar, and LGPL when linked dynamically.
   - Not allowed: GPL-only code, linked or copied. This includes Gmsh, SolveSpace, CGAL, libdxfrw, LibreDWG, x264 and x265.
   - Copy Spark3D code only from the modules that `docs/spark3d_review.md` lists as cleared. Spark3D as a whole is GPL-3.0, because other modules use GPL libraries.
   - Third-party code that is copied goes to `third_party/` with its license file.
5. **No rented computer time.** Never use GitHub-hosted runners and add no workflow that starts one. Builds and tests run on the project's own Windows computer, and Linux builds in WSL on it.
6. **Secrets and personal details.** This repository is public. No keys, passwords, names, e-mail addresses or home folder paths in files or commits. API keys belong in the credential store of the operating system.

## Stack

The same libraries and versions as Spark3D, pinned by the same vcpkg baseline `2b79905aad2ce7189465c685f90636347f3ba767`. See `docs/THIRD_PARTY.md`.

- C++20 without compiler extensions, CMake presets, Ninja, vcpkg manifest mode. MSVC on Windows, GCC and Clang on Linux.
- Open CASCADE for CAD, VTK with Open CASCADE's IVtk for the 3D view.
- Qt 6: Widgets for the desktop app, Quick for the tablet app.
- GoogleTest for tests.

## Platforms

- The desktop app and the tablet app both run on Windows 10/11 and on Linux (Ubuntu 22.04 or newer), x64.
- The tablet app comes to Android later, with lower priority. Build nothing for it yet, but do not rule it out: `apps/tablet` uses Qt Quick without Qt Widgets, and its features never depend on starting another program.

## Layout

| Path | Purpose |
| --- | --- |
| `src/core` | Project, steps, tools, pop-ups, media, undo and redo, saving |
| `src/spark` | Reads `.SPARK` files and exports presentations for Spark3D |
| `src/cad` | STEP, IGES and BREP import, assembly tree, fastener detection |
| `src/mesh` | STL, OBJ, glTF, 3MF and FBX import |
| `src/drawings` | DXF import for drawings |
| `src/motion` | From which side each part of a step comes, so that it does not move through others |
| `src/checklists` | Checklists for shifts and quality: judging answers, the gage list, records. See `docs/checklists.md` |
| `src/feedback` | Notes from operators to the author, and the answers. See `docs/feedback.md` |
| `src/flexible` | Parts that change their shape: cables, insulation, gaskets. See `docs/flexible_parts.md` |
| `src/tools` | Our own 3D models of hand tools, and their pictures. Never add models, names or logos of tool makers: Spark Assembler is to be sold. See `docs/tools.md` |
| `src/assistant` | Lets AI programs take models from CAD programs and draft the steps (MCP). See `docs/assistant.md` |
| `src/viewer` | 3D scene, explode, animation, cameras |
| `src/sequencing` | Step order: rules first, then optional AI |
| `src/media` | Import and export of pictures, video clips and audio, audio recording |
| `src/video` | Video export of the assembly animation |
| `src/voice` | Speech recognition and spoken commands |
| `src/publish`, `src/share` | Instructions for web browsers, and sharing them on the network |
| `apps/desktop`, `apps/tablet` | The two applications |
| `apps/shared` | What both need from Qt: playing, recording, spoken commands, pages of drawings, the user manual |
| `tests`, `samples`, `scripts`, `third_party`, `docs` | As named |

Libraries in `src/` must not include Qt headers, so both apps can share them. Parts that need Qt, such as the microphone and media playback, sit behind an interface in `src/` and are implemented in `apps/`.

## Code rules

- Warnings are errors: `/W4 /WX /permissive-` on MSVC, `-Wall -Wextra -Wpedantic -Werror` on GCC and Clang. Third-party headers are included as `SYSTEM`.
- Every feature and bug fix has a test.
- Aim for files under 500 lines and functions under 60 lines.
- Errors are returned with a message that a user can act on. Never swallow them.
- Commit after each working milestone, with a clear message.

## Changes for Spark3D

When something in Spark3D gets in the way of compatibility, add it to `docs/spark3d_changes.md` in the same commit. Do not change Spark3D. The owner makes those changes later.

## Build and test

**When to run it.** Full builds and test runs slow the work down, so the owner wants few of them:

- Build and test after a larger addition is finished, such as a whole feature of the roadmap, not after every small change. Run Windows and Linux then.
- Write the tests together with the code all the same, and read the changes through before the run.
- After a failure, fix everything that the run showed before running again.
- Commit code to `main` only after a run in which it passed. Changes to documents alone need no run.
- Other projects use the same computer. Ask before a long build or test run starts, and say when it has stopped.
- Never report something as tested before the run that covers it.

One script configures, builds and runs all tests:

- Windows: `powershell -ExecutionPolicy Bypass -File scripts\build_and_test.ps1`
- Linux: `scripts/build_and_test.sh`

While other work runs on the computer, use `-Jobs 4` on Windows. `-Tests WithoutWindows` leaves out the tests that open a window on the screen, and `-Tests OnlyWindows` makes up for them later.

Look at the exit code of the script, not at the last line of its output. The first build takes longer, because vcpkg builds the libraries. The programs are in `build/<preset>/bin`. Start one with `--self-test --picture=file.png samples/shaft_support.winst` to get a picture of its window.

**A package for other computers:** `scripts\pack_windows.ps1` makes a ZIP file and checks an unpacked copy. Then `scripts\make_installer.ps1 -Test` makes the installer from that ZIP file, and a second one named Spark Assembler Test, which it installs into `build\pack` and uninstalls again. An installed Spark Assembler is not touched. Every version gets both files, and the package for Linux Mint. Before the build, set the version in `CMakeLists.txt`, see `docs/versions.md`, and update the texts in `packaging/windows`. Publishing it needs the owner's approval each time.

**The package for Linux Mint:** `scripts/pack_linux.sh` makes it on any 64-bit Linux, with libraries of its own, and `scripts/test_linux_package.sh` tries it on fresh systems. See `docs/linux_package.md`. It comes from the same commit as the package for Windows.

`docs/camera.md` describes taking pictures and videos in Author, with a camera or a phone.

`docs/preview.md` describes the preview in Author, which starts the real Operator. Nothing in Operator may record or send anything when `shared::IsPreview()` is true.

`docs/model_link.md` describes the link from an instruction to its assembly. Spark Vault reads it too, so its format in the project file stays as it is.

`docs/undo.md` describes undo and redo in Author. Report each change of the project once, with `MainWindow::SetEdited(true)` or a signal `edited`, and it can be undone.

`docs/recovery.md` describes the copies of work that is not saved, which Author offers after a crash. It never saves into the file of the author by itself.

`docs/fixtures.md` describes assembly fixtures. Ask `core::AddsPart` whether a step adds a part, because no step adds a fixture.

`docs/step_sight.md` describes parts that one step hides or makes see-through. Whoever draws a step asks `core::SightIn`.

`docs/edges.md` describes the dark lines around shaded parts. A change of them goes into `src/viewer/src/part_lines.cpp` and `apps/browser/viewer/part_lines.js` in the same commit.

`scripts/make_icons.py` draws the logo and the icons in `packaging/icons`: Spark Assembler, Author, Operator and the picture in the installer. Change the script, not the files, and run it with `--all`. They follow the design of Spark Designer and Spark Vault. See `docs/logo.md`.

`docs/startup_screen.md` describes the picture that both programs show while they start. `scripts/make_startup_pictures.py` draws it. It never appears in tests, in the preview or over a question.

`docs/manual.md` describes the user manual that both apps show. A change of a screen changes `apps/shared/manual/manual.md` in the same commit.

`docs/look.md` says where colors and fonts come from. Screens take them from there and have none of their own.

`docs/architecture.md` explains how the parts fit together. `src/spark`, `src/cad`, `src/viewer`, `src/media`, `src/drawings`, `src/tools`, `src/assistant`, `src/motion`, `src/checklists`, `src/feedback`, `src/flexible`, `src/voice`, `src/publish`, `src/share` and `src/core` exist, and `apps/browser` has the viewer for web browsers. The other folders of the layout come with later phases.

## Status

Phases 1 and 3 are done. Phase 2 is done except for Inventor assemblies, which need a real assembly with its parts to test with. Phase 2b publishes steps, media and the 3D model for browsers and shares them on the network. Open there: the layout for TVs, the light version and tests on real devices. Phase 3b is done: tools beside the instruction, a library of hand tools, and tools on the screw in 3D. Work for several people, parts that bend and checklists are in both apps. See `docs/roadmap.md`.

The next version is 2027.1.1, the first one with the name Spark Assembler and with this kind of number. It is also the first one with a package for Linux Mint, which was tested on Linux Mint 21.3, 22.3 and 27 in containers, and by nobody on a real computer yet. Trial 11 for Windows is on GitHub, made from commit `c5afe6b`. It adds a copy for recovery in Author, measured values and **Finish unit** in the browser, and reorganized code: the rules for moving through the steps are in `core::Progress` and `progress.js`, which share their examples in `tests/files/progress.json`, and the main window of Author is split into smaller parts. All tests passed on Windows, except those that open windows and those for voice and sound, which were not run. The installer test passed. The complete branch passed its tests on Linux before the merge. Nobody has looked at Trial 11 on a real screen yet. Trial 10 was looked at there: the main windows, the manual and the installer. Nobody has looked at renaming a part, the finished PDF, the browser page with edges, the messages about a changed assembly and the fixtures yet. Trial 9 (commit `4df74ff`) was packed but never published.

Trial 8 for Windows is on GitHub, made from commit `bcebb7b`. It adds the preview in Author and the link from an instruction to its assembly. All tests passed on Linux, and on Windows all without windows, except those for voice and sound. The preview still has to be looked at on a real screen. It still has the faults that a test of Trial 6 on a real screen found.

Trial 7 for Windows is on GitHub, made from commit `db6e668`. It adds the user manual and assembly fixtures. All tests without windows passed on Windows and Linux, except those for voice and sound on Windows. The new windows still have to be looked at on a real screen. Trial 6 was made from commit `131ee4c` and has the connection for AI programs. Trial 5 was made from commit `7399abb`. Trial 4 was never published. Trial 5 corrects these faults of Trial 3: videos did not start in Operator, drawings always opened on their first page, dragging a point of a cable also turned the view, the note for the next shift was hidden above its list, the first page of a PDF showed a pale shape, flat faces of mesh files such as STL and 3MF looked round, and check boxes in Author looked ticked on a dark Windows. New in it are cables that are drawn in Author, plugs, parts that stretch, connectors that follow the end of their cable, and the choice of colors and fonts.

Spark Assembler reads the files that Spark3D saves since v0.8.0-review.14: parts in several versions, shapes that an assembly makes itself, unfolded sheet metal, instructions with media, and texts of DXF drawings. This is new in Trial 6. Spark3D v0.8.0-review.14 is the first version that saves them.

Both apps have an About window with the version, the open source software of `docs/THIRD_PARTY.md` and the license texts of the package. In Author it is in the menu Help, in Operator on the start screen and under Display. This is also new in Trial 6.

All of this was tested on Windows and Linux. A person still has to try the microphone.
