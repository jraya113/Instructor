# Flexible parts

Cables, hoses, insulation, gaskets and seals change their shape while they are installed. This is the design for showing that. The project file has the shapes, and Author and Operator play them. The PDF export shows the last shape of a step, with the first one pale behind it. Author also draws cables that the model leaves out. See [What was tried](#what-was-tried).

## What it has to do

- The model has a flexible part in one shape only, usually the installed one. The author adds the shapes before that: a coiled cable, a flat sheet of insulation, a seal that is not squeezed yet.
- One step can take a part through several shapes. A part can also stay half installed over several steps: one plug now, the clips two steps later, the other plug at the end.
- Author, Operator and the browser viewer show the same movement.
- A cable keeps its length. Author says when it is bent more tightly than it may be.

## How it works

All flexible parts work the same way: a **line** runs through the part, and the part follows the line.

| Kind | The line | What can change |
| --- | --- | --- |
| `cable`: cables, wires, hoses, tubes | Along its middle | The way of the line. The length stays |
| `sheet`: insulation, foam, film, mats | Across the sheet, in the direction in which it is rolled or bent | Flat, bent, rolled or wrapped around something. The size stays |
| `seal`: gaskets, O-rings, edge seals, cords | Along the cord, closed for a ring | The way of the line, and how much it is squeezed |
| `plug`: plugs and grommets of rubber or silicone | Along its axis, from the narrow end to the wide one | Narrow where it passes its hole. See "Plugs" |

A flat gasket that only gets thinner is a `sheet` that is squeezed.

1. **Find the line.** Spark Assembler walks over the triangles of the part from one end to the other, and then takes the middle of cuts at right angles. This needs no history from the CAD program, so it works for STEP and mesh files too. For a sheet, the author says in which direction it bends. The author can correct the line.
2. **Tie the triangles to the line.** Long triangles are split first, because a flat triangle cannot bend.
3. **Move the line.** A shape is stored as points. Between two shapes, Spark Assembler mixes the bends and not the places of the points. That is why the length stays, and why a wrapped sheet unrolls instead of shrinking.

This shows a movement that the author planned. It does not calculate forces: no gravity, no stiffness, and no check whether the part touches others on its way. If a cable crosses something, the author adds a shape between.

## In the project file

Both values are optional. A project that has one of them is saved as `version` 2, and all others stay at 1. Otherwise an older Author would drop the shapes without a word when it saves.

Checklists and stations use version 2 too. So a file of version 2 has a list `needs` with the names of the features that it uses, such as `["flexible"]`. A program refuses the file when it does not know one of them, and says that the project needs a newer version of Spark Assembler. Author writes the list from what the project uses each time it saves. Without any of these features, the file goes back to version 1 and has no `needs`.

`flexible` in `project.json` says which parts can bend, by the ID of the part:

| Value | Type | Meaning |
| --- | --- | --- |
| `kind` | Text | `cable`, `sheet`, `seal` or `plug` |
| `line` | List of `[x, y, z]` | The line in the shape that the model has, in millimeters. Saved, so that every program bends the part in the same way |
| `across` | `[x, y, z]` | Only for a sheet: the direction that stays straight |
| `up` | `[x, y, z]` | For a seal: the direction in which it is squeezed. Can be missing |
| `closed` | Boolean | `true` for a ring. Can be missing |
| `smallestRadius` | Number | The tightest bend that is allowed, in millimeters. Can be missing |
| `drawn` | `{"route": [[x, y, z], ...], "diameter": n}` | Only for a cable that was drawn in Author. A smooth curve goes through the points of the route, and `line` follows from it. The project then also has `drawn-cables` in `needs`, because Trial 3 knows `flexible` but would drop this value |
| `neck` | `{"from": a, "to": b, "diameter": d}` | Only for a plug: where its neck begins and ends along the line, from 0 to 1, and its diameter. The project then also has `plugs` in `needs` |
| `carries` | `{"part or assembly": place, ...}` | Only for a cable: the stiff parts that go with it, by their IDs, and where along the cable each one sits, from 0 at the start to 1 at the end. The project then also has `connectors` in `needs`. See "Connectors" |

`shapes` in a step has a list for the ID of each part that changes its shape there, first to last:

| Value | Type | Meaning |
| --- | --- | --- |
| `name` | Text | "First plug in". Can be empty |
| `installed` | Boolean | `true`: the shape in the model. Then the other values are missing |
| `points` | List of `[x, y, z]` | A smooth curve goes through them. It gives the places in the model. The part keeps its own length: it goes on straight when the curve is too short, and ends early when it is too long. Only a ring takes the length of its curve, because its ends have to meet |
| `up` | `[x, y, z]` | Which side of the part is up at its start. Can be missing |
| `squeeze` | Number | The height compared with the model. 1.3 is a seal that is still 30% higher. The lowest side stays where it is. More than 0, and 1 when it is missing |
| `stretch` | Number | The length compared with the model. 1.2 is a fifth longer. Missing when it is 1. Not for a ring, whose points say how long it is |
| `held` | Number from 0 to 1 | The place along the line that leads the movement: 0 for the start, 0.5 for the middle of a sheet. 0 when it is missing |

```json
"flexible": {
 "Pump/Cable": {"kind": "cable", "line": [[0, 0, 0], [40, 0, 0], [80, 25, 0]], "smallestRadius": 25}
},
"steps": [
 {"id": "step-4", "parts": ["Pump/Cable"], "shapes": {"Pump/Cable": [
  {"name": "Coiled", "points": [[0, 90, 40], [30, 120, 40], [60, 90, 42]]},
  {"name": "First plug in", "points": [[0, 0, 0], [40, 0, 0], [60, -30, 20]]}
 ]}},
 {"id": "step-6", "parts": [], "shapes": {"Pump/Cable": [{"name": "Second plug in", "installed": true}]}}
]
```

### Rules

- **The shape at the start of a step** is the last one that an earlier step gave the part. When there is none, and no step adds the part, it is the first one that any later step lists. Otherwise it is the one in the model. It is worked out by going through the steps in order, like `Project::PartsStillMissing`, and never saved in later steps. So steps can be moved.
- **When a step adds the part**, it first arrives in the first shape of the list, or as in the model without a list, by `arrivals` or a later `paths`, and then goes through the others. When the part was already there, it only changes its shape.
- **One value from 0 to 1** runs the whole step, for arrivals, paths and shapes. New parts arrive together, and then the shapes change. Each of these movements gets the same share of it, and takes 1.5 seconds.
- **Work in parallel:** when the work is divided between stations or people, two steps that may run at the same time must not change the shape of the same part. Author warns about it, see `Project::MayRunTogether`.
- **After a new version of the model**, the line is found again. The shapes stay, and Author marks those that no longer fit in length.

## In Author

The panel **Flexible parts** is a tab beside the steps.

1. Select a part and choose how it bends. Author finds the line. For a sheet, it also finds the direction that stays straight, and the author can choose another one.
2. Add shapes to the step from a list. All parts have **as in the model**, and the same with points **to change**. Those that are not a ring have **first half in place**. Cables have **straight** and **coiled**, sheets **flat** and **rolled**, and seals **not squeezed**. `ready_shapes.hpp` in `src/flexible` makes the points.
3. Drag the points of the selected shape in the 3D view. With Shift, the whole shape moves. The part follows at once.
4. Play the step.

Author says when a bend is tighter than the smallest radius, and when a ring gets longer or shorter than in the model. A new coil or roll is wide enough for the smallest radius.

## Cables that are not in the model

Many CAD models leave out cables. The author draws them in the panel **Cables**, which is a tab beside **Flexible parts**:

1. Press **New cable**. Then each click on the model adds a point. The cable lies on the surface there. A click beside the model gives a point that is as far away as the one before.
2. Press **Stop drawing** when the cable is complete. Drag its points, with Shift all of them, or add and remove some. Choose its thickness, color and name.
3. Select the cable and add it to a step, like any other part. The panel **Flexible parts** gives it shapes there.

With its second point, the cable becomes an ordinary part at the top of the model, with an ID of its own and a shape made of triangles. So Operator, the browser viewer and the PDF need to know nothing about it. Its route is the shape "as in the model". When the route changes, the shapes in the steps keep their points, and the cable has its new length in all of them. `drawn_cable.hpp` in `src/flexible` makes the cable. It does not use the `SweepTube` of the copied Spark3D code: a sweep of exact surfaces can fail in a tight bend, and bends are often too tight for a moment while a point is dragged. Triangles always give a shape, and Author says when a bend is too tight.

## Plugs

A plug of rubber or silicone has a **neck**: the narrow place that sits in the hole when the plug is installed. So the model already says how wide the hole is, how deep, and where. The author does not have to choose the hole.

- `kind` is `plug`, and `line` is its axis. `neck` is `{"from": a, "to": b, "diameter": d}`: the two places along the line, from 0 to 1, and how wide the plug is there. It is saved, so that every program moves the plug in the same way. The project has `plugs` in `needs`.
- The plug arrives along its axis. While it moves, each part of it that is at the place of the hole is as narrow as the neck. Before and behind the hole it gets wide again within a short way. When the plug is in its place, it has exactly the shape of the model.
- Author finds the neck, and says when a part has none. A plug without a neck, such as a cone, stays an ordinary part that slides in stiff.
- It comes from the side of its wider end, so the narrow end goes through the hole first. The author can choose another side in the step.
- A plug has no shapes in the steps, because its arrival decides its shape.

A plug that comes as a piece of an assembly with other parts is in its hole already, so it stays as wide as in the model. An assembly that has only a plug, as STEP files often do, goes through the hole like the plug alone.

## Stretching

Rubber can be longer than in the model for a while, such as an O-ring that goes over a shaft and then snaps into its groove. It gets thinner by as much as it gets longer, because rubber keeps its volume.

- A **ring** is as long as the curve through its points. **Stretched** in the list of shapes makes it 20 % longer, and **Length** changes that. To put an O-ring on a shaft: add "Stretched", move all of it to the end of the shaft with Shift, add "The same as the selected one" and move that to the groove, and end with "As in the model".
- **Any other part** has `stretch` in its shape, which **Length** sets too. The project then has `stretching` in `needs`.

Author does not know how far a material can stretch.

## Connectors

A cable takes stiff parts along, such as its plugs, and turns them with its end. **Connectors** on the page for flexible parts lists what is at the two ends of the cable, the smallest first. It can be a part or an assembly.

- When a step adds the cable and its connector together, both come from the same side, unless the author chose one for the connector.
- When a step adds the **connector after its cable**, it comes to where the cable is at that time, and goes with it from then on.
- When the **connector is there before its cable**, it stays in its place: then the cable is plugged into it, and it does not follow.
- A part goes with **one cable only**. Author takes it from the other cable. If a file still has it twice, the cable whose ID comes first in the alphabet has it.

## What it cannot do at first

- **Cables with branches in one body.** Those with one body for each branch work, each as a part of its own.
- **Bending in two directions at once**, such as a mat over a ball, or a sheet that is folded crosswise.
- **Rubber that gets wider**, such as a sleeve or a boot that is pushed over a pipe. Parts stretch along their line, and get thinner.
- **Plugs without a neck**, and plugs that are not round about one axis. Spark Assembler does not look at the real hole, only at the neck.
- **Stiff connectors in one body with their cable.** They bend too. They have to be parts of their own, see "Connectors".
- For such parts, a second model of the part in its other shape can come later. Spark Assembler would then fade from one to the other.

## Where the code goes

| Where | What |
| --- | --- |
| `src/core`: `project.hpp`, `project_file.cpp` | The two values, and the word `flexible` in `needs` |
| `src/flexible`, new, without Qt | Finding the line, tying the triangles, the line at each moment, and drawn cables |
| `src/motion`: `shape_changes.*` | Which shapes a step goes through, and the shape at each moment |
| `src/viewer`: `model_view.*` | Moving the points of a flexible part. VTK does this without new software |
| `src/publish`, `apps/browser` | `bends.cpp` writes where each point is along the line, and 30 lines for each change. `bending.js` only moves the points. `browser_viewer.md` has the format |
| `apps/desktop` | The pages for flexible parts and for drawn cables, and dragging of points |
| PDF export | The last shape of the step, with the first one pale behind it |

No new libraries are needed.

## Spark3D

Spark3D needs no new feature for this. An export to a Spark3D presentation can carry `shapes` in the steps and `flexible` beside them, because Spark3D will keep values that it does not know (changes 3 and 4 in `spark3d_changes.md`). One detail there must be clear: a presentation with a value in a step that Spark3D does not know has to stay at version 3 when Spark3D saves it. Otherwise an older Spark3D could open it and drop the shapes.

## Order of work

1. `src/flexible`, with tests. Then the project file. **Written**, see below.
2. Operator and Author show and play the shapes. **Written.**
3. Author: the page for flexible parts, with shapes from the list and dragging. **Written.**
4. The browser viewer. Then the PDF export. **Written.**
5. Cables that are not in the model. **Written.**
6. Plugs of rubber or silicone, which get narrow while they pass their hole and wide again behind it. **Written.**
7. Stretching, and stiff connectors that follow the end of their cable. **Written.**

## What was tried

**In C++:** `src/flexible` with its tests bends a round and a flat cable, a sheet around a pipe, and a ring with round corners. All lines are found from the triangles alone. On 31 December 2026 the tests of this library passed on Linux, with GCC and Clang. The test of the 3D view passed on Linux too, with boxes in place of Open CASCADE. So did those of the project file and of the shapes in a step. All of Spark Assembler was built on Windows on the same day, and the tests that open no window passed there. That was before the page for flexible parts and the points to drag were written. Those have only been tried on Linux, apart from the rest of Author.

**In a browser:** `tools/flexible_demo` shows a cable, insulation and a seal in motion. Its script was the first trial of the maths. Run `node --test flexible.test.mjs` there to test it.

| | Line found | Length found |
| --- | --- | --- |
| Round and flat cable, 344 mm | Within 0.1 mm of the true one | Within 0.5% |
| Hollow hose, 344 mm, from 8 to 30 mm thick | Within 0.1 mm | Within 0.5% |
| Sheet, 8 mm thick, around a pipe | Within 0.3 mm | Within 1% |
| Ring with a section of 5 x 4 mm | Within 0.2 mm | Within 1% |

These are the limits that the tests check. Between a straight and a coiled shape, the length of the cable changes by less than 0.1% and its volume by less than 1%. All shapes were made for the tests. No part from a real CAD file has been tried yet.
