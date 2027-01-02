# The name Spark Assembler

The program was called Instructor until Trial 11. Since version 2027.1.1 it is **Spark Assembler**, with **Spark Assembler Author** and **Spark Assembler Operator**. Inside the program and its texts, Author and Operator are enough once it is clear which program is meant.

Everything that a user reads has the new name: windows, messages, the manual, PDF files, the installer, shortcuts, the programs `SparkAssemblerAuthor` and `SparkAssemblerOperator`, and the extension for Claude.

The names are written as in Spark Designer and Spark Vault: "Lamp stand — Spark Assembler" in the title of a window, "About Spark Assembler Author", and the plain name in the Start menu and in the list of installed programs.

## Where the old name stays

Changing these would lose something that a user has, so they stay. Nobody sees them in normal use.

| Where | Name | Why |
| --- | --- | --- |
| `format` in projects, records, notes and answers | `Instructor project`, `Instructor record`, `Instructor note`, `Instructor answer` | Older versions, Spark Vault and Spark3D read these files |
| Organization and application in Qt (`apps/*/src/main.cpp`) | `Instructor`, `Instructor Author`, `Instructor Operator` | They name the settings, the copies of work that was not saved, and the records that wait on a tablet |
| Folder of the AI connection | `Instructor\assistant.json` in the local data folder | The Claude desktop app has a copy of `instructor-connect` that looks there |
| `instructor-connect`, and `name` in the manifest of the extension | `instructor-connect`, `instructor` | Claude Code knows the path of the program. The Claude desktop app replaces an extension only by one with the same name. People read `display_name` |
| Key of the uninstaller in Windows | `Uninstall\Instructor` | The setup finds the installed version there, and replaces it. Windows shows `DisplayName` |
| Folder of a version that was installed before | `Programs\Instructor` | An update stays in its folder, so that the path in Claude Code still works. A new installation goes to `Programs\Spark Assembler` |
| File type in Windows | `Instructor.Instruction` | Windows may have stored it as the choice of the user for `.winst` files |
| Keys `Applications\InstructorAuthor.exe` and `InstructorOperator.exe` | They start the new programs | Spark Vault looks for them. `NoOpenWith` keeps them out of the list "Open with" |
| Cookie of browser pages | `instructorNotes` | It holds the notes that someone sent |

These have the old name only because a change would bring users nothing: namespaces, folders and targets in the code, variables such as `INSTRUCTOR_VERSION`, the QML module, file names of icons, the repository on GitHub, and `C:\Instructor`.

On Linux, the windows also have the class `Instructor Author` or `Instructor Operator`, from the name in Qt. The menu entries of the package for Linux Mint name it in `StartupWMClass`, or the taskbar would show the old name. The package also has the commands `InstructorAuthor` and `InstructorOperator`, for versions of Spark Vault from before the new name.

The ending `.winst` has nothing to do with the name of the program.

## What a user notices

- A program that was pinned to the taskbar has to be pinned again.
- Windows can ask once more whether the program may use the network, because the file of the program has a new name.
- In Claude, the extension shows its old name until it is added again. It works either way.

## Spark3D becomes Spark Designer

Spark3D gets the name Spark Designer in a later version. Nothing in the code has to change for it, and both names work. This was checked by reading its branch `claude/spark-designer` at `c19d890f`:

- The only place where Spark Assembler looks for Spark3D by name is `src/assistant/src/cad_programs.cpp`. It reads `SPARK3D\assistant.json` in the local data folder to find the running program. Spark Designer writes the same file, listens on the same usual port, and has the same tool `list_documents`. If that folder ever changes, look in the new one first and then in the old one.
- No other code looks for the program, its folder or its key in Windows.
- Its files keep their endings and their formats, `SPARK3D document` and `SPARK3D presentation`.

Our texts still say Spark3D, because people have that version. When Spark Designer is released, change them in:

- the windows and messages of both apps, and `NameOf` in `cad_programs.cpp`,
- the descriptions for AI programs in `assistant_files.cpp`, `mcp_server.cpp` and `program/manifest.json.in`. The value `spark3d` of `program` in the tool stays, and its description has to name Spark Designer, so that an AI program knows what is meant,
- the user manual with its picture `ai.png`, the texts in `packaging/windows`, and the docs.
