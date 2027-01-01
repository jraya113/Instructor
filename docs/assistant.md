# AI programs and CAD programs

An AI program such as Claude can take the model that is open in a CAD program, look at it in Author, and write the first draft of the steps. The author checks and corrects it. This works through the Model Context Protocol (MCP), which many AI programs know.

## How to use it

1. In Author, open **AI > Connect an AI program** and choose **Turn on**.
2. Once: choose **Add to the Claude desktop app**, and confirm it in Claude. Claude warns that the extension is not from its directory. For Claude Code, copy the command from the window. Any other AI program that starts MCP servers needs only the path of `instructor-connect.exe`.
3. Open the model in the CAD program, and ask the AI program, for example: "Get the model from Spark3D into Spark Assembler and write the first steps."

Author has to stay open. The window shows each thing that the AI program did, and takes back its last change. **Only look, change nothing** lets it read and see the model, but not write.

Spark Assembler sends nothing to the internet. The AI program sends what it reads to its maker: names of parts, sizes, pictures of the model and the texts of the steps. Do not use it with models that may not leave the shop.

## Where models come from

| CAD program | How | State |
| --- | --- | --- |
| Spark3D | Directly. Its own AI connection must be on (**Manage > AI Assistant**), and the model must be saved | Tested on Linux with Spark3D v0.8.0-review.14 itself, and on Windows with a stand-in that answers like it |
| Alibre Design | Directly, only on Windows. Alibre writes a STEP file. If it does not, Spark Assembler reads the saved file, without colors | **Not tested.** Nobody has tried it with Alibre yet |
| Autodesk Inventor | Directly, only on Windows. Inventor writes a STEP file, also of an assembly | **Not tested.** Nobody has tried it with Inventor yet |
| All others | Save the model as STEP and tell the AI program where the file is | Works like **File > Open** |

Nothing changes in the CAD program. A CAD program that was started as administrator cannot be reached.

## What an AI program can do

| Tools | For |
| --- | --- |
| `get_model_from_cad`, `open_model`, `save_instruction` | Files. None is replaced unless the person said so, and an instruction with changes that are not saved is never closed |
| `list_parts`, `find_neighbors`, `look` | The model: names, sizes, what touches what, pictures from all sides, apart or as in a step |
| `get_instruction`, `check_instruction`, `list_tools`, `show_step` | The steps, and what is missing in them |
| `add_steps`, `change_step`, `remove_steps`, `move_step`, `set_phases`, `set_title`, `mark_fixtures`, `take_back` | Writing |

The server tells AI programs not to make up torques, adhesives and other values that the model does not show, and to name them at the end. `check_instruction` lists fasteners without a torque. The author still has to check everything.

AI programs see which parts are marked as assembly fixtures (`fixtures.md`). No step can add one. When the name of another part has "fixture" or "jig" in it, `check_instruction` tells the AI program to ask the author before it marks the part.

## How it is built

```
Claude  --lines of JSON-->  instructor-connect  --HTTP on 127.0.0.1-->  Author
```

- `src/assistant` has the server (`mcp_server.hpp`), what it tells about models (`model_report.hpp`), what it changes in steps (`step_changes.hpp`) and the way to CAD programs (`cad_programs.hpp`). It knows no window. `apps/desktop/src/assistant_*.cpp` connect it to Author.
- `instructor-connect` is the small program that AI programs start. It passes messages on, and answers itself while Author is closed. It needs no library beside it, because Claude copies it to a folder of its own. `SparkAssembler.mcpb` is the extension for the Claude desktop app: a ZIP file with this program and a manifest.
- Author listens on a free port of this computer only. It writes the port and a new secret code to `%LOCALAPPDATA%\Instructor\assistant.json` (on Linux `~/.local/share/Instructor`), which other users cannot read. The folder has the old name of the program, so that an extension that Claude copied earlier still finds Author. Requests without the code and requests from web pages are refused.
- Everything that touches the instruction runs in the thread of the window. Fetching from a CAD program does not, so Author stays usable.
- The design follows Spark3D's `services/mcp`. The code was written again, because that module needs others that are not cleared. See `spark3d_review.md`.

`INSTRUCTOR_CONNECTION_FILE` names another file for the port and the code. The tests use it.

## Still to do

- Try Alibre and Inventor with the real programs.
