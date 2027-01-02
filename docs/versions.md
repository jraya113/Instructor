# Version numbers

All Spark apps number their versions in the same way: **Year.Month.Build**. The first build of January 2027 is 2027.1.1, the second one is 2027.1.2, and the first build of February is 2027.2.1. There are no zeros in front.

- A build is a package for other people to install. Builds for tests do not count.
- Spark Assembler counts its own builds, separately from the other Spark apps.
- Until Trial 11 the packages were called Trial 1, Trial 2 and so on, and the programs called themselves 0.1.0. The first version after Trial 11 is 2027.1.1. Texts about the trials keep their names.

## Where it is

The number is only in `project(... VERSION ...)` in `CMakeLists.txt`. From there it goes to:

- the About windows and the startup screens
- the properties of the programs in Windows
- the connection for AI programs, and its extension for Claude
- the installer, and the names of both downloads, such as `SparkAssembler-2027.1.1-windows-x64-setup.exe`. `scripts/version.ps1` reads it for them, and refuses programs that were built with another one. `scripts/pack_linux.sh` does the same for `SparkAssembler-2027.1.1-linux-mint-x64.deb`

These texts name it too, so change them with it: `manual.md` ("This manual is for"), `READ ME FIRST.txt` and `release_notes.md`.

## What does not follow it

- The version of an instruction file (`project_file.md`) goes up only when the format changes.
- The installer replaces every earlier version, whatever its number is. It finds it by its key in the registry, see `names.md`.
