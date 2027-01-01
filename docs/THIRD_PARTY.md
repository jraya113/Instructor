# Third-party software

Every library, tool and model that Spark Assembler uses or plans to use. Update this file in the same commit that adds one. Both apps show the two tables of what is used in their About window. So the first four columns are for the user, and a library that is only planned is not in the tables.

Versions come from the vcpkg baseline `2b79905aad2ce7189465c685f90636347f3ba767`, the one that Spark3D pins.

## The same as in Spark3D

| Software | Version | License | Used for | From phase |
| --- | --- | --- | --- | --- |
| Open CASCADE | 8.0.1 | LGPL-2.1 with exception | CAD import, geometry | 1 |
| VTK | 9.3.0 (ParaView 5.12.1) | BSD-3-Clause | 3D view | 1 |
| Qt Base, Declarative, SVG | 6.12.0 | LGPL-3.0 | User interfaces, pictures, SVG | 1 |
| nlohmann-json | 3.12.0 | MIT | Project files | 1 |
| zlib | 1.4 | Zlib | Packed project files | 1 |
| lib3mf | 2.5.0 | BSD-2-Clause | 3MF import | 1 |
| libharu | 2.4.6 | Zlib | PDF export | 1 (needed by the copied `io` module) |
| GoogleTest | 1.18.0 | BSD-3-Clause | Tests only | 1 |
| Qt Multimedia | 6.12.0 | LGPL-3.0 | Microphone, camera, playing audio and video | 2 |
| whisper.cpp, with ggml 1.0.0 | 1.8.6 | MIT | Speech recognition | 3 |
| Whisper model `small.en` | small.en-q5_1 | MIT | Speech recognition, English | 3 |
| cadmpeg, run as a separate program | 0.7.15 | Apache-2.0 | Reads files of Alibre and Inventor | 2 |

The modules `package`, `kernel`, `io`, `process`, `assembly` and `voice` of Spark3D itself, and the library of standard parts from `generators`, are copied into `third_party/spark3d`. The owner of this project also owns them. `COMMIT` there says which version.

## Not in Spark3D

| Software | Version | License | Used for | Needed in Spark3D? |
| --- | --- | --- | --- | --- |
| Signalsmith Stretch | 1.1.0 | MIT | Part of Qt Multimedia's FFmpeg support | Comes with Qt Multimedia |
| FFmpeg, without its GPL parts | 9.1 | LGPL-2.1 or later | MP4 export, reading imported video and audio, audio export | Only for MP4 there |
| OpenH264 | 2.7.0 | BSD-2-Clause | H.264 pictures in videos taken with the camera, on Linux. Windows has an encoder of its own | Only for MP4 there |
| LAME (`mp3lame`) | 3.100 | LGPL-2.0 | MP3 export | No |
| Assimp | 6.0.6 | BSD-3-Clause and similar | FBX import | Only for FBX there |
| cpp-httplib | 0.69.0 | MIT | Sharing on the shop network, connection for AI programs | No |
| QR Code generator by Nayuki | 1.8.0 | MIT | QR code of the shared address | No |
| three.js | 0.188.0 | MIT | 3D in the browser viewer. Its license text is inside the packed viewer | No |
| esbuild | 0.28.2 | MIT | Packs the browser viewer. Build only | No |
| NSIS | 3.13 | Zlib, its LZMA compression CPL-1.0 with an exception for installers | Makes the Windows installer. A small part of it is in the installer, not in the apps | Spark3D uses the same |
| Qt PDF, with PDFium inside | With Qt 6.12.0 | LGPL-3.0, PDFium BSD-3-Clause and Apache-2.0 | Showing PDF drawings page by page | No |

Planned, not used yet: QtKeychain 0.18.0 (BSD-3-Clause), which stores AI keys, for Phase 7, as in Spark3D. Playwright 1.66.1 (Apache-2.0), for tests of the browser viewer. Spark3D does not need that one.

`scripts/pack_windows.ps1` puts the license texts of all libraries into the folder `licenses` of the package. `scripts/make_installer.ps1` adds the one of NSIS.

## Rules for these

- LGPL libraries are linked dynamically, and their license texts come with the app.
- FFmpeg is built with vcpkg features that keep it under the LGPL. Never turn on `gpl`, `nonfree`, `x264`, `x265` or a feature that needs them. The test `FFmpeg.IsUnderTheLgpl` checks the license that the built library reports.
- On Linux, Qt Multimedia plays sound through the client library of PulseAudio 17.0 (LGPL-2.1), which uses libsndfile (LGPL-2.1) and its formats. vcpkg also builds FFTW, JACK and the tools of gettext for it, which are under the GPL. The app must not load or ship them. The test `ClipPlayer.LoadsNoGplLibraries` checks what is loaded.
- Assimp brings small libraries of its own, such as poly2tri, kubazip, minizip, Clipper, pugixml, RapidJSON, stb and utfcpp. Their license texts come with the app too.
- Qt PDF comes from the package `qtwebengine`. Only its feature `pdf` is on, so no web browser is built or shipped. PDFium brings libraries of its own. The license file of the package leaves them out, so their texts are in `packaging/licenses/pdfium.txt`. Collect them again from the source of Qt when its version changes.
- `cmake/ports/ggml` is a copy of Spark3D's small wrapper around the vcpkg port. It turns on the AVX2 instructions of the processor and changes no source code.
- `cmake/ports-linux/kubazip` is a small wrapper of our own around the vcpkg port, only for Linux. It builds kubazip into Assimp and hides its names there, because libzip, which lib3mf needs, has a function of the same name. It changes no source code.
- cadmpeg contains many Rust libraries. The list of their licenses has to come with the app. It is `packaging/licenses/cadmpeg_libraries.txt`, copied from Spark3D.
- H.264 is covered by patents in some countries, which the license of the code does not settle. Read on 31 December 2026, and no legal advice:
  - Cisco pays the patent fees only for the OpenH264 file that Cisco itself hands out, and not for a copy that others build ([questions and answers](https://www.openh264.org/faq.html)). We build it, so they do not cover us.
  - [Their terms](https://www.openh264.org/BINARY_LICENSE.txt) ask that the device of the user downloads that file separately, that the user can switch it off, and that the app names Cisco. So it may not be part of our package.
  - The [fees of the patent pool](https://www.via-la.com/licensing-programs/avc-h-264/) are 0 for the first 100,000 units in a year, then 0.20 US dollars each. An encoder, a decoder or both together count as one unit. The page does not say how an app like ours counts. Only the agreement itself is binding.
  - FFmpeg also has a decoder for H.264, on Windows and on Linux. So the question is not only about OpenH264.
  - Before a Linux package with OpenH264 goes out, and before the app is sold, the owner decides about this.

## Left out on purpose

| Software | Why |
| --- | --- |
| ONNX Runtime | Needs a trained model for assembly order, which does not exist yet. Local AI servers cover the need first. |
| spdlog | A small log of our own is enough. |
| libdxfrw | GPL. The DXF reader of Spark3D replaces it. |
