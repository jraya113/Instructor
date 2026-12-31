# Shaded with edges

All 3D views draw parts shaded, with dark lines on them, as CAD programs do. Without the lines, nobody can tell a pale part from the light background, or two parts of the same color from each other.

| Line | Where | How it is drawn |
| --- | --- | --- |
| Edge | Where the surface turns by more than 40 degrees or ends (`core::SharpEdgesOf`). Not inside a smooth face, where coarse triangles can turn as much | As a line |
| Outline | Around round faces, such as those of shafts, balls and cables. They have no edge where they turn away from the user | The back of the part is drawn once more in the color of the line, 1.5 pixels larger on the screen. So only a rim of it is seen. The graphics card does this, and the lines follow when the view turns |

`src/viewer/src/part_lines.cpp` draws them in Author, Operator, the PDF and the pictures for AI programs. `apps/browser/viewer/part_lines.js` does the same for browsers. Keep the numbers in both alike.

- **Width:** 1.5 pixels of an ordinary screen. On a screen with small pixels, such as that of a tablet, the lines have more pixels, so that they look the same (`ModelView::SetPixelRatio`).
- **Color:** a dark shade of the color of the part. Nearly black parts have light lines.
- **See-through parts** have pale edges and no outline, because it would shine through them.
- **Parts that bend** keep their lines, which bend with them.
- **Parts without round faces** have no outline, which saves time in large models.
- **Thin sheets** and meshes with gaps are not closed. Their outline is moved back a little, or it would cover the back of the sheet.

Author sends the edges to browsers with the meshes. Finding them there would take a tablet too long. The outline needs no data of its own.
