# Files of other CAD programs

Models come first from Spark3D, Alibre Design and Autodesk Inventor. This page says what can be opened directly and what has to go through STEP. It is based on reading the documentation, and nothing has been tried with real files yet.

## What Instructor needs from a model

The exact shapes, the assembly structure, part names, positions and colors. It does not need the design history, sketches or constraints.

## The reader: cadmpeg

[cadmpeg](https://github.com/cadmpeg/cadmpeg) is an open-source program (Apache-2.0) that reads files of other CAD programs and writes STEP. Spark3D already comes with version 0.7.15 and uses it for SolidWorks and Inventor parts. Instructor would start it as a separate program, turn the file into STEP, and use its own STEP import.

It is young. Its makers rate each format from L0 to L9. From L3 on, it reads connected exact shapes.

## The first three programs

| Program | Files | Opens in Spark3D | Directly in Instructor | Through STEP |
| --- | --- | --- | --- | --- |
| Spark3D | `.SPARK` | Yes | Yes, Phase 1 | Not needed |
| Alibre Design, part | `.AD_PRT` | No | Yes with cadmpeg (L4). **Colors are missing** | Works in Phase 1 |
| Alibre Design, assembly | `.AD_ASM` | No | Yes with cadmpeg, when the files of the parts are in the same folder | Works in Phase 1 |
| Inventor, part | `.ipt` | Yes | Yes with cadmpeg (L3) | Works in Phase 1 |
| Inventor, assembly | `.iam` | No | In part. Links to the part files may not be found | Works in Phase 1, the safer way |

## What is lost through STEP

- The design history, sketches and constraints. Instructor does not use them.
- The link to the original. After a change, the model has to be exported again. Instructor then has to match the parts by name, so that the steps still fit.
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
2. Phase 2: cadmpeg for Alibre and Inventor, tried first with real parts and assemblies. When a file cannot be read well, the app says so and asks for STEP.
3. Later: the other programs, in the order in which they are needed.

On Android the app opens projects that already contain the converted model, so it does not need cadmpeg.
