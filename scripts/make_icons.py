#!/usr/bin/env python3
"""Draws the icons of Spark Assembler, Author and Operator, and the side picture of the Windows installer.

They belong to the family of Spark3D and Spark Vault: gold on royal blue with a dark edge, and a white burst of sparks.
All three show a clipboard with a clamp. Its content tells them apart: steps for Spark Assembler as a whole, a pencil for
Author, a check mark for Operator. Icons below 56 pixels have fewer and thicker lines.

    python scripts/make_icons.py          writes the SVG files in packaging/icons, and the icon in the browser viewer
    python scripts/make_icons.py --all    also makes the ICO and BMP files. Needs: pip install cairosvg pillow
"""
import base64
import io
import math
import pathlib
import random
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
FOLDER = ROOT / "packaging" / "icons"
PAGE = ROOT / "apps/browser/viewer/index.html"

# The colors of Spark3D's logo
GOLD = [(0, "#fff3b8"), (0.30, "#ffd23f"), (0.52, "#e9a90c"), (0.60, "#ffdb5c"), (1, "#c98a00")]
BLUE = [(0, "#2f5fe8"), (1, "#1a3aae")]
EDGE = "#0c1f66"
SMALL_BLUE = "#2450cc"
BRIGHT = "#ffe27a"

SMALL_SIZES = (16, 20, 24, 32, 40, 48)
LARGE_SIZES = (64, 128, 256)


def gradient(name, stops, top, bottom):
    inner = "".join(f'<stop offset="{o}" stop-color="{c}"/>' for o, c in stops)
    return (f'<linearGradient id="{name}" gradientUnits="userSpaceOnUse" x1="0" y1="{top}" x2="0" y2="{bottom}">'
            f"{inner}</linearGradient>")


def polygon(points):
    return "M" + " L".join(f"{x:.2f} {y:.2f}" for x, y in points) + " Z"


def line(path, width, color="url(#gold)"):
    return (f'<path d="{path}" fill="none" stroke="{color}" stroke-width="{width}" '
            'stroke-linecap="round" stroke-linejoin="round"/>')


def edged(path, width, edge=5):
    """A gold line on a wider dark one."""
    return line(path, width + 2 * edge, EDGE) + line(path, width)


def burst(x, y, size, small):
    """The sparks: a star with uneven rays, or a plain star with four points in small icons."""
    if small:
        q = size * 0.17
        star = [(x, y - size), (x + q, y - q), (x + size, y), (x + q, y + q),
                (x, y + size), (x - q, y + q), (x - size, y), (x - q, y - q)]
        return f'<path d="{polygon(star)}" fill="#ffffff"/>'

    chance = random.Random(7)  # Always the same rays

    def rays(count, radius, thickness):
        points = []
        for k in range(count):
            turn, half = 2 * math.pi * k / count - math.pi / 2, math.pi / count
            reach = radius * (0.6 if k % 2 else 1) * (0.85 + 0.3 * chance.random())
            points += [(x + reach * math.cos(turn), y + reach * math.sin(turn)),
                       (x + radius * thickness * math.cos(turn + half), y + radius * thickness * math.sin(turn + half))]
        return polygon(points)

    outer, inner = rays(24, size, 0.2), rays(12, size * 0.56, 0.25)
    return (f'<path d="{outer}" fill="{EDGE}" stroke="{EDGE}" stroke-width="5" stroke-linejoin="round"/>'
            f'<path d="{outer}" fill="{BRIGHT}"/><path d="{inner}" fill="#ffffff"/>')


def clipboard(small):
    """150 wide and 200 high around the middle, drawn like the door of Spark Vault's safe."""
    width = 16 if small else 11
    board = 'x="-74" y="-82" width="148" height="176" rx="24" fill="none"'
    clamp = 'x="-34" y="-102" width="68" height="36" rx="10"'
    return (f'<rect {board} stroke="{EDGE}" stroke-width="{width + 5}"/>'
            f'<rect {board} stroke="url(#gold)" stroke-width="{width}"/>'
            f'<rect {clamp} fill="{BRIGHT}" stroke="{EDGE}" stroke-width="5"/>')


def steps(small):
    """Three steps below each other. The sparks are at the one that is being worked on."""
    if small:
        return (line("M-8 -32 H42 M-8 54 H42", 17) + line("M8 11 H42", 17)
                + f'<circle cx="-38" cy="-32" r="12" fill="{BRIGHT}"/><circle cx="-38" cy="54" r="12" fill="{BRIGHT}"/>'
                + burst(-34, 11, 36, True))
    dots = "".join(f'<circle cx="-40" cy="{y}" r="12" fill="{BRIGHT}"/>' for y in (-38, 58))
    return line("M-40 -38 V58", 5, "#e9a90c") + dots + line("M-12 -38 H44 M10 10 H44 M-12 58 H44", 11) + burst(-38, 10, 33, False)


def pencil(small):
    """A pencil that writes the steps, with the sparks at its point."""
    wide = 17 if small else 14
    # Drawn upright with the point at 0, then turned to the upper right.
    body = polygon([(0, 0), (wide, -34), (wide, -138), (-wide, -138), (-wide, -34)])
    drawn = (f'<path d="{body}" fill="{EDGE}" stroke="{EDGE}" stroke-width="13" stroke-linejoin="round"/>'
             f'<path d="{body}" fill="url(#gold)"/>'
             f'<path d="{polygon([(0, 0), (wide, -34), (-wide, -34)])}" fill="#fff3b8"/>'
             f'<path d="{polygon([(wide, -112), (wide, -138), (-wide, -138), (-wide, -112)])}" fill="#fff3b8"/>')
    if not small:
        drawn += line("M0 -40 V-108", 3, "#c98a00") + line(f"M{-wide} -112 H{wide}", 4, EDGE)
    text = "" if small else line("M-44 -36 H8 M-44 -6 H-14", 11)
    return text + f'<g transform="translate(-22 56) rotate(42)">{drawn}</g>' + burst(-24, 54, 34 if small else 38, small)


def check(small):
    """A done step: a large check mark that ends in the sparks."""
    if small:
        return edged("M-40 14 L-10 46 L58 -36", 23, 6) + burst(-10, 46, 30, True)
    return edged("M-42 14 L-10 48 L70 -48", 20) + burst(-10, 48, 40, False)


DRAWINGS = {"instructor": steps, "author": pencil, "operator": check}


def icon(drawing, small=False):
    scale = 4.2 if small else 3.8
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024">'
            f'<defs>{gradient("gold", GOLD, -100, 100)}{gradient("blue", BLUE, 0, 1024)}</defs>'
            f'<rect width="1024" height="1024" rx="184" fill="{SMALL_BLUE if small else "url(#blue)"}"/>'
            f'<g transform="translate(512 {524 if small else 526}) scale({scale})">'
            f"{clipboard(small)}{drawing(small)}</g></svg>\n")


def setup_side():
    """The picture on the left of the installer: Spark Assembler's clipboard above, those of the two programs below."""
    def placed(drawing, x, y, scale):
        return f'<g transform="translate({x} {y}) scale({scale})">{clipboard(False)}{drawing(False)}</g>'

    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 328 628" width="328" height="628">'
            f'<defs>{gradient("gold", GOLD, -100, 100)}{gradient("blue", BLUE, 0, 628)}</defs>'
            '<rect width="328" height="628" fill="url(#blue)"/>'
            f'{placed(steps, 164, 200, 1.25)}{placed(pencil, 94, 470, 0.6)}{placed(check, 234, 470, 0.6)}</svg>\n')


def ico(pictures):
    """A Windows icon file with one PNG picture for each size."""
    place = 6 + 16 * len(pictures)
    entries, data = b"", b""
    for size, png in pictures:
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(png), place + len(data))
        data += png
    return struct.pack("<HHH", 0, 1, len(pictures)) + entries + data


def put_into_viewer(svg):
    """A published instruction can be one single file, so the icon is part of the page."""
    link = f'<link rel="icon" href="data:image/svg+xml;base64,{base64.b64encode(svg.strip().encode()).decode()}">'
    page = re.sub(r'<link rel="icon"[^>]*>\n', "", PAGE.read_text(encoding="utf-8"))
    page = re.sub(r"<title>.*?</title>\n", lambda title: title[0] + link + "\n", page, count=1)
    PAGE.write_text(page, encoding="utf-8", newline="\n")


def make_pictures():
    import cairosvg
    from PIL import Image

    def png(name, width):
        return cairosvg.svg2png(bytestring=(FOLDER / f"{name}.svg").read_bytes(), output_width=width)

    for name in DRAWINGS:
        pictures = [(s, png(f"{name}-small", s)) for s in SMALL_SIZES] + [(s, png(name, s)) for s in LARGE_SIZES]
        (FOLDER / f"{name}.ico").write_bytes(ico(pictures))
    side = Image.open(io.BytesIO(png("setup-side", 328))).convert("RGB")
    side.quantize(256).save(FOLDER / "setup-side.bmp")


if __name__ == "__main__":
    FOLDER.mkdir(exist_ok=True)
    files = {"setup-side": setup_side()}
    for key, content in DRAWINGS.items():
        files[key], files[f"{key}-small"] = icon(content), icon(content, small=True)
    for key, svg in files.items():
        (FOLDER / f"{key}.svg").write_text(svg, encoding="utf-8", newline="\n")
    put_into_viewer(files["instructor-small"])
    if "--all" in sys.argv:
        make_pictures()
