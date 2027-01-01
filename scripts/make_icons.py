#!/usr/bin/env python3
"""Draws the logo of Spark Assembler, the icons of it, Author and Operator, and the side picture of the Windows installer.

They belong to the family of Spark Designer and Spark Vault: gold on royal blue with a dark edge, and a white spark. The
logo has SPARK with a spark in its A, above the name of the program. The letters, the spark and the colors are those of
scripts/make_logo.py in the repository of Spark Designer, which has the same owner. So change them there first.

All icons show a clipboard with a clamp. Its content tells them apart: steps for Spark Assembler as a whole, a pencil for
Author, a check mark for Operator. Icons below 56 pixels have fewer and thicker lines.

    python scripts/make_icons.py          writes the SVG files in packaging/icons, and the icon in the browser viewer
    python scripts/make_icons.py --all    also makes the ICO and BMP files. Needs: pip install cairosvg pillow
"""
import base64
import io
import math
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
FOLDER = ROOT / "packaging" / "icons"
PAGE = ROOT / "apps/browser/viewer/index.html"

# The colors of Spark Designer's logo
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


def spark(x, y, lengths, between, edge):
    """A white spark with a ray for each length, upwards first, and a dark edge. `between` is the depth of the notches."""
    points = []
    for k, length in enumerate(lengths):
        for reach, turn in ((length, k), (between, k + 0.5)):
            angle = turn * 2 * math.pi / len(lengths)
            points.append((x + reach * math.sin(angle), y - reach * math.cos(angle)))
    path = polygon(points)
    return (f'<path d="{path}" fill="{EDGE}" stroke="{EDGE}" stroke-width="{edge}" stroke-linejoin="round"/>'
            f'<path d="{path}" fill="#ffffff"/>')


def icon_spark(x, y, size, small):
    """The spark of Spark Designer's cube: long rays up, down and to the sides. In small icons only those."""
    if small:
        return spark(x, y, [size] * 4, size * 0.3, 6)
    return spark(x, y, [size * r for r in (1, 0.37, 0.59, 0.37)] * 4, size * 0.18, 4)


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
                + icon_spark(-34, 11, 36, True))
    dots = "".join(f'<circle cx="-40" cy="{y}" r="12" fill="{BRIGHT}"/>' for y in (-38, 58))
    return line("M-40 -38 V58", 5, "#e9a90c") + dots + line("M-12 -38 H44 M10 10 H44 M-12 58 H44", 11) + icon_spark(-40, 10, 44, False)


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
    return text + f'<g transform="translate(-22 56) rotate(42)">{drawn}</g>' + icon_spark(-24, 54, 36 if small else 48, small)


def check(small):
    """A done step: a large check mark that ends in the sparks."""
    if small:
        return edged("M-40 14 L-10 46 L58 -36", 23, 6) + icon_spark(-10, 46, 34, True)
    return edged("M-42 14 L-10 48 L70 -48", 20) + icon_spark(-10, 48, 50, False)


DRAWINGS = {"instructor": steps, "author": pencil, "operator": check}


def icon(drawing, small=False):
    scale = 4.2 if small else 3.8
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024">'
            f'<defs>{gradient("gold", GOLD, -100, 100)}{gradient("blue", BLUE, 0, 1024)}</defs>'
            f'<rect width="1024" height="1024" rx="184" fill="{SMALL_BLUE if small else "url(#blue)"}"/>'
            f'<g transform="translate(512 {524 if small else 526}) scale({scale})">'
            f"{clipboard(small)}{drawing(small)}</g></svg>\n")


# The letters of the logo on a height of 100: (advance, thick lines, filled shapes, where the lines end and in which direction)
STROKE = 22
LETTERS = {
    "S": (72, "M61 28 C57 16 48 11 36.5 11 C22 11 12.5 18.5 12.5 30 C12.5 43 24 46.5 36.5 49.5 C50 52.7 61.5 57 61.5 70 "
              "C61.5 82 51 89 36.5 89 C22 89 12 83.5 8.5 71", "", [(61, 28, 0.316, 0.949), (8.5, 71, -0.270, -0.963)]),
    "P": (70, "M11 100 V11 H38 A21.5 21.5 0 0 1 38 54 H11", "", [(11, 100, 0, 1)]),
    "A": (88, "", "M31 0 H57 L89 100 H65 L59.5 82 H28.5 L23 100 H-1 Z M44 27 L34.5 62 H53.5 Z", []),
    "R": (76, "M11 100 V11 H38 A21.5 21.5 0 0 1 38 54 H11", "M27 58 L51 54 L77 100 H51 Z", [(11, 100, 0, 1)]),
    "K": (82, "M11 0 V100", "M20 47 L54 0 H81 L47 45 L84 100 H57 L32.5 63 L20 79 Z", [(11, 0, 0, -1), (11, 100, 0, 1)]),
    "E": (66, "", "M0 0 H60 V22 H22 V39 H54 V60 H22 V78 H61 V100 H0 Z", []),
    "L": (58, "", "M0 0 H22 V78 H58 V100 H0 Z", []),
    # Spark Designer's name does not have these two.
    "M": (98, "", "M0 0 H27 L49 54 L71 0 H98 V100 H76 V45 L58 88 H40 L22 45 V100 H0 Z", []),
    "B": (74, "M11 11 H38 A18.5 18.5 0 0 1 38 48 H42 A20.5 20.5 0 0 1 42 89 H11 Z M11 48 H38", "", []),
}
# The space after each letter, in SPARK and in the name of the program
BRAND_GAPS = {"S": 16, "P": 1, "A": 12, "R": 13}
PROGRAM_GAPS = {"A": 9, "S": 13, "E": 14, "M": 15, "B": 14, "L": 11}
BRAND = 0.74  # SPARK is the brand, and smaller than the name of the program below it.
NAME_HEIGHT = 100 * BRAND + 26 + 100


def letters(text, gaps):
    """A word in gold letters with dark edges, and its width."""
    x, back, front = 0, "", ""
    for letter in text:
        advance, lines, shape, ends = LETTERS[letter]
        edge = gold = ""
        if lines:
            edge += f'<path d="{lines}" fill="none" stroke="{EDGE}" stroke-width="{STROKE + 5}"/>'
            gold += f'<path d="{lines}" fill="none" stroke="url(#letters)" stroke-width="{STROKE}"/>'
        for ex, ey, dx, dy in ends:
            edge += f'<path d="M{ex} {ey} L{ex + 2.5 * dx:.2f} {ey + 2.5 * dy:.2f}" stroke="{EDGE}" stroke-width="{STROKE + 5}"/>'
        if shape:
            edge += f'<path d="{shape}" fill="{EDGE}" stroke="{EDGE}" stroke-width="5" fill-rule="evenodd"/>'
            gold += f'<path d="{shape}" fill="url(#letters)" fill-rule="evenodd"/>'
        back += f'<g transform="translate({x} 0)">{edge}</g>'
        front += f'<g transform="translate({x} 0)">{gold}</g>'
        width = x + advance
        x = width + gaps.get(letter, 0)
    return back + front, width


def name():
    """SPARK with a spark in its A, above ASSEMBLER. Also the width."""
    brand, _ = letters("SPARK", BRAND_GAPS)
    program, width = letters("ASSEMBLER", PROGRAM_GAPS)
    middle_of_a = 72 + BRAND_GAPS["S"] + 70 + BRAND_GAPS["P"] + 44
    return (f'<g transform="translate(1 0) scale({BRAND})">{brand}{spark(middle_of_a, 51, [41, 13, 23, 13] * 4, 6.5, 4)}</g>'
            f'<g transform="translate(0 {NAME_HEIGHT - 100:g})">{program}</g>', width)


def logo():
    body, width = name()
    w, h = width + 78, round(NAME_HEIGHT + 60)
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}">'
            f'<defs>{gradient("letters", GOLD, 0, 100)}{gradient("blue", BLUE, 0, h)}</defs>'
            f'<rect width="{w}" height="{h}" rx="18" fill="url(#blue)"/><g transform="translate(36 30)">{body}</g></svg>\n')


def setup_side():
    """The picture on the left of the installer: the clipboard above, the name below, and then the two programs."""
    def placed(drawing, x, y, scale):
        return f'<g transform="translate({x} {y}) scale({scale})">{clipboard(False)}{drawing(False)}</g>'

    body, width = name()
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 328 628" width="328" height="628">'
            f'<defs>{gradient("gold", GOLD, -100, 100)}{gradient("letters", GOLD, 0, 100)}{gradient("blue", BLUE, 0, 628)}</defs>'
            '<rect width="328" height="628" fill="url(#blue)"/>'
            f'{placed(steps, 164, 166, 1.15)}<g transform="translate(20 316) scale({280 / width:.4f})">{body}</g>'
            f'{placed(pencil, 106, 520, 0.42)}{placed(check, 222, 520, 0.42)}</svg>\n')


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
    files = {"logo": logo(), "setup-side": setup_side()}
    for key, content in DRAWINGS.items():
        files[key], files[f"{key}-small"] = icon(content), icon(content, small=True)
    for key, svg in files.items():
        (FOLDER / f"{key}.svg").write_text(svg, encoding="utf-8", newline="\n")
    put_into_viewer(files["instructor-small"])
    if "--all" in sys.argv:
        make_pictures()
