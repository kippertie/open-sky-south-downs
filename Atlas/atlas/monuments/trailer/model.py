"""Compact original sailplane transport trailers with terrain-fitted running gear."""

from __future__ import annotations

from dataclasses import dataclass
from math import cos, sin, tau
import zlib

from .. import members
from ..model import CLOSE, LOCAL, RENDER, TREE, ZINC, tone


SHELLS = (
    ((212, 214, 205), (196, 202, 198), (110, 124, 125)),
    ((211, 208, 192), (197, 192, 177), (129, 127, 114)),
    ((211, 218, 216), (153, 172, 181), (74, 116, 140)),
    ((192, 202, 193), (154, 167, 160), (101, 124, 112)),
    ((210, 215, 209), (181, 189, 191), (90, 102, 114)),
    ((219, 213, 195), (193, 198, 184), (118, 121, 106)),
    ((199, 207, 208), (173, 184, 187), (115, 127, 129)),
    ((219, 222, 211), (200, 204, 195), (145, 102, 92)),
)
DARK = (71, 75, 74)
RUBBER = (61, 66, 65)
GASKET = (88, 91, 88)
STEEL = (138, 149, 148)
RIM = (172, 177, 175)
RED = (165, 58, 45)
AMBER = (172, 115, 62)


@dataclass
class Pose:
    x: float
    y: float
    c: float
    s: float
    z: float
    along: float
    across: float

    def xy(self, u, v):
        return self.x + u * self.c - v * self.s, self.y + u * self.s + v * self.c

    def p(self, u, v, w):
        x, y = self.xy(u, v)
        return x, y, self.z + u * self.along + v * self.across + w


def ground_pose(body, ground):
    c, s = cos(body.angle), sin(body.angle)

    def level(u, v):
        return ground.mesh(body.x + u * c - v * s, body.y + u * s + v * c)

    a = .35 * body.length
    along = (level(a, 0.) - level(-a, 0.)) / (2. * a)
    across = (level(.48, .65 * body.width) - level(.48, -.65 * body.width)) / (1.3 * body.width)
    if abs(along) > .165 or abs(across) > .195:
        return None
    z = .5 * (level(.48, -.53 * body.width) + level(.48, .53 * body.width)) - .48 * along
    if body.observed_ground_odn is not None and abs(z - body.observed_ground_odn) > .92:
        return None
    if body.observed_grade is not None and max(abs(along - body.observed_grade[0]),
                                                abs(across - body.observed_grade[1])) > .14:
        return None
    potential = Pose(body.x, body.y, c, s, z, along, across)
    samples = [(u, v, level(u, v)) for u in (-.45 * body.length, 0., .45 * body.length)
               for v in (-.45 * body.width, 0., .45 * body.width)]
    residual = max(abs(h - potential.p(u, v, 0.)[2]) for u, v, h in samples)
    if residual > .45:
        return None
    return potential, residual


def envelope_sections(body, variation):
    length, broad = body.length, body.width - .12
    crown = body.height
    shoulders = variation % 3
    if shoulders == 0:
        yz = ((-.37, 0.), (.37, 0.), (.46, .09), (.50, .47), (.47, .73),
              (.31, .955), (.16, 1.), (-.16, 1.), (-.31, .955), (-.47, .73), (-.50, .47), (-.46, .09))
    elif shoulders == 1:
        yz = ((-.39, 0.), (.39, 0.), (.48, .095), (.5, .42), (.485, .78),
              (.39, .94), (.24, 1.), (-.24, 1.), (-.39, .94), (-.485, .78), (-.5, .42), (-.48, .095))
    else:
        yz = ((-.37, 0.), (.37, 0.), (.43, .06), (.48, .39), (.49, .71),
              (.365, .96), (.23, 1.), (-.23, 1.), (-.365, .96), (-.49, .71), (-.48, .39), (-.43, .06))
    sheet = ((-.50, .913, .941, .43), (-.475, .976, .994, .42), (-.40, 1., 1., .42),
             (.10, .985, .987, .42), (.242, .889, .91, .427),
             (.356, .666, .755, .439), (.437, .467, .587, .449), (.495, .23, .38, .459))
    ends = []
    for u, w, h, low in sheet:
        ends.append([(length * u, broad * w * v, low + (crown - low) * h * z) for v, z in yz])
    return ends


def plating(model, frame, sections, shell, side, accent):
    for a, b in zip(sections, sections[1:]):
        for i, j in enumerate(range(1, len(a) + 1)):
            k = j % len(a)
            stop = shell if i in (4, 5, 6, 7, 8) else side if i not in (0, 1, 10, 11) else tone(side, .63)
            if i in (2, 9):
                stop = tone(side, .87)
            model.face([frame.p(*a[i]), frame.p(*a[k]), frame.p(*b[k]), frame.p(*b[i])],
                        stop, RENDER, LOCAL, scale=4.8)
    model.face([frame.p(*p) for p in sections[0][::-1]], tone(side, .94), RENDER, LOCAL)
    model.face([frame.p(*p) for p in sections[-1]], shell, RENDER, LOCAL)
    # Small colour variation lives in the joinery and fittings.
    for side_sign in (-1., 1.):
        shell_side = side_sign
        for i in range(1, len(sections) - 1):
            a, b = sections[i], sections[i + 1]
            offset = 3 if shell_side > 0 else 10
            aa, bb = a[offset], b[offset]
            panel = [frame.p(aa[0], aa[1] + .016 * shell_side, aa[2] - .09),
                     frame.p(bb[0], bb[1] + .016 * shell_side, bb[2] - .09),
                     frame.p(bb[0], bb[1] + .018 * shell_side, bb[2] - .040),
                     frame.p(aa[0], aa[1] + .018 * shell_side, aa[2] - .040)]
            model.face(panel if shell_side < 0 else panel[::-1], tone(accent, .88), RENDER, CLOSE)


def member(model, frame, a, b, breadth, colour, depth=None, sides=4, cap=False):
    members.beam(model, frame.p(*a), frame.p(*b), breadth, colour,
                 d=depth, sides=sides, lod=CLOSE, tile=ZINC, cap=cap)


def car_wheel(model, frame, ground, u, v, variation):
    x, y = frame.xy(u, v)
    altitude = ground.mesh(x, y)
    radius = .238 + .012 * (variation % 3)
    rz = altitude - frame.p(u, v, 0.)[2] + radius - .021
    sign = 1. if v > 0. else -1.
    section = ((-.113, radius * .90), (-.09, radius), (.09, radius), (.112, radius * .87))
    rings = []
    for dv, r in section:
        ring = [(u + r * cos(j * tau / 12), v + dv, rz + r * sin(j * tau / 12)) for j in range(12)]
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for j in range(12):
            k = (j + 1) % 12
            model.face([frame.p(*a[j]), frame.p(*b[j]), frame.p(*b[k]), frame.p(*a[k])], RUBBER, RENDER, CLOSE)
    model.face([frame.p(*p) for p in rings[0]], DARK, RENDER, CLOSE)
    model.face([frame.p(*p) for p in rings[-1][::-1]], DARK, RENDER, CLOSE)
    outside = v + sign * .121
    member(model, frame, (u, outside - .012 * sign, rz), (u, outside + .039 * sign, rz), .284, RIM,
           depth=.284, sides=10, cap=True)
    member(model, frame, (u, outside + .039 * sign, rz), (u, outside + .072 * sign, rz), .097,
           tone(STEEL, .81), depth=.097, sides=8, cap=True)
    return rz


def guards(model, frame, u, v, rz, tint):
    sign = 1. if v > 0. else -1.
    step = .295
    for i in range(8):
        a, b = pi_phase(i), pi_phase(i + 1)
        q = (u + step * cos(a), rz + step * sin(a))
        r = (u + step * cos(b), rz + step * sin(b))
        outer, inner = v + sign * .205, v - sign * .068
        model.face([frame.p(q[0], outer, q[1]), frame.p(r[0], outer, r[1]),
                    frame.p(r[0], inner, r[1]), frame.p(q[0], inner, q[1])], tint, RENDER, CLOSE)
        model.face([frame.p(q[0], outer, q[1] - .044), frame.p(r[0], outer, r[1] - .044),
                    frame.p(r[0], outer, r[1]), frame.p(q[0], outer, q[1])],
                   tone(tint, .84), RENDER, CLOSE)


def pi_phase(i):
    return .47 + i * 2.23 / 8.


def tail(model, frame, body, palette):
    length, width, h = body.length, body.width, body.height
    rear = -.50 * length - .048
    shell, side, accent = palette
    # Raised perimeter and small hinges give the rear loading door depth.
    outline = [(-.37, .49), (.37, .49), (.407, h * .72), (.28, h * .93),
               (-.28, h * .93), (-.407, h * .72)]
    pts = [(rear, y * width, z) for y, z in outline]
    for a, b in zip(pts, pts[1:] + pts[:1]):
        member(model, frame, a, b, .056, GASKET, depth=.052)
    member(model, frame, (rear - .035, -.41 * width, .45), (rear - .035, .41 * width, .45),
           .085, tone(STEEL, .76), depth=.115)
    for sign in (-1., 1.):
        y = sign * .38 * width
        member(model, frame, (rear - .044, y - .09, .53), (rear - .044, y + .09, .53), .112, RED,
               depth=.076, sides=4, cap=True)
        member(model, frame, (rear - .08, y, .56), (rear - .095, y, .56), .075, AMBER, depth=.075)
        hinge = sign * .24 * width
        member(model, frame, (rear - .032, hinge - .091, .48), (rear - .032, hinge + .091, .48), .06,
               STEEL, depth=.067)
    member(model, frame, (rear - .065, -.11, .74), (rear - .063, .11, .74), .05, tone(accent, .78), depth=.058)


def running_gear(model, frame, ground, body, palette, seed):
    length, width = body.length, body.width
    nose = .50 * length
    axle = .052 * length + .14
    tandem = length > 8.85 and seed % 7 == 0
    for sign in (-1., 1.):
        u = nose - .29 * min(length, 9.8)
        v = sign * width * .31
        member(model, frame, (u, v, .35), (nose + .86, 0., .385), .078, tone(STEEL, .91), depth=.094)
        member(model, frame, (-.42 * length, v, .386), (u, v, .385), .09, tone(STEEL, .75), depth=.086)
        for i, pos in enumerate((axle - .39, axle + .444) if tandem else (axle,)):
            offset = sign * (width * .50 - .12)
            h = car_wheel(model, frame, ground, pos, offset, seed + i)
            guards(model, frame, pos, offset, h, tone(palette[1], .77))
    member(model, frame, (nose + .67, 0., .39), (nose + 1.04, 0., .39), .106, STEEL, depth=.102,
           sides=6, cap=True)
    member(model, frame, (nose + .91, 0., .39), (nose + .867, 0., .54), .05, DARK,
           depth=.055, sides=5, cap=True)
    jack = nose + .34
    v = .11
    gx, gy = frame.xy(jack, v)
    level = ground.mesh(gx, gy) - frame.p(jack, v, 0.)[2]
    member(model, frame, (jack, v, level + .105), (jack, v, .49), .07, STEEL, depth=.071, sides=8)
    member(model, frame, (jack, v - .039, level + .097), (jack, v + .032, level + .097), .19, RUBBER,
           depth=.185, sides=10, cap=True)
    member(model, frame, (jack, v, .486), (jack - .094, v + .05, .503), .048, DARK, depth=.049,
           sides=5, cap=True)


def draw(model, body, ground, site):
    fitting = ground_pose(body, ground)
    if fitting is None:
        return None
    frame, residual = fitting
    code = zlib.crc32(f"{site}:{body.x:.1f}:{body.y:.1f}".encode())
    palette = SHELLS[code % len(SHELLS)]
    sections = envelope_sections(body, code)
    plating(model, frame, sections, *palette)
    tail(model, frame, body, palette)
    running_gear(model, frame, ground, body, palette, code)
    model.mask(body.x, body.y, body.angle, body.length + .05, body.width + .08, frame.z - .38,
               frame.z + body.height + .38, TREE)
    _, evidence = ground.labelled(body.x, body.y)
    return {"ground_odn": round(frame.z, 3), "along_grade": round(frame.along, 4),
            "cross_grade": round(frame.across, 4), "terrain_plane_max_residual_m": round(residual, 3),
            "ground_evidence": evidence, "body_colour_rgb": palette[0]}
