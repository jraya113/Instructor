# The package for Linux Mint

`SparkAssembler-<version>-linux-mint-x64.deb` has both programs and everything they need. People install it with a double-click. Each version gets one, from the same commit as the packages for Windows.

```bash
scripts/pack_linux.sh                                                # Builds and packs. About half an hour with 4 cores
scripts/test_linux_package.sh build/linux-package/SparkAssembler-*.deb # Needs Docker
```

Everything happens in `build/linux-package`. Nothing is installed on the computer that builds it.

## Where things are

| Path | Purpose |
| --- | --- |
| `packaging/linux/libraries.lock` | The ready-made libraries and the compiler, each with its address and checksum |
| `packaging/linux/get_libraries.sh` | Gets them, and builds the few that are missing or have to be different |
| `packaging/linux/find_libraries.cmake` | Tells CMake where they are. The build files of the project stay as they are |
| `packaging/linux/build.sh` | Builds the programs and the tests |
| `packaging/linux/collect.py` | Collects the programs, libraries and license texts. Stops when a library is missing, or is under the GPL only |
| `packaging/linux/control.in`, `packaging/linux/files` | Description, menu entries, file type |
| `packaging/linux/test_inside.sh` | The test inside each system |

## Decisions

- **Ready-made libraries:** building Qt, VTK and Open CASCADE with vcpkg takes many hours. The ones of conda-forge are the same software, partly in newer versions. `scripts/build_and_test.sh` still uses vcpkg.
- **Older systems:** compiler and libraries are made for glibc 2.28, so the programs do not depend on the system that builds them.
- **From the system** come only the C library, the graphics driver, X11, fonts, D-Bus and sound. They have to fit the computer. Everything else is in `/opt/spark-assembler/lib`, and does not get in the way of other programs.
- **X11:** the programs use X11, also in a Wayland session, because VTK draws with it.
- **H.264:** our FFmpeg has no encoder for it. The camera in Author records WebM. See `THIRD_PARTY.md`. `packaging/linux/ffmpeg_realtime.patch` makes its encoder fast enough for that.
- **In `/opt`:** the programs look for speech, licenses and each other beside themselves, as on Windows. The commands in `/usr/bin` are links.

## Which systems

The description of the package names those on which the test passed. To add one, give its image to the test, then change `systems` in `pack_linux.sh`, the default in `test_linux_package.sh`, `READ ME FIRST.txt` and the manual.

The test runs in containers with the packages of each version of Linux Mint, but without its desktop, a graphics card, a camera or sound. A person has to try these.
