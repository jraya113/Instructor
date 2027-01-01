# Browser viewer

A small viewer that shows a work instruction in a web browser, so that nothing has to be installed on the device. This is the design. Steps, texts, media, the turning 3D model and sharing on the network work. What is still open is under [Order of work](#order-of-work).

Author stays the program that writes instructions, and Operator the app for tablets. The browser viewer only shows, and can send notes to the author.

## What it has to do

- Show the steps with their text, tools, fasteners, notes, pictures, video, audio and the 3D model.
- Run on the shop network most of the time, and sometimes without any network. Windows and Android tablets need that from the first version on. iPads can wait.
- Work with touch on tablets, and with mouse and keyboard on a TV screen.

## How it works

1. **Publish in browser form** in Author writes a folder: a page, the steps, the 3D model as light meshes, and the media files.
2. The same folder is used in every way below. The page never loads anything from the internet.
3. For Android tablets, Author can also write **one file** with the same content.

`instruction.js` has the steps as in a [project file](project_file.md), `stations` when the work is divided, `phases` when the steps are grouped, and `look` when the author chose colors, a font or a text size (see [Colors and fonts](look.md)).

| Entry | What it is |
| --- | --- |
| `index.html` | The page. This is the file to open |
| `viewer.js`, `viewer.css` | The viewer itself, the same for every instruction |
| `instruction.js` | The steps, with a format version |
| `model.js` | The parts with their meshes, names and colors, see [The model file](#the-model-file) |
| `media/` | Pictures, videos and sounds |
| `drawings/` | A picture of each page of the drawings. Of drawings with more than 30 pages, only those that a step begins with |
| `views/` | One picture of the 3D view for each step |

The data are in `.js` files and not in `.json` and `.glb` files for one reason: a page that was opened from a disk may not read other files, but it may load scripts, pictures and videos. For the same reason the viewer is one ordinary script and not a JavaScript module.

## With and without a network

| Where | How it gets there | Limits |
| --- | --- | --- |
| Any device on the shop network | The browser opens an address, for example from a QR code. Author's computer or any other computer shares the folders | That computer must be on |
| Windows or Linux computer without a network, also one that is connected to a TV | Copy the folder, for example with a USB stick, and open `index.html` | None known |
| Windows or Linux tablet without a network | The same, or the Operator app | None known |
| Android tablet without a network | Copy one file with everything in it, and open it in the browser | To be tested first. Android can keep a page from the files beside it, so the folder may not work. Long videos make the one file very large |
| iPad or iPhone without a network (later) | Its Files app shows only a preview of a page, without scripts. So the page has to be stored by the browser while there is a network | Needs a secure address, see below |
| The browser built into a TV, without a network | Not planned. Connect a small computer to the TV | |

**Storing a page for later:** Browsers can keep a page and start it without a network (a "service worker"). They allow this only for `https` addresses with a certificate that the device trusts, and not for a plain `http` address on a shop network. So this needs a certificate from the company, or one that is installed on each device. It is an addition for iPads and not part of the first version.

"Without internet" is not "without a network". If only the internet is missing, the first row works as it is. A small computer with its own Wi-Fi router is such a network.

## Controls

| Action | Touch | Mouse | Keyboard, and TV remotes that act as one |
| --- | --- | --- | --- |
| Next and previous step | Large buttons, swipe on the text | Buttons | Right and Left, Page Down and Page Up |
| Turn the model | One finger | Left button | `R`, then the arrow keys, `Esc` to end |
| Move the model | Two fingers | Right button | Shift and arrow keys |
| Zoom | Pinch | Wheel | `+` and `-` |
| Whole model | Button, double tap | Button, double click | `Home` |
| Play the step, or a clip | Button | Button | Space |
| Confirm a check | Tap | Click | `Tab`, `Enter` |
| Full screen | Button | Button | `F` |

- Touch and mouse are always both on, because some screens have both.
- All controls can be reached with the keyboard, and the chosen one has a clear border.
- A layout for TVs has larger text that can be read from a distance. It is chosen by a button, since a page cannot reliably tell that it is on a TV.

## 3D

**three.js draws the model.** It is small, draws with WebGL, and can hide, color and move each part, which the steps need.

| Choice | License | Why not |
| --- | --- | --- |
| **three.js** | MIT | Chosen |
| VTK.js | BSD-3-Clause | Made for scientific data, and larger. It shares no code with the VTK in our apps |
| Babylon.js | Apache-2.0 | Good, but a complete game engine with much that is not needed |
| `<model-viewer>` | Apache-2.0 | Shows a model as a whole. Steps need each part |
| Operator, compiled for browsers | Our libraries | A very large download, and it does not start from a disk |

**Without 3D:** Author also makes a picture of each step. The viewer shows it when a device has no WebGL 2 or runs out of memory. TV browsers are the reason: the makers name their browser versions, but there are reports of newer sets where 3D fails.

### Large models

1. Author makes the meshes from the exact shapes, coarser than for its own screen. The deviation follows the size of the part.
2. A part that is there many times, like a screw, is stored once.
3. When the model is still over its limit, each part gets fewer triangles by the same share, with the code of Spark3D that does this for meshes.
4. The meshes are compressed with zlib. Browsers can unpack that by themselves.

The limit is 1 million triangles. A "light" version for TVs and older tablets, with 300,000, is planned. Both numbers are estimates. They have to be measured on real devices before they are final. Author says when it simplified the model.

### The model file

`model.js` sets `instructionModel`, which is `null` when there is no model:

| Entry | What it is |
| --- | --- |
| `version` | 1, or 2 when a part changes its shape, or 3 when a step hides parts or makes them see-through |
| `data` | All meshes, compressed with zlib, as base64 |
| `meshes` | For each mesh `start`, its first byte in the unpacked data, and the numbers of `points`, `triangles` and `edges`. `isOpen` is there when the surface ends somewhere, as that of a thin sheet does |
| `parts` | For each part its `name`, `color`, number of its `mesh`, `place` and `unit`, the `side` that it arrives from, and `from`, the first step that has it (counted from 0) |
| `arrivals` | For each step, the numbers of the parts that it adds |
| `hidden`, `seeThrough` | Only in version 3. For each step, the numbers of the parts that it hides, and of those that it makes see-through |
| `legs` | Only when a part changes its shape. For each step, how many movements it has, one after the other. The first is the arrival, when the step adds parts |

A mesh has its points, then its normals, then the corners of its triangles, and then the two ends of each edge. A point is four 16-bit numbers without sign, of which the last is not used. Times `unit`, plus `place`, they are millimeters. A normal is four 8-bit numbers with sign. Corners and ends are numbers of points. They have 16 bits, or 32 when there are more than 65,535 points. The lowest byte comes first. glTF would need more code on both sides, and nothing else reads this file.

A part that changes its shape has a `bend`. Its mesh follows a line, see [flexible_parts.md](flexible_parts.md). Author works out the line for 30 moments of each movement, and `bending.js` moves the points of the mesh along:

| Value | What it is |
| --- | --- |
| `line` | How many points the line has |
| `floor` | The height of the lowest side of the part above the line. That side stays when the part is squeezed |
| `rest` | The first byte of the line in the shape of the model |
| `along` | The first byte of a 16-bit number for each point of the mesh. It says where the point is along the line, from 0 to 65535 |
| `steps` | For each step `null`, when the part is as in the model, or `start`, the first byte of its lines, and `heights`, one for each of these lines, compared with the model. `widths` is the same for how wide the part is, and only there when it is not 1 all the time |
| `neck` | Only for a plug: where its neck begins and ends along the line, from 0 to 1, and its diameter. The viewer works out how wide the plug is while it arrives |
| `radii` | Only for a plug: how far it reaches away from each point of the line |
| `carries` | Only for a cable with connectors: for each part that goes with it, its number in `parts`, and the number of the point of the line that it follows |

A line has seven 32-bit floating-point numbers for each point: its place in millimeters, and its frame as a quaternion with `w` last. A step with one line does not change the shape.

The viewer draws dark lines along the edges, and around round faces, see [edges.md](edges.md). Pages from before Trial 10 have no `edges`, and older viewers leave them out.

**No CAD data leave Author:** the folder has meshes and names of parts, but no exact shapes and no features.

## Video and audio

Browsers do not play everything that Author imports. MP4 with H.264 and AAC works nearly everywhere, but MKV, AVI and WMV mostly do not. Until Author can convert videos in Phase 4, publishing says which clips a browser may not play. Pictures (PNG, JPEG) and sounds (WAV, MP3) work as they are.

Large videos are separate files, so the browser reads only the part that it plays. The server has to support that ("range requests").

## Drawings

Many browsers cannot show a PDF file inside a page, above all on Android. So Author draws the pages, and the browser gets pictures. A tap shows one large, and "Zoom" shows it in full size.

## Sharing only on the shop network

- **Off until someone turns it on**, and the window shows that it is on, with the address and the QR code.
- **Private addresses only:** the server listens on the network that the user picks, and refuses requests from outside of it. It opens nothing in the router, and uses no cloud service.
- **Windows firewall:** a rule for private networks only. Windows asks the user for it.
- **An access code** that is new each time. It is part of the address and of the QR code, so that scanning is enough.
- **Read only:** the server gives out only the instruction as it was when sharing began, has no list of files, and takes no uploads. The one exception is a note of an operator, when the author allows them, see [feedback.md](feedback.md). Taking pictures with the author's phone is a server of its own, see [camera.md](camera.md).
- **While the window is open:** closing it ends the sharing.
- **The page itself may not contact other addresses.** A content security policy in the page makes the browser enforce it.
- **What this does not do:** with a plain `http` address, someone on the same network who records its traffic can read the instructions and the code. Whoever needs more puts the folder on the company's own `https` server, which works without changes.

The server is `cpp-httplib` (MIT). Qt's own web server is not possible, because it is only available under the GPL or a commercial license.

## Parts of the program

| Part | What it does |
| --- | --- |
| `src/publish` | Project to folder. No Qt, like all of `src/` |
| `src/share` | The server. No Qt |
| `apps/browser` | The viewer in JavaScript, packed into one script with three.js |
| Author | "Publish" and "Share on the network" |

`cmake/BrowserViewer.cmake` downloads fixed versions of three.js and of the packer esbuild, checks them, and packs the viewer into `browser_viewer` in the build folder. Nobody needs Node.js to build the apps. The viewer is small enough for plain JavaScript, so there is no TypeScript.

## Order of work

1. A small test page on a real Android tablet: as one file and as a folder, with a picture, a video and 3D. `node apps/browser/device_test/make_device_test.mjs --check` writes both and tries them in Chrome. They work in Chrome and Edge on Windows, and wait for a real tablet. If neither works well, the Android app of Phase 9 has to come earlier, or the tablet needs a stored page like an iPad.
2. `src/publish` with steps and media, as a folder and as one file, and the viewer without 3D. Opens from a disk. **Done**
3. 3D: meshes, showing the parts of each step, arrival of parts, controls. **Done**, still to be tried on real devices.
4. Sharing on the network, with code and QR code. **Done**, still to be tried with real devices.
   The list of steps and the division between stations are there too. When the work is divided, the page asks for the place first, like Operator. **Done**
5. TV layout, light version, and tests on real devices.
6. Later: storing for use without a network on iPads.

## Tests

- GoogleTest for publishing, the triangle limits and the server: wrong code, addresses outside of the folder, requests from outside of the network, parts of a video.
- `tests/browser/viewer_check.mjs` uses the viewer in Chrome or Edge, from a disk, in both forms. It runs with the other tests when Node.js and one of these browsers are installed.
- `tests/browser/answers_check.mjs` answers checks that ask for a value, and `answers.test.mjs` judges the same examples as the tests of `src/checklists`.
- Planned: Playwright (Apache-2.0) for Firefox and WebKit, the browser of Apple.
- By hand on real devices: an iPad, an Android tablet and a TV.

To be tested early, because it could change the design: opening the folder on Android, 3D in TV browsers, and whether browsers ask for permission when a page from the shop network loads its own files.
