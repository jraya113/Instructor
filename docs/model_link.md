# The link to the model file

An instruction holds a copy of its model, so it opens without any other file. The link says which file that model came from. Author uses it to tell the author that the assembly has changed since. Spark Vault uses it to list the instruction with its assembly.

## In the project file

`project.json` in the `.winst` file, which is a ZIP file, can have `model.source`:

```json
{"model": {"file": "Pump.SPARK", "source": {"path": "../Pump/Pump.SPARK", "sha256": "9f86d081..."}}}
```

| Value | Meaning |
| --- | --- |
| `path` | The model file, seen from the folder of the `.winst` file. UTF-8, with `/` between folders. Never an absolute path, a drive or a server |
| `sha256` | The checksum of all bytes of that file when Spark Assembler read the model from it, as 64 small hexadecimal digits. Optional |

- A project names one model file at most. It names no other files: pictures, videos, drawings and the shapes are inside the `.winst` file.
- The file is mostly an assembly or a part of Spark3D, but it can be any model that Spark Assembler reads, such as a STEP file.
- `path` names a file, never a document inside of one. A file of Spark3D can hold several documents. When the user chose another one than the main one, `model.sourceDocument` beside `source` has its name in the file, such as `parts/Pump`. A vault needs not read it, and keeps it like all unknown values. When the document is a presentation of a model in another file, the link names the file of the model.
- Without `source`, there is no link. That is so in all projects from before it, and in models that a CAD program handed over in a temporary file. `model.file` is only a name to show, and is no link.
- There is no path when none can be written: the two files are on different drives, or the path would lead into the home folder of a user from outside of it, and so give away the user's name.
- `source` is not among the `needs`. An older version of Spark Assembler opens the project, and drops the link when it saves. With `sourceDocument`, `needs` has `source-document`, and programs up to Trial 8 refuse the project.

## What a vault does with it

1. **Reading.** The file has a link when `model.source.path` is a text that is not empty. Treat it like the model of a drawing: the instruction uses that file, and counts no parts.
2. **Changing.** After a rename or a move of either file, the vault may write the new `path` into a copy that it hands out. It changes only this value, and keeps all other values of `project.json`, also unknown ones, and the bytes of all other entries. Nothing in the file is a checksum or signature of `project.json`. `model.file` may stay.
3. **Missing model.** A link that leads to no file, or out of the vault, must not keep the instruction from being added, checked in or fetched. It has no user in the vault then, and `path` stays as it is.
4. **Adding from outside.** When an instruction outside of the vault folder names a file that is a copy from the vault, it means the file in the vault. No second copy of the assembly is added, and the vault writes the path that fits the new place.
5. **Which version.** `sha256` is the checksum of a stored version when the model was read from an unchanged copy. So the vault can say from which version an instruction was made. No version has it when the copy had been changed or corrected at that time. Then nobody knows the version, which is no error.

`tests/files/linked` has an instruction from Author with its assembly, to try this with.

Spark Vault links only to files of Spark3D, STEP, IGES and BREP. It leaves a link to another file, such as a mesh, as it is, and Author still uses that.

A vault that does not know the link stores the file as before. The link stays in it, and works as long as both files keep their places.

## What Author does with it

- **Making it.** Opening a model starts a new instruction with a link to that file. Each time the project is saved, `path` is made anew for the folder that it is saved in.
- **Checking it.** After a project was opened, and when the user comes back to the window after the model file has changed, Author reads the model file again in the background and compares the parts by their IDs: which are new, gone, moved, or have another shape. A file with the same `sha256` is not read when its format has everything in one file. Assemblies are always read, because their parts can change in files of their own. A change in such a file is found when the project is opened the next time. An assembly of Spark3D that keeps a copy of the part shows that copy until someone takes over the changed part in Spark3D. Author goes by what the assembly shows, so it says so only then.
- **Only real changes count.** Another name or folder, a number that the vault wrote into the file, a new revision or saving again changes no part, so Author says nothing. **File > Compare with the model file** compares at any time, and also says when all is the same.
- **Parts of STEP files** and mesh files are known by their names, because these files have no lasting IDs. So Author first looks for the same shape in the same place, and keeps the ID of that part when only its name differs. That also holds for an assembly that has at least half of its parts still. A copy that Spark3D called "Mirror1" or after its pattern before is found by the room that it takes up, also when its shape changed. Any other part with a new name and a new shape or place counts as one that is gone and one that is new. See `src/cad/src/kept_ids.hpp`.
- **When the assembly has changed,** Author names the parts, and offers to take over the new model. The steps, the fixtures and the cables that the author drew stay. A step keeps a part that is gone, because it can come back with another version. Until the author does that, the instruction shows the model as it was.
- **When the file is not there,** or parts of it are missing, the instruction works as before, and the link stays. The status bar says so. **File > Choose the model file...** lets the author choose it. That also links an instruction that has no link.
- **When only the path was changed** in a project that is open, Author takes over the new path. It does not count as a change by someone else.

Operator and browsers do not use the link.

## In the code

| File | What it does |
| --- | --- |
| `src/core`, `model_link.hpp` | The path in the project file, the checksum, and whether a file changed in more than that path |
| `src/core`, `model_changes.hpp` | Compares the parts of two models, and takes over the newer one |
| `src/cad`, `model_check.hpp` | Reads the model file again, and says what is different |
| `apps/desktop/src/model_watch.hpp` | Notices that the file has changed, and compares in the background |
| `apps/desktop/src/model_file.cpp` | The two actions in the menu File, and the window that offers the new model |

`core::Model::source` has the whole path while the project is open. Two shapes are the same when their data is. Otherwise volume, surface and moments of inertia decide, because the same shape can be computed in another way.
