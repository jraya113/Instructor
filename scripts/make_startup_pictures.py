#!/usr/bin/env python3
"""Draws the pictures that Author and Operator show while they start, apps/shared/startup/*.jpg.

They follow the startup screens of Spark Designer and Spark Vault: on the left the logo and a drawing on blue, on the right
the same assembly as it looks in reality, and a golden seam with a spark between them. See docs/startup_screen.md.

    python scripts/make_startup_pictures.py [author|operator] [--draft]

Needs: pip install cadquery mitsuba pyoidn cairosvg pillow numpy, and the font Inter. --draft is faster and grainy.
This is a tool for the developers, and no part of the programs.
"""
import io
import math
import pathlib
import sys
import tempfile

import cairosvg
import mitsuba as mi
import numpy as np
import pyoidn
from PIL import Image

import make_icons as icons
import startup_models as models

mi.set_variant("llvm_ad_rgb")

FOLDER = pathlib.Path(__file__).resolve().parent.parent / "apps/shared/startup"
WIDTH, HEIGHT = 1640, 960  # Twice the size on the screen
FINE = 2  # The lines are drawn on a picture this many times larger.
SEAM_TOP, SEAM_BOTTOM = 1155, 1028  # Where the seam crosses the edges of the picture
LINE, OUTLINE = (0.94, 0.96, 1.0), (1.0, 0.90, 0.55)


def metal(color, roughness):
    return {"type": "principled", "base_color": {"type": "rgb", "value": color}, "metallic": 1.0, "roughness": roughness, "specular": 0.5}


def paint(color, roughness, coat=0.0):
    return {"type": "principled", "base_color": {"type": "rgb", "value": color}, "roughness": roughness, "specular": 0.5,
            "clearcoat": coat, "clearcoat_gloss": 0.9}


MATERIALS = {
    "cast": metal([0.55, 0.56, 0.58], 0.42),
    "steel": metal([0.74, 0.75, 0.77], 0.24),
    "brushed": metal([0.80, 0.81, 0.83], 0.18),
    "chrome": metal([0.86, 0.87, 0.89], 0.09),
    "gold": metal([0.95, 0.66, 0.22], 0.24),
    "blue": metal([0.02, 0.14, 0.62], 0.27),
    "black": metal([0.10, 0.10, 0.11], 0.33),
    "rubber": paint([0.015, 0.05, 0.22], 0.45, 0.4),
}


def unit(v):
    return np.asarray(v, float) / np.linalg.norm(v)


class Camera:
    """Looks at `target`, which appears at the pixel `center`. `scale` is the number of pixels for a millimeter there."""

    def __init__(self, target, turn, height, scale, center, distance=900.0):
        turn, height = math.radians(turn), math.radians(height)
        away = np.array([math.cos(turn) * math.cos(height), math.sin(turn) * math.cos(height), math.sin(height)])
        self.target, self.center, self.focal = np.asarray(target, float), center, distance * scale
        self.place = self.target + away * distance
        self.forward = -away
        self.right = unit(np.cross(self.forward, [0, 0, 1]))
        self.up = np.cross(self.right, self.forward)

    def pixel(self, point):
        seen = np.asarray(point, float) - self.place
        depth = seen @ self.forward
        return self.center[0] + self.focal * (seen @ self.right) / depth, self.center[1] - self.focal * (seen @ self.up) / depth

    def directions(self):
        """One ray through the middle of each pixel of the fine picture, row by row."""
        x, y = np.meshgrid((np.arange(WIDTH * FINE) + 0.5) / FINE - self.center[0], (np.arange(HEIGHT * FINE) + 0.5) / FINE - self.center[1])
        rays = self.forward * self.focal + x[..., None] * self.right - y[..., None] * self.up
        return (rays / np.linalg.norm(rays, axis=2, keepdims=True)).reshape(-1, 3)

    def sensor(self, samples):
        full = 4000  # The picture is a piece of a larger one, whose middle is the target.
        return {"type": "perspective", "fov": 2 * math.degrees(math.atan(full / 2 / self.focal)), "fov_axis": "x",
                "to_world": mi.ScalarTransform4f().look_at(origin=self.place.tolist(), target=self.target.tolist(), up=[0, 0, 1]),
                "sampler": {"type": "independent", "sample_count": samples},
                "film": {"type": "hdrfilm", "width": full, "height": full, "pixel_format": "rgb", "rfilter": {"type": "box"},
                         "crop_offset_x": full // 2 - self.center[0], "crop_offset_y": full // 2 - self.center[1],
                         "crop_width": WIDTH, "crop_height": HEIGHT}}


class Body:
    """The triangles of a part. `faces` has the number of the face of the CAD model for each triangle."""

    def __init__(self, part):
        points, normals, triangles, faces = [], [], [], []
        start = 0
        for number, face in enumerate(part.shape.val().Faces() if len(part.shape.vals()) == 1 else part.shape.combine().val().Faces()):
            vertices, corners = face.tessellate(0.05, 0.08)
            p = np.array([v.toTuple() for v in vertices])
            t = np.array(corners)
            # No corner is shared with another face, so that only smooth faces look round.
            across = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
            n = np.zeros_like(p)
            for k in range(3):
                np.add.at(n, t[:, k], across)
            points.append(p)
            normals.append(n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12))
            triangles.append(t + start)
            faces += [number] * len(t)
            start += len(p)
        self.faces = np.array(faces)
        self.material = part.material
        self.points, self.normals, self.triangles = np.concatenate(points), np.concatenate(normals), np.concatenate(triangles)
        self.name = part.name.replace(" ", "_")

    def save(self, folder):
        """Writes the triangles for the renderer, which reads them in this order."""
        corners = np.hstack([self.points, self.normals]).astype("<f4")
        triangles = np.empty(len(self.triangles), dtype=[("count", "u1"), ("corners", "<i4", 3)])
        triangles["count"], triangles["corners"] = 3, self.triangles
        head = "".join(f"property float {name}\n" for name in ("x", "y", "z", "nx", "ny", "nz"))
        text = (f"ply\nformat binary_little_endian 1.0\nelement vertex {len(corners)}\n{head}element face {len(triangles)}\n"
                "property list uchar int vertex_indices\nend_header\n")
        self.file = pathlib.Path(folder) / f"{self.name}.ply"
        self.file.write_bytes(text.encode() + corners.tobytes() + triangles.tobytes())

    def mesh(self):
        return {"type": "ply", "filename": str(self.file), "bsdf": {"type": "twosided", "bsdf": MATERIALS[self.material]}}


def lamp(place, target, width, height, strength, color=(1, 1, 1)):
    frame = mi.ScalarTransform4f().look_at(origin=place, target=target, up=[0, 0.01, 1]) @ mi.ScalarTransform4f().scale([width / 2, height / 2, 1])
    return {"type": "rectangle", "to_world": frame, "emitter": {"type": "area", "radiance": {"type": "rgb", "value": [strength * c for c in color]}}}


def photograph(bodies, camera, samples):
    """The assembly in a dark studio, as numbers from 0 to 1."""
    def at(right, away, up):  # As the camera sees it
        level = unit([camera.forward[0], camera.forward[1], 0])
        return (camera.target + right * camera.right + away * level + np.array([0, 0, up])).tolist()

    middle = camera.target.tolist()
    scene = mi.load_dict({
        "type": "scene",
        "integrator": {"type": "aov", "aovs": "albedo:albedo,normal:sh_normal", "inner": {"type": "path", "max_depth": 9}},
        "sensor": camera.sensor(samples),
        "floor": {"type": "rectangle", "to_world": mi.ScalarTransform4f().scale([6000, 6000, 1]), "bsdf": {**paint([0.010, 0.011, 0.014], 0.42), "specular": 0.25}},
        "around": {"type": "constant", "radiance": {"type": "rgb", "value": [0.05, 0.055, 0.07]}},
        "above": lamp(at(-60, 120, 620), middle, 520, 360, 1.9),
        "right": lamp(at(560, 120, 300), middle, 170, 620, 5.5, (1, 0.96, 0.9)),
        "behind": lamp(at(160, 620, 330), middle, 620, 130, 6.0, (0.75, 0.85, 1)),
        "front": lamp(at(330, -820, 260), middle, 420, 420, 1.3),
        **{body.name: body.mesh() for body in bodies},
    })
    passes = 8  # Small parts, because all samples at once need too much memory.
    total = sum(np.array(mi.render(scene, spp=max(1, samples // passes), seed=k), dtype=np.float32) for k in range(passes)) / passes
    clean = pyoidn.denoise(np.ascontiguousarray(total[..., :3]), albedo=np.ascontiguousarray(np.clip(total[..., 3:6], 0, 1)),
                           normal=np.ascontiguousarray(total[..., 6:9]), hdr=True)
    light = np.maximum(np.asarray(clean), 0) * 1.15
    light = light * (2.51 * light + 0.03) / (light * (2.43 * light + 0.59) + 0.14)  # A film curve, so that bright places keep their color
    return np.clip(light, 0, 1) ** (1 / 2.2)


def look(bodies, camera):
    """What each pixel of the fine picture shows: the part, the face of it, the distance and the direction of the surface."""
    scene = mi.load_dict({"type": "scene", **{f"b{k:03}": body.mesh() for k, body in enumerate(bodies)}}, optimize=False)  # Keeps the parts apart
    rays = camera.directions()
    hit = scene.ray_intersect(mi.Ray3f(mi.Point3f(camera.place.tolist()), mi.Vector3f(rays.T.astype(np.float32))))
    valid = np.array(hit.is_valid())
    distance = np.where(valid, np.array(hit.t), 1e5)
    triangle = np.array(hit.prim_index)
    normal = np.array(hit.sh_frame.n).T
    part = np.full(len(rays), -1)
    face = np.full(len(rays), -1)
    for shape in scene.shapes():
        here = valid & np.array(hit.shape == mi.ShapePtr(shape))
        number = int(shape.id()[1:])
        part[here], face[here] = number, bodies[number].faces[triangle[here]]
    # A ray can slip through between two triangles. Such a pixel gets what its neighbors on both sides show.
    lost = np.flatnonzero((part[:-2] == part[2:]) & (face[:-2] == face[2:]) & ((part[1:-1] != part[:-2]) | (face[1:-1] != face[:-2]))) + 1
    for values in (part, face, distance, normal):
        values[lost] = values[lost - 1]
    size = (HEIGHT * FINE, WIDTH * FINE)
    return part.reshape(size), face.reshape(size), distance.reshape(size), normal.reshape(*size, 3)


def edges(part, face, distance, normal):
    """Where lines belong: sharp edges, and outlines in front of something that is farther away."""
    sharp, outline = np.zeros(part.shape, bool), np.zeros(part.shape, bool)
    for axis in (0, 1):
        a = tuple(slice(None, -1) if k == axis else slice(None) for k in (0, 1))
        b = tuple(slice(1, None) if k == axis else slice(None) for k in (0, 1))
        bend = (normal[a] * normal[b]).sum(axis=2) < math.cos(math.radians(14))
        jump = np.abs(distance[a] - distance[b]) > 2.5
        other = part[a] != part[b]
        near = distance[a] <= distance[b]
        both = (other & jump, ~other & (jump | ((face[a] != face[b]) & bend)) | (other & ~jump))
        for found, result in zip(both, (outline, sharp)):
            result[a] |= found & near
            result[b] |= found & ~near
    return sharp, outline


def thick(mask, times):
    for _ in range(times):
        grown = mask.copy()
        grown[1:] |= mask[:-1]
        grown[:, 1:] |= mask[:, :-1]
        mask = grown
    return mask


def smaller(picture):
    shape = (HEIGHT, FINE, WIDTH, FINE) + picture.shape[2:]
    return picture.astype(np.float32).reshape(shape).mean(axis=(1, 3))


def blend(picture, color, amount):
    return picture + (np.asarray(color, np.float32) - picture) * amount[..., None]


def drawing(bodies, camera):
    """The assembly as a drawing on blue: white edges, pale yellow outlines, and faint lines for what is hidden."""
    def color(text):
        return np.array([int(text[k:k + 2], 16) for k in (1, 3, 5)], np.float32) / 255

    y, x = np.mgrid[0:HEIGHT, 0:WIDTH].astype(np.float32)
    down = (y / HEIGHT)[..., None]
    picture = color(icons.BLUE[0][1]) * (1 - down) + color(icons.BLUE[1][1]) * down
    fade = np.clip((x - 520) / 260, 0, 1)
    for every, strength in ((32, 0.05), (160, 0.10)):
        picture = blend(picture, (1, 1, 1), ((x % every < 1) | (y % every < 1)) * fade * strength)

    part, face, distance, normal = look(bodies, camera)
    seen = part >= 0
    light = np.clip(normal @ unit(camera.up * 0.9 - camera.right * 0.35 - camera.forward * 0.55), 0, 1)
    shade = np.array([0.08, 0.17, 0.52]) + light[..., None] * np.array([0.27, 0.35, 0.47])
    amount = smaller(seen * 0.80)
    filled = smaller(shade * seen[..., None]) / np.maximum(smaller(seen.astype(np.float32)), 1e-3)[..., None]
    picture = picture + (filled - picture) * amount[..., None]
    for body in bodies:
        alone = edges(*look([body], camera))
        picture = blend(picture, LINE, smaller(alone[0] | alone[1]) * 0.20)
    sharp, outline = edges(part, face, distance, normal)
    picture = blend(picture, LINE, np.clip(smaller(thick(sharp, 2)), 0, 1) * 0.95)
    return blend(picture, OUTLINE, np.clip(smaller(thick(outline, 2)), 0, 1))


def joined(left, right):
    """Both halves, with the glowing seam between them."""
    y, x = np.mgrid[0:HEIGHT, 0:WIDTH].astype(np.float32)
    along = SEAM_TOP + (SEAM_BOTTOM - SEAM_TOP) * y / HEIGHT
    away = (x - along) * math.cos(math.atan((SEAM_TOP - SEAM_BOTTOM) / HEIGHT))  # Negative on the blue side
    picture = left + (right - left) * np.clip(away + 0.5, 0, 1)[..., None]
    reach = np.where(away > 0, 34, 20)
    glow = np.exp(-np.abs(away) / reach) * 0.55 + np.exp(-np.abs(away) / 7) * 0.35
    picture = 1 - (1 - np.clip(picture, 0, 1)) * (1 - np.array([1.0, 0.72, 0.25]) * np.clip(glow, 0, 1)[..., None])
    return blend(picture, (1.0, 0.97, 0.82), np.clip(2.6 - np.abs(away), 0, 1))


def balloon(number, at, to):
    """The number of a step, and a line to its part that ends in a dot."""
    (x, y), (u, v) = at, to
    length = math.hypot(u - x, v - y)
    sx, sy = x + (u - x) * 25 / length, y + (v - y) * 25 / length
    sign = (f'<path d="M{x - 10} {y + 1} L{x - 2.5} {y + 8.5} L{x + 11} {y - 8}" fill="none" stroke="#ffd23f" stroke-width="5" '
            'stroke-linecap="round" stroke-linejoin="round"/>' if number == "check" else
            f'<text x="{x}" y="{y + 9}" text-anchor="middle" font-family="Inter" font-weight="600" font-size="25" fill="#ffffff">{number}</text>')
    return (f'<path d="M{sx:.1f} {sy:.1f} L{u:.1f} {v:.1f}" stroke="#dfe8ff" stroke-width="2"/><circle cx="{u:.1f}" cy="{v:.1f}" r="4.5" fill="#dfe8ff"/>'
            f'<circle cx="{x}" cy="{y}" r="24" fill="#1d3fb8" stroke="#dfe8ff" stroke-width="2.5"/>{sign}')


def dashes(camera, start, end):
    """The way of a part to its place, on the blue half only."""
    (a, b), (c, d) = camera.pixel(start), camera.pixel(end)
    return f'<path d="M{a:.1f} {b:.1f} L{c:.1f} {d:.1f}" stroke="#dfe8ff" stroke-width="2" stroke-dasharray="14 6 3 6" opacity="0.8"/>'


def lettering(symbol, notes, seam_spark):
    """The symbol of the program, the name below it, and the notes in the drawing."""
    name, width = icons.name()
    y = seam_spark
    x = SEAM_TOP + (SEAM_BOTTOM - SEAM_TOP) * y / HEIGHT
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {HEIGHT}" width="{WIDTH}" height="{HEIGHT}">'
           f'<defs>{icons.gradient("gold", icons.GOLD, -100, 100)}{icons.gradient("letters", icons.GOLD, 0, 100)}'
           '<filter id="soft" x="-20%" y="-20%" width="140%" height="140%"><feGaussianBlur stdDeviation="7"/></filter></defs>'
           f'{notes}<g transform="translate(181 232) scale(1.42)">{icons.clipboard(False)}{icons.DRAWINGS[symbol](False)}</g>'
           f'<g transform="translate(70 414) scale({500 / width:.4f})">{name}</g>'
           f'{icons.spark(x, y, [s * r for s in (82,) for r in (1, 0.3, 0.55, 0.3)] * 4, 15, 0)}</svg>')
    return np.asarray(Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg.encode()))).convert("RGBA"), np.float32) / 255


def author_scene():
    camera = Camera(target=(0, 0, 98), turn=-62, height=25, scale=3.45, center=(1065, 480))
    at = camera.pixel
    notes = "".join(dashes(camera, (x, y, models.COVER), (x, y, 36)) for x, y in models.around(63, 6, 30) if at((x, y, 100))[0] < 1000 and np.array([x, y, 0]) @ camera.forward < 20)
    side = -camera.right  # Towards the blue half
    for number, place, radius, height in ((1, (690, 800), 64, 18), (2, (690, 620), 44, 58), (3, (690, 455), 24, 114), (4, (690, 300), 66, models.COVER + 5)):
        notes += balloon(number, place, at(side * radius - camera.forward * [1, 1, 0] * 12 + np.array([0, 0, height])))
    x, y = min(models.around(63, 6, 30), key=lambda place: at((*place, 0))[0])
    notes += balloon(5, (690, 160), at((x, y, models.COVER + 38)))
    return models.gear_unit(), camera, notes, 120


def operator_scene():
    camera = Camera(target=(8, 0, 46), turn=-62, height=30, scale=3.9, center=(1050, 530))
    at = camera.pixel
    notes = balloon("check", (700, 320), at((-54, 0, 36)))
    return models.shaft_support(), camera, notes, 120


SCENES = {"author": author_scene, "operator": operator_scene}


def make(name, samples):
    parts, camera, notes, seam_spark = SCENES[name]()
    bodies = [Body(part) for part in parts]
    with tempfile.TemporaryDirectory() as folder:
        for body in bodies:
            body.save(folder)
        picture = joined(drawing(bodies, camera), photograph(bodies, camera, samples))
    top = lettering(name, notes, seam_spark)
    picture = picture * (1 - top[..., 3:]) + top[..., :3] * top[..., 3:]
    FOLDER.mkdir(exist_ok=True)
    Image.fromarray((np.clip(picture, 0, 1) * 255 + 0.5).astype(np.uint8)).save(FOLDER / f"{name}.jpg", quality=92, subsampling=0, optimize=True)


if __name__ == "__main__":
    wanted = [name for name in SCENES if name in sys.argv[1:]] or list(SCENES)
    for scene in wanted:
        make(scene, 32 if "--draft" in sys.argv else 1024)
