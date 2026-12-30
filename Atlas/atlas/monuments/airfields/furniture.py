"""Original, sparse ground scenery within mapped parking evidence."""

from math import cos, pi, sin
import zlib

import shapely as sh

from .. import fabric, members
from ..model import CLOSE, RENDER, ZINC, tone
from .roofs import Axes
from .selection import HARD


SHELL = (208, 214, 208)
RUBBER = (68, 70, 67)
STEEL = (119, 126, 123)
WING = (219, 220, 210)
WING_DIM = (178, 185, 179)
CANOPY = (104, 132, 139)
TOW_STRIPE = ((159, 66, 57), (85, 120, 137), (157, 131, 67), (85, 102, 92))
DOCUMENTARY_RENDER = frozenset(("Challock", "Sutton Bank", "Portmoak", "Dunstable", "Talgarth", "Gransden Lodge",
                                "North Hill", "Nympsfield", "Husbands Bosworth", "Long Mynd", "Aston Down"))


def beam(model, pose, p, q, width, rgb, depth=None, sides=4, cap=False):
    members.beam(model, pose(*p), pose(*q), width, rgb, d=depth, sides=sides, lod=CLOSE, tile=RENDER, cap=cap)


def tube(model, pose, profiles, palette, sides=8):
    ends = []
    for x, r, h, wide in profiles:
        ends.append([pose(x, r * wide * cos(j * 2. * pi / sides), h + r * sin(j * 2. * pi / sides))
                     for j in range(sides)])
    for i in range(len(ends) - 1):
        a, b = ends[i], ends[i + 1]
        rgb = palette[i]
        for j in range(sides):
            k = (j + 1) % sides
            tint = tone(rgb, .85) if (j + .5) * 2. * pi / sides > pi else rgb
            model.face([a[j], a[k], b[k], b[j]], tint, RENDER, CLOSE)
    model.face(ends[0][::-1], palette[0], RENDER, CLOSE)
    model.face(ends[-1], palette[-1], RENDER, CLOSE)


def trailer(model, pose, seed):
    main = (212, 215, 208) if seed % 3 else (188, 200, 198)
    tube(model, pose, [(-3.3, .52, .91, 1.19), (-2.76, .65, .93, 1.26),
                       (1.70, .66, .91, 1.25), (2.86, .60, .88, 1.28), (3.57, .30, .64, 1.02)],
         [main, main, main, tone(main, .95)])
    for side in (-1., 1.):
        beam(model, pose, (-2.84, side * .73, .46), (2.90, side * .62, .43), .12, STEEL, .115)
        beam(model, pose, (2.2, side * .59, .39), (4.24, 0., .40), .11, STEEL, .095)
        beam(model, pose, (.12, side * .74, .27), (.12, side * .91, .27), .51, RUBBER, .51, 12, True)
        beam(model, pose, (.12, side * .89, .27), (.12, side * .93, .27), .22, STEEL, .22, 10, True)
        beam(model, pose, (-3.26, side * .52, .63), (-3.39, side * .53, .63), .15, (159, 63, 49), .10, 6, True)
    beam(model, pose, (3.82, 0., .17), (3.82, 0., .51), .091, STEEL, .10)


def wing(model, pose, aero, rgb, stripe, side):
    for a, b in zip(aero, aero[1:]):
        ya, xa, za, chord_a, thick_a = a
        yb, xb, zb, chord_b, thick_b = b
        colour = stripe if yb > aero[-1][0] - .36 else rgb
        aa, ab, ac, ad = (pose(x, side * ya, h) for x, h in (
            (xa, za), (xa - .34 * chord_a, za + thick_a), (xa - chord_a, za - .025), (xa - .31 * chord_a, za - thick_a * .44)))
        ba, bb, bc, bd = (pose(x, side * yb, h) for x, h in (
            (xb, zb), (xb - .34 * chord_b, zb + thick_b), (xb - chord_b, zb - .025), (xb - .31 * chord_b, zb - thick_b * .44)))
        panels = ((aa, ba, bb, ab), (ab, bb, bc, ac), (ac, bc, bd, ad), (ad, bd, ba, aa))
        for j, corners in enumerate(panels):
            io = corners if side > 0 else corners[::-1]
            model.face(io, colour if j < 2 else tone(colour, .88), RENDER, CLOSE)
    model.face([ba, bd, bc, bb] if side > 0 else [bb, bc, bd, ba], stripe, RENDER, CLOSE)


def fin(model, pose, points, rgb, stripe):
    # Thin symmetric edge panels and a coloured tail tip.
    signed_area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(points, points[1:] + points[:1]))
    if signed_area < 0.:
        points = points[::-1]
    h0 = [pose(x, -.057, z) for x, z in points]
    h1 = [pose(x, .057, z) for x, z in points]
    model.face(h0, rgb, RENDER, CLOSE)
    model.face(h1[::-1], rgb, RENDER, CLOSE)
    for j in range(len(points)):
        k = (j + 1) % len(points)
        model.face([h0[j], h0[k], h1[k], h1[j]], stripe, RENDER, CLOSE)


def glider(model, pose, stripe):
    profiles = [(-3.84, .095, .84, .72), (-2.67, .17, .81, .77), (-1.23, .29, .71, .82),
                (.35, .51, .68, .78), (1.61, .45, .69, .80), (2.72, .26, .75, .90), (3.16, .08, .78, .96)]
    tube(model, pose, profiles, [WING, WING, WING, WING, WING, stripe])
    tube(model, pose, [(-.49, .10, 1.08, .72), (.16, .31, 1.07, .89),
                       (1.03, .29, 1.08, .94), (1.75, .06, .98, .71)], [CANOPY, CANOPY, CANOPY])
    for side in (-1., 1.):
        wing(model, pose, ((.26, .71, .75, 1.25, .113), (3.59, .61, .84, .90, .074),
                           (6.9, .28, .91, .58, .049), (7.48, .20, .98, .35, .045),
                           (7.73, .07, 1.15, .21, .041)), WING, stripe, side)
        wing(model, pose, ((.06, -2.97, 1.61, .79, .075), (1.33, -3.24, 1.62, .44, .056)), WING, stripe, side)
    fin(model, pose, ((-2.90, .72), (-3.83, .75), (-3.98, 1.67), (-3.38, 1.69)), WING_DIM, stripe)
    beam(model, pose, (.12, -.16, .22), (.12, .16, .22), .39, RUBBER, .39, 12, True)
    beam(model, pose, (-3.61, -.08, .25), (-3.61, .08, .25), .25, RUBBER, .25, 8, True)


def tug(model, pose, stripe):
    profiles = [(-3.17, .12, .86, .75), (-2.42, .22, .81, .78), (-1.20, .31, .80, .84),
                (-.05, .50, .94, .91), (1.22, .55, .95, .89), (2.54, .39, .98, .90),
                (2.78, .28, .98, .92), (2.99, .07, .98, .91)]
    tube(model, pose, profiles, [WING, WING, WING, WING, WING, stripe, STEEL])
    tube(model, pose, [(-.6, .09, 1.36, .68), (-.26, .28, 1.38, .91), (.84, .31, 1.38, .82),
                       (1.66, .055, 1.41, .76)], [CANOPY, CANOPY, CANOPY])
    for side in (-1., 1.):
        wing(model, pose, ((.33, .99, 1.04, 1.36, .16), (2.68, .69, 1.07, 1.11, .125),
                           (4.07, .30, 1.16, .77, .08), (4.39, .14, 1.19, .60, .06)), WING, stripe, side)
        wing(model, pose, ((.055, -2.29, .91, .86, .08), (1.36, -2.62, .93, .58, .067)), WING_DIM, stripe, side)
        beam(model, pose, (.33, side * .35, .67), (.47, side * .92, .25), .10, STEEL, .085)
        beam(model, pose, (.47, side * .84, .26), (.47, side * 1.04, .26), .47, RUBBER, .47, 12, True)
    fin(model, pose, ((-2.20, .86), (-3.09, .86), (-3.23, 1.71), (-2.60, 1.88)), WING_DIM, stripe)
    beam(model, pose, (-2.78, -.1, .17), (-2.78, .10, .17), .281, RUBBER, .281, 8, True)
    beam(model, pose, (2.93, -.52, .17), (2.93, .53, 1.76), .12, (81, 86, 84), .105)


def draw(model, ground, placement, kind, seed):
    x, y, angle = placement
    ca, sa = cos(angle), sin(angle)
    supports = {"glider_trailer": ((.12, -.81), (.12, .81), (3.82, 0.)),
                "tug": ((.47, -.94), (.47, .94), (-2.78, 0.)),
                "glider": ((.12, 0.), (-3.61, 0.))}[kind]
    ground_samples = [ground.mesh(x + u * ca - v * sa, y + u * sa + v * ca) for u, v in supports]
    unique = max(ground_samples) - min(ground_samples)
    if unique > .36:
        return None
    z0 = .5 * (max(ground_samples) + min(ground_samples)) - .022

    def pose(u, v, h):
        return x + u * ca - v * sa, y + u * sa + v * ca, z0 + h

    if kind == "glider_trailer":
        trailer(model, pose, seed)
    elif kind == "glider":
        glider(model, pose, TOW_STRIPE[seed % len(TOW_STRIPE)])
    else:
        tug(model, pose, TOW_STRIPE[seed % len(TOW_STRIPE)])
    return round(z0, 2)


def placements(model, ground, plan, rendered):
    if plan.place_only or not rendered:
        return []
    labels = {"glider_trailer": (8.4, 2.8), "tug": (7.4, 9.6), "glider": (7.9, 16.15)}
    output = []
    occupied = sh.GeometryCollection()
    max_count = 3 if plan.label == "Challock" else 1
    parked = []
    for feature in plan.features:
        role = feature["site_role"]
        if feature["state"]:
            continue
        if role == "trailer_parking" and feature["geometry"].area >= 100.:
            parked.append(("glider_trailer", feature, "procedural trailer within mapped trailer parking"))
        elif role == "aeronautical_parking" and feature["geometry_role"] == "marker" and (
                not any(word in feature["tags"].get("ref", "").lower() for word in ("fighter", "pen", "historic"))):
            parked.append(("tug", feature, "procedural aircraft on mapped parking position"))
    if plan.label in DOCUMENTARY_RENDER:
        for feature in plan.aprons:
            if feature["surface"] not in HARD or not 320. <= feature["geometry"].area <= 7600.:
                continue
            parked.append(("glider" if plan.label in ("Sutton Bank", "Gransden Lodge") else "tug", feature,
                           "procedural aircraft at edge of mapped hard apron"))
    for kind, feature, rule in parked:
        if len(output) >= max_count:
            break
        expected = feature["geometry"]
        seed = zlib.crc32(feature["uid"].encode())
        length, width = labels[kind]
        test = []
        if expected.geom_type == "Point":
            bounding = [(a, expected.x, expected.y) for a in (0., pi / 2)]
            expected = next((apron["geometry"] for apron in plan.aprons
                             if apron["geometry"].covers(expected)), sh.GeometryCollection())
            if expected.is_empty:
                continue
            test.extend(bounding)
        else:
            a = Axes.from_polygon(expected)
            # Fit frontage parking against the long side. Keep an empty
            # circulation aisle across the core of the polygon.
            for side in (-1, 1):
                for j in (0., -.28, .30, -.13, .14, -.38, .38):
                    v = side * (a.width * .5 - (.5 * width + 1.35))
                    for angle in (a.angle, a.angle + pi):
                        test.append((angle, *a.point(a.length * j, v)))
        if len(test) > 2:
            test = test[seed % len(test):] + test[:seed % len(test)]
        for angle, x, y in test:
            if len(output) >= max_count:
                break
            footprint = sh.Polygon(fabric.quad((x, y), angle, length + .9, width + .9))
            if occupied.dwithin(footprint, 2.6) or not expected.covers(footprint):
                continue
            if not plan.safe_detail(footprint, ground_parking=True):
                continue
            if not any(p.distance(footprint) < (135. if kind == "glider_trailer" else 92.) for p in rendered):
                continue
            z0 = draw(model, ground, (x, y, angle), kind, seed + len(output))
            if z0 is None:
                continue
            occupied = occupied.union(footprint)
            output.append({"uid": feature["uid"], "kind": kind, "anchor_bng_odn": [round(x, 2), round(y, 2), z0],
                           "heading_grid_deg": round((90. - angle * 180. / pi) % 360., 1),
                           "static_clearance_polygon": [[round(i, 3), round(j, 3)] for i, j in footprint.exterior.coords],
                           "evidence": rule})
            if kind != "glider_trailer":
                break
    return output
