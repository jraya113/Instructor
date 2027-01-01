# Files of other CAD programs

This page is about files. For taking the open model straight from Spark3D, Alibre or Inventor, see `assistant.md`.

Models come first from Spark3D, Alibre Design and Autodesk Inventor. This page says what can be opened directly and what has to go through STEP. The direct way was tried with the test files of cadmpeg, see `tests/files/cad`. Real models of a machine have not been tried yet.

## What Spark Assembler needs from a model

The exact shapes, the assembly structure, part names, positions and colors. It does not need the design history, sketches or constraints.

## The reader: cadmpeg

[cadmpeg](https://github.com/cadmpeg/cadmpeg) is an open-source program (Apache-2.0) that reads files of other CAD programs and writes STEP. Spark3D comes with version 0.7.15 and uses it for SolidWorks and Inventor parts. Spark Assembler uses the same version. It starts it as a separate program, turns the file into STEP, and uses its own STEP import (`src/cad/src/native_file.cpp`).

- `cmake/Cadmpeg.cmake` downloads it, checks it, and puts it beside the apps. It has 369 MB, or about 120 MB when packed.
- It reports success even when the files of parts are missing. So Spark Assembler reads its report, and names the missing parts in Author and to everyone who builds from the instruction (`model.notShown`).
- Parts that are suppressed in Alibre are left out.

It is young. Its makers rate each format from L0 to L9. From L3 on, it reads connected exact shapes.

## The first three programs

| Program | Files | Opens in Spark3D | Directly in Spark Assembler | Through STEP |
| --- | --- | --- | --- | --- |
| Spark3D | `.SPARK` | Yes | Yes, Phase 1 | Not needed |
| Alibre Design, part | `.AD_PRT` | No | Yes (L4). **Colors are missing** | Works |
| Alibre Design, assembly | `.AD_ASM` | No | Yes, when the files of the parts are in the same folder. **Colors are missing** | Works |
| Inventor, part | `.ipt` | Yes | Yes (L3) | Works |
| Inventor, assembly | `.iam` | No | No. cadmpeg reads the places of the parts, but does not open their files. The app asks for STEP | Works |

## What is lost through STEP

- The design history, sketches and constraints. Spark Assembler does not use them.
- The link to the original. After a change, the model has to be exported again. Spark Assembler then has to match the parts by name, so that the steps still fit.
- Custom properties, such as a part number that is not in the part name. This has to be checked with real files.
- Colors, if the export leaves them out. Inventor exports them unless **Export Colors** is switched off. In Inventor, use AP214 for assemblies, because its help says that AP242 is not available for them. Alibre has to be tried.

## Other programs

| Program | With cadmpeg | Otherwise |
| --- | --- | --- |
| SolidWorks parts and assemblies | L4 | STEP |
| Fusion 360 | L5 | STEP |
| FreeCAD | L5 | STEP |
| CATIA V5 | L3 | STEP |
| Siemens NX | L3 for parts | STEP |
| Solid Edge | L2, not enough yet | STEP |
| Creo | L1, not enough yet | STEP |

Paid libraries, such as CAD Exchanger and HOOPS Exchange, list all of these formats. They are not open source, and STEP covers the need without them.

## Plan

1. Phase 1: STEP from every program, with tests for structure, names and colors.
2. Phase 2: cadmpeg for Alibre parts and assemblies and for Inventor parts. When a file cannot be read, the app says so and asks for STEP. Still to do: try it with real models, and see whether Spark Assembler can put the parts of Inventor assemblies together itself.
3. Later: the other programs, in the order in which they are needed.

On Android the app opens projects that already contain the converted model, so it does not need cadmpeg.
