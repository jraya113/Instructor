"""The two assemblies in the startup pictures. They are our own designs, made only for these pictures.

Each function returns a list of Part. Lengths are in millimeters, Z points up. See make_startup_pictures.py.
"""
import math
from typing import NamedTuple

import cadquery as cq


class Part(NamedTuple):
    name: str
    shape: cq.Workplane
    material: str  # A key of MATERIALS in make_startup_pictures.py


COVER = 156  # The height of the cover above the floor in the gear unit


def around(radius, count, start=0.0):
    """Points on a circle."""
    return [(radius * math.cos(math.radians(start + 360 * k / count)), radius * math.sin(math.radians(start + 360 * k / count)))
            for k in range(count)]


def cylinder(radius, bottom, height, bore=0.0):
    sketch = cq.Workplane("XY").workplane(offset=bottom).circle(radius)
    return (sketch.circle(bore) if bore else sketch).extrude(height)


def gear(teeth, tip, root, bottom, width, bore):
    """A spur gear. Each tooth has straight flanks, which nobody can tell from real ones at this size."""
    points = []
    for k in range(teeth):
        for turn, radius in ((-0.29, root), (-0.13, tip), (0.13, tip), (0.29, root)):
            angle = 2 * math.pi * (k + turn) / teeth
            points.append((radius * math.cos(angle), radius * math.sin(angle)))
    body = cq.Workplane("XY").workplane(offset=bottom).polyline(points).close().extrude(width)
    ring = cylinder(root * 0.80, bottom + width - 3, 4).cut(cylinder(bore + 9, bottom + width - 3, 4))
    return body.cut(ring).cut(cylinder(bore, bottom - 1, width + 2))


def socket_screw(x, y, seat, size, length):
    """A screw with a hexagon socket, whose head sits on the height `seat`."""
    head = cylinder(size * 0.8, seat, size).faces(">Z").edges().fillet(size * 0.12)
    socket = cq.Workplane("XY").workplane(offset=seat + size * 0.45).polygon(6, size * 0.92).extrude(size)
    return head.cut(socket).union(cylinder(size / 2, seat - length, length + 1)).translate((x, y, 0))


def ball_bearing(outer, inner, bottom, width):
    """The rings with their seals left away, so that the balls show. Returns the rings and the balls."""
    middle, ball = (outer + inner) / 2, (outer - inner) * 0.29
    step = (outer - inner) * 0.27
    rings = cylinder(outer, bottom, width, outer - step).union(cylinder(inner + step, bottom, width, inner))
    rings = rings.faces("<Z or >Z").edges().chamfer(0.6)
    balls = cq.Workplane("XY").workplane(offset=bottom + width / 2).pushPoints(around(middle, 10)).sphere(ball)
    return rings, balls


def gear_unit():
    """Author: a gear unit whose parts hover above each other, as in the steps of an instruction."""
    holes = around(63, 6, 30)
    housing = cylinder(71, 0, 36)
    feet = [(83, 28 + 90 * k) for k in range(4)]  # Distance and angle
    for distance, angle in feet:
        foot = cylinder(13, 0, 12).translate((distance, 0, 0)).union(cq.Workplane("XY").box(distance - 40, 26, 12, centered=(False, True, False)).translate((40, 0, 0)))
        housing = housing.union(foot.rotate((0, 0, 0), (0, 0, 1), angle))
    housing = housing.cut(cylinder(55, 9, 40)).union(cylinder(27, 8, 12)).cut(cylinder(20, 9, 20)).cut(cylinder(13, -1, 20))
    housing = housing.cut(cq.Workplane("XY").workplane(offset=12).pushPoints(holes).circle(3).extrude(30))
    for distance, angle in feet:
        housing = housing.cut(cylinder(5.5, -1, 20).translate((distance, 0, 0)).rotate((0, 0, 0), (0, 0, 1), angle))

    lift = 50
    wheel = gear(32, 49, 42, lift, 17, 12)
    shaft = cylinder(12, lift - 24, 76).union(cylinder(16, lift + 17, 5)).faces(">Z or <Z").edges().chamfer(1.2)
    shaft = shaft.cut(cq.Workplane("XY").workplane(offset=lift + 30).center(12, 0).rect(6, 6).extrude(60))
    rings, balls = ball_bearing(25, 12.2, 108, 12)

    seat = COVER
    cover = cylinder(71, seat, 9).union(cylinder(33, seat, 17)).cut(cylinder(15, seat - 1, 30))
    cover = cover.cut(cylinder(25, seat - 1, 10)).faces(">Z").edges().chamfer(1.2)
    cover = cover.cut(cq.Workplane("XY").workplane(offset=seat - 1).pushPoints(holes).circle(3.4).extrude(12))
    screws = [Part(f"Screw {k + 1}", socket_screw(x, y, seat + 34, 7.5, 24), "black") for k, (x, y) in enumerate(holes)]
    return [Part("Housing", housing, "cast"), Part("Gear", wheel, "gold"), Part("Shaft", shaft, "steel"),
            Part("Bearing rings", rings, "steel"), Part("Bearing balls", balls, "chrome"), Part("Cover", cover, "blue"), *screws]


def shaft_support():
    """Operator: a shaft support, and the torque wrench that tightens its second screw."""
    plate = cq.Workplane("XY").box(190, 92, 12, centered=(True, True, False)).edges("|Z").fillet(8).faces(">Z").edges().chamfer(1)
    plate = plate.cut(cq.Workplane("XY").pushPoints([(x, y) for x in (-83, 83) for y in (-34, 34)]).circle(4.5).extrude(20))

    top, center = 12, 56
    block = cq.Workplane("XZ").rect(142, 15, centered=False).extrude(23, both=True).translate((-71, 0, top))
    block = block.union(cq.Workplane("XZ").center(0, center).circle(33).extrude(23, both=True))
    block = block.union(cq.Workplane("XZ").rect(66, center - top, centered=False).extrude(23, both=True).translate((-33, 0, top)))
    block = block.edges("|Z and (>X or <X)").fillet(9)
    block = block.cut(cq.Workplane("XZ").center(0, center).circle(23).extrude(40, both=True))
    block = block.faces("<Y or >Y").edges("%CIRCLE").chamfer(1)
    rings, balls = ball_bearing(23, 13, -8, 16)
    turned = [body.rotate((0, 0, 0), (1, 0, 0), 90).translate((0, -14, center)) for body in (rings, balls)]
    shaft = cylinder(13, -80, 150).faces("<Z or >Z").edges().chamfer(1.5).rotate((0, 0, 0), (1, 0, 0), 90).translate((0, 0, center))

    seat = top + 15
    screws = [Part(f"Screw {k + 1}", socket_screw(x, 0, seat, 11, 30), "black") for k, x in enumerate((-54, 54))]

    # The wrench lies along X before it is turned to its place. Its bit is in the socket of the second screw.
    bit = cq.Workplane("XY").workplane(offset=-5).polygon(6, 9.6).extrude(26)
    head = cylinder(12, 16, 16).faces("<Z").edges().chamfer(2).union(cylinder(20, 30, 17).faces("<Z or >Z").edges().fillet(3))
    head = head.union(cylinder(9, 47, 3))
    bar = cq.Workplane("YZ").center(0, 38.5).circle(6.5).extrude(72)
    ring = cq.Workplane("YZ").workplane(offset=68).center(0, 38.5).circle(10.5).extrude(16).faces("<X or >X").edges().chamfer(1.5)
    grip = cq.Workplane("YZ").workplane(offset=84).center(0, 38.5).circle(10).extrude(66).faces(">X").edges().fillet(5)
    for k in range(6):
        groove = cq.Workplane("YZ").workplane(offset=92 + 8 * k).center(0, 38.5).circle(12).circle(9).extrude(2.5)
        grip = grip.cut(groove)

    def placed(body):
        return body.rotate((0, 0, 0), (0, 0, 1), 76).translate((54, 0, seat + 11))

    return [Part("Base plate", plate, "steel"), Part("Block", block, "blue"), Part("Bearing rings", turned[0], "steel"),
            Part("Bearing balls", turned[1], "chrome"), Part("Shaft", shaft, "brushed"), *screws,
            Part("Bit", placed(bit), "black"), Part("Wrench", placed(head.union(bar)), "chrome"),
            Part("Scale", placed(ring), "gold"), Part("Grip", placed(grip), "rubber")]
