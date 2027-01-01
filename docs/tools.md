# Tools

Spark Assembler has a library of common hand tools, so that an operator sees which tool a step needs. All of it is our own design, because Spark Assembler is meant to be sold: there are no models, pictures, names or logos of tool makers in it. Never add any.

## Where things are

- `src/tools` makes each tool as a 3D model with Open CASCADE. `ToolKinds()` lists the tools and sizes, and `MakeTool()` makes one. The end that works is at the origin, and the axis of the screw is Z.
- `src/tools/pictures` has a picture of each. Author shows these, so it needs no time and no 3D to draw them. After changing a design, make them again: `instructor_tool_pictures src/tools/pictures`.
- In Author, **From library** on the page of tools adds one with its picture. A tool that is typed by voice, such as "add tool hex key, 5 mm", gets the picture too when the library has it.
- `src/motion` puts a key, bit, wrench or socket on a part that the step adds (`ToolsAtWork`). It looks for six flat faces around an axis, whose size is that of the tool. Without them, such as on a screw that was drawn without its recess, only the picture is shown.
- A picture goes into the project like any other, so Operator, the browser viewer and the PDF show it without knowing the library.

## What is exact

| Tool | From published sizes | Our own estimate |
| --- | --- | --- |
| Hex key | Width across flats, both arms (largest lengths of ISO 2936, standard series, and for inch sizes of ASME B18.3, short series) | Radius of the bend |
| Hex bit, TX bit | Shank of 1/4 inch, 25 mm long. Both diameters of the TX tips (nominal sizes of ISO 10664) | Length of the tip, the neck, the exact curve between the lobes |
| Slotted screwdriver | Thickness and width of the tip (ISO 2380-1), length of the blade (ISO 2380-2) | Taper, handle |
| Cross-head screwdriver | Diameter and angle of the point, diameter of the shaft (ISO 8764-1) | Thickness of the wings, length, handle |
| Combination wrench | Opening, total length (of wrenches on the market. Inch sizes have the length of the metric wrench next to them) | Shape and thickness of both heads |
| Sockets: normal and deep, each also for impact wrenches | Opening, drives of 1/4, 3/8, 1/2 and 3/4 inch, and which sizes are common for each drive | Outer diameter and length follow common sockets |
| Ratchet, torque wrench | Drive | Everything else |
| Hammer | Weight of the head | Shape |

The openings have the nominal size without tolerances. The models are for showing, not for making tools.

## Adding a tool

1. Write its design in `src/tools/src`, and add it with its sizes to `tool_library.cpp`. Take sizes from a standard or measure a real tool, and write down here which.
2. Make the pictures, and look at them.
3. Run `instructor_tools_tests` and `instructor_desktop_tests`. They check every size.
