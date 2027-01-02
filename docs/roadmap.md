# Roadmap

Each phase ends with a working version, passing tests and a commit.

| | Windows | Linux | Android |
| --- | --- | --- | --- |
| Desktop app | Yes | Yes | No |
| Tablet app | Yes | Yes | Later, in Phase 9 |
| Browser viewer, from Phase 2b | Yes | Yes | Yes |

## Phase 1: foundation

1. Folder, rules and repository. **Done**
2. Review of Spark3D. **Done**
3. Check of the build tools, then a report to the owner. **Done**
4. Build of both apps, empty, with one local script that builds and tests. No hosted CI. **Done**
5. Desktop: open STEP, IGES, BREP and `.SPARK` files (see [Import formats](#import-formats)), assembly tree, 3D view, select and hide parts, explode slider. **Done**
6. Tablet: open the same model, Next and Previous buttons, in the style of Spark3D's tablet mode (see `tablet_design.md`). **Done**
7. Save and load projects (`.winst`) with steps, tool pop-ups and instruction pop-ups. Simple step editor. **Done**
   - The project file has a place for pictures, video and audio from the start, so that later phases do not change the format.
8. Tests for the project file, for import with every file ending of Phase 1, and for `.SPARK` files, and a sample assembly. **Done**
9. `architecture.md` and an updated roadmap. **Done**

## Phase 2: steps, pictures and playback

Done means that all tests pass on Windows and Linux.

- Fasteners with quantity, size and torque. **Done**
- Animated steps. **Done**
- **Finished pop-ups:** pictures of tools, and checks that the operator ticks before going on. **Done**
- **Pictures:** import into a step, and export of the 3D view. **Done**
- **Export of a whole step** as a picture. **Done**
- **Video clips:** import into a step, play, and export again. **Done**
- **Audio:** play, import, and export as WAV. **Done**
- **Taking pictures and videos** in Author, with the camera of the computer or with a phone, see `camera.md`. Written, still to be tried with a real camera, an iPhone and an Android phone.
- **Recording** with the microphone. Written, but only a person with a microphone can check it.
- **Mesh files:** STL, 3MF, OBJ, PLY and glTF. **Done**
- **Alibre** parts and assemblies, and **Inventor** parts. **Done** with test files, still to be tried with real models.
- Inventor assemblies, which open through STEP for now. Reading them directly needs a real assembly with its parts to test with.
- **FBX files. Done** with files that the tests make, still to be tried with real models.
- **Files from Spark Vault and shared folders. Done**
  - The vault's copies that are not checked out are read-only. Author marks such a file as read-only, offers only "Save as", and suggests a folder outside of the vault's copies.
  - An instruction names the assembly that it was made from, and Author says when that has changed. **Built**, and tried with copies of a real Spark3D assembly on Windows. To be tried with a real vault. The vault's side is a change of Spark Vault. See `model_link.md`.
  - On Linux, saving does not replace a read-only file either.
  - Author notices when the file on the disk has changed since it was opened, and asks before it saves over it.
  - After a crash or a power cut, Author offers a copy of the work that was not saved. **Built**, to be tried on a real screen. See `recovery.md`.

## Phase 2b: browser viewer

Publishing, 3D in the browser and sharing on the network are done. The layout for TVs, the light version and tests on real devices are open.

Shows instructions in a web browser on many kinds of devices, see `browser_viewer.md`. It comes right after Phase 2.

- **Publish:** Author writes a folder with the steps, pictures, videos, sounds and a light 3D model.
- **On the shop network:** Author shares the folder, and a device opens it with an address or a QR code.
- **Without a network:** the same folder opens from the disk on Windows and Linux, also on tablets. Android tablets get one file with everything in it, which has to be tested first. iPads come later.
- **Controls** for touch, for mouse and keyboard, and a layout for TV screens.

## Phase 3: voice, drawings and PDF

- **Spoken commands** in both apps, without internet: move between steps, control the view, add a step, add a tool or warning, and dictate instruction text. English first. See `voice.md`. **Done**, still to be tried with a real microphone.
- PDF, DXF, SVG and picture drawings beside the model, linked to steps. **Done.**
- PDF export of the work instruction. **Done**

## Phase 3b: accurate tools

The owner asked for this after trying Trial 2.

- **Tools beside the instruction** in Operator, without switching. **Done**
- **Built-in tools:** 3D models of common hand tools, all designed by us, because Spark Assembler is to be sold later. See `tools.md`. **Done** for 10 kinds in metric and inch sizes, with pictures that Author adds to a step. Open: pliers, and the tips that `tools.md` lists to check.
- **Own tools:** a user can add a model (STEP) or photo of a tool once, for all instructions. It stays with that user and is never part of Spark Assembler.
- **How parts move:** a part comes from a side where nothing is in its way, and the author can choose another side. **Done.** Open: ways with an angle or more than one move.
- **In 3D:** a step shows its keys, bits, wrenches and sockets on the screw or nut. **Done** in Author and Operator, for parts whose hexagon has the size of the tool. Open: other kinds of recesses, a ratchet on its socket, and the browser viewer.
- **Assembly fixtures:** the author marks parts and assemblies that hold the product. They stay in one piece and are in no step. See `fixtures.md`. **Built**, to be tried with a real model. Open: taking a fixture away after a step.
- **List of steps:** Operator shows all steps at the left. Author moves a step by dragging. **Done.**
- **Feedback:** operators send notes from a step to the author, with a marked picture of the screen, and see the answer. See `feedback.md`. **Built**, to be tried on a real tablet. Browsers can send notes too, when the author allows it, and show the answers to their own.
- **Phases:** names that group the steps, in Author, Operator, the browser viewer and the PDF. **Done**
- **Dividing the work:** steps belong to work stations and to places there, and several people work at the same time. **Done** without a network, in Author and Operator. The browser viewer has it too. Open: the PDF does not show it yet. Later, tablets tell each other which steps of a unit are finished.

## Phase 4: video export

- The assembly animation as MP4, with recorded audio.
- Export of audio as MP3.

## Phase 5: rule-based step order

- Order from collision checks and removal directions, with rules for the base part and for fasteners.

## Phase 6: exchange with Spark3D

- Export of steps as a Spark3D presentation, with tests in both directions.

## Phase 7: AI help

- AI that ranks the order and drafts instruction text, with a local or cloud model. The engineer always reviews the result.

## Phase 8: installers and tablet polish

- Packages for other kinds of Linux, tests on real tablets. The package for Linux Mint is done, see `linux_package.md`. Each download says in its name, in its label on GitHub and in its description which systems it is for, and so does the installer. For Linux this names each system that the package was tested on, such as `linux-mint` or `fedora`. Which packages are made is decided then. None may bring an encoder for H.264, see `THIRD_PARTY.md`. The Windows installer is done: `packaging/windows/setup.nsi`, made and tested by `scripts/make_installer.ps1`.
- So that Spark Vault finds the app: on Windows the installer writes (done) `HKCU\Software\Classes\Applications\SparkAssemblerAuthor.exe\shell\open\command`, like Spark3D's setup does for its own program. On Linux `SparkAssemblerAuthor` is on the `PATH` (done). Versions of Spark Vault from before the new name look for `InstructorAuthor`, so the installer also writes that key, see `names.md`. The package for Linux Mint has a link with that name.

## Phase 9: Android

- Operator for Android tablets and phones, with a layout of its own for small screens. It has a lower priority than Windows and Linux, and nothing is built for it before.
- Spark3D already runs on Android with the same main libraries, so its build setup is the starting point.
- What keeps this possible until then: the tablet app uses Qt Quick only, `src/` has no Qt, files are opened through an interface, and no feature of the tablet app depends on starting another program.

## Import formats

Capital and small letters in a file ending are the same, so `.STP` works like `.stp`.

| Format | File endings | What is kept | Phase |
| --- | --- | --- | --- |
| STEP | `.step`, `.stp` | Assembly structure, part names, colors | 1 |
| IGES | `.iges`, `.igs` | Shapes, and names and colors where the file has them | 1 |
| BREP | `.brep`, `.brp` | Shapes | 1 |
| Spark3D | `.SPARK` and its older endings | Assembly structure, names, colors, standard parts, presentation steps | 1 |
| Alibre Design | `.AD_PRT`, `.AD_ASM` | Shapes, structure, names (see `cad_formats.md`) | 2, through STEP in 1 |
| Autodesk Inventor | `.ipt` | Shapes, names, colors. Assemblies (`.iam`) through STEP | 2, through STEP in 1 |
| Other CAD programs | See `cad_formats.md` | Shapes | Later, through STEP in 1 |
| Meshes | `.stl`, `.3mf`, `.obj`, `.ply`, `.gltf`, `.glb`, `.fbx` | Shapes and names. STL, OBJ and PLY do not say their unit and are read as millimeters | 2 |
| FBX | `.fbx` | Shape | 2 |
| Pictures | `.png`, `.jpg`, `.jpeg` | | 2 |
| Video clips | `.mp4`, `.mov`, `.mkv`, `.webm`, `.avi`, `.wmv` | The file as it is | 2 |
| Sounds | `.wav`, `.mp3`, `.m4a`, `.aac`, `.flac`, `.ogg` | The file as it is | 2 |
| Drawings | `.pdf`, `.dxf`, `.svg` | | 3 |

## How it is tested

| Where | What |
| --- | --- |
| The project's Windows computer | Every build and all tests |
| Ubuntu 24.04 in WSL on it | Linux build and tests |
| Ubuntu 22.04 in WSL on it | The oldest Linux that is supported, before each release |
| A real tablet | Touch, before each release |
