# Spark Assembler

<img src="packaging/icons/logo.svg" alt="Spark Assembler in gold letters on royal blue, with a spark in the first A" width="420">

Spark Assembler is an application for writing step-by-step assembly work instructions from 3D models, and for following them on the shop floor. It has two editions that share one core:

- **Author**, for the desktop: import a model, put the steps in order, and add tools, instructions, pictures, video and audio.
- **Operator**, for tablets: large controls, one step at a time, with the 3D model.

Until Trial 11 it was called Instructor. This repository still has that name.

It is made to work together with [Spark3D](https://github.com/jraya113/SPARK3D).

The first version runs: the desktop app opens models and edits steps, and the tablet app goes through them. `scripts\pack_windows.ps1` puts both apps into a ZIP file that runs on other computers, and `scripts\make_installer.ps1` makes an installer from it. `scripts/pack_linux.sh` makes a package for [Linux Mint](docs/linux_package.md).

## Build it

You need Visual Studio 2022 or newer with the C++ tools, and vcpkg at the version in [Build tools](docs/toolchain.md). Then run:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build_and_test.ps1
```

The apps are then `SparkAssemblerAuthor.exe` and `SparkAssemblerOperator.exe` in `build\windows-release\bin`. Open `samples\shaft_support.winst` in either of them.

## Read more

- [User manual](apps/shared/manual/manual.md), which both apps also show. It has the system requirements
- [How the manual is made](docs/manual.md)
- [Architecture](docs/architecture.md)
- [The name, and where the old one stays](docs/names.md)
- [Version numbers](docs/versions.md)
- [The package for Linux Mint](docs/linux_package.md)
- [The project file](docs/project_file.md)
- [Feedback from operators](docs/feedback.md)
- [Spoken commands](docs/voice.md)
- [Browser viewer](docs/browser_viewer.md)
- [Roadmap](docs/roadmap.md)
- [Review of Spark3D](docs/spark3d_review.md)
- [Changes wanted in Spark3D](docs/spark3d_changes.md)
- [Third-party software](docs/THIRD_PARTY.md)
- [Rules for contributors](CLAUDE.md)

No license has been chosen for this repository yet.
