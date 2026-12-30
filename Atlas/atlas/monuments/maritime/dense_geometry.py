"""Recover working dock edges and actual berth gaps from maritime observations."""

from __future__ import annotations

from dataclasses import dataclass
from math import atan2, cos, hypot, pi, sin

import shapely as sh

from .domain import line_parts


FINGER_MIN_LENGTH = 4.4
FINGER_MAX_LENGTH = 23.
MIN_SIDE_LENGTH = 15.5
MAX_PAIR_WIDTH = 18.


@dataclass(frozen=True)
class Rail:
    """A local straight dock edge or charted centreline."""

    feature: object
    token: str
    a: tuple[float, float]
    b: tuple[float, float]
    length: float
    u: tuple[float, float]
    v: tuple[float, float]
    sides: tuple[int, ...]
    protection: float
    line: object

    def point(self, station):
        return plus(self.a, scale(self.u, station))

    @property
    def heading(self):
        return atan2(self.u[1], self.u[0])


@dataclass(frozen=True)
class Gap:
    """The measured overlapping run of two opposing dock faces."""

    a: Rail
    b: Rail
    start: tuple[float, float]
    end: tuple[float, float]
    angle: float
    length: float
    free: float

    @property
    def feature(self):
        return min((self.a.feature, self.b.feature), key=lambda f: (f.kind != "pontoon", f.uid))


@dataclass(frozen=True)
class Finger:
    rail: Rail
    base: tuple[float, float]
    tip: tuple[float, float]
    u: tuple[float, float]


def plus(a, b):
    return a[0] + b[0], a[1] + b[1]


def minus(a, b):
    return a[0] - b[0], a[1] - b[1]


def scale(a, m):
    return a[0] * m, a[1] * m


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1]


def oriented(left, right):
    dx, dy = minus(right, left)
    d = hypot(dx, dy)
    if d < 1e-8:
        return (0., 0.), 0.
    return (dx / d, dy / d), d


def polygon_parts(shape):
    if shape.geom_type == "Polygon":
        yield shape
    elif shape.geom_type == "MultiPolygon":
        yield from shape.geoms


def chains(line, *, minimum=FINGER_MIN_LENGTH):
    """Split a surveyed run at real bends, without straightening long curves."""
    points = [tuple(p) for p in line.simplify(.16, preserve_topology=False).coords]
    if len(points) < 2:
        return
    # Join a few nearly collinear mapping segments while preserving branches,
    # corners and the shape of nonstraight marina walkways.
    start = 0
    for end in range(2, len(points)):
        u, span = oriented(points[start], points[end])
        normal = (-u[1], u[0])
        if span < 1. or any(abs(dot(minus(p, points[start]), normal)) > .28
                            for p in points[start + 1:end]):
            if hypot(*minus(points[end - 1], points[start])) >= minimum:
                yield points[start], points[end - 1]
            start = end - 1
    if hypot(*minus(points[-1], points[start])) >= minimum:
        yield points[start], points[-1]


def make_rail(feature, index, a, b, polygon=None):
    # Orient all rails consistently for stable station order across geometry types.
    if b < a:
        a, b = b, a
    u, length = oriented(a, b)
    v = (-u[1], u[0])
    if polygon is None:
        sides = (-1, 1)
        protection = max(.65, .5 * feature.mapped_width_m) if feature.mapped_width_m else {
            "pier": 1.28, "jetty": 1.02, "pontoon": .89, "quay": .46,
        }[feature.kind]
        protection = min(29., protection)
        if protection > 6.:
            return None
    else:
        center = plus(a, scale(u, .5 * length))
        sides = tuple(side for side in (-1, 1)
                      if not polygon.covers(sh.Point(*plus(center, scale(v, side * .36)))))
        if len(sides) != 1:
            return None
        # A long segment of an area pier represents a walkable dock edge only
        # when local cross-sections look like a narrow structure. This excludes
        # broad building platforms and much harbour wall or breakwater fabric.
        side = sides[0]
        width_limit = 8.5 if feature.kind != "quay" else 11.
        inside = -side
        on = [
            polygon.covers(sh.Point(*plus(plus(a, scale(u, length * t)), scale(v, inside * width_limit))))
            for t in (.24, .5, .76)
        ]
        if all(on):
            return None
        protection = .38 if feature.kind == "pontoon" else .56
    return Rail(feature, f"{feature.uid}-{index}", a, b, length, u, v, sides,
                protection, sh.LineString((a, b)))


def rails_for(feature):
    if feature.geometry_role == "axis":
        pairs = ((a, b, None) for line in line_parts(feature.geometry) for a, b in chains(line))
    elif feature.geometry_role == "area":
        pairs = ((a, b, polygon) for polygon in polygon_parts(feature.geometry)
                 for ring in (polygon.exterior, *polygon.interiors) for a, b in chains(ring))
    else:
        return []
    result = []
    for index, (a, b, polygon) in enumerate(pairs):
        rail = make_rail(feature, index, a, b, polygon)
        if rail is not None:
            result.append(rail)
    return result


def paired_gap(a, b):
    """Return parallel overlapping faces with a meaningful intervening clear width."""
    if abs(dot(a.u, b.u)) < cos(pi / 12.):
        return None
    ba = minus(b.a, a.a)
    bb = minus(b.b, a.a)
    u0, u1 = dot(ba, a.u), dot(bb, a.u)
    if abs(u1 - u0) < 1.:
        return None
    low, high = max(0., min(u0, u1)), min(a.length, max(u0, u1))
    run = high - low
    if run < max(4.8, .53 * min(a.length, b.length)):
        return None
    d0, d1 = dot(ba, a.v), dot(bb, a.v)
    v0 = d0 + (d1 - d0) * (low - u0) / (u1 - u0)
    v1 = d0 + (d1 - d0) * (high - u0) / (u1 - u0)
    lateral = .5 * (v0 + v1)
    if not (min(abs(v0), abs(v1)) >= 3.7 and max(abs(v0), abs(v1)) <= MAX_PAIR_WIDTH
            and v0 * v1 > 0 and abs(v0 - v1) < .28 * abs(lateral) + .5):
        return None
    side = 1 if lateral > 0 else -1
    if side not in a.sides or -side * (1 if dot(a.u, b.u) >= 0 else -1) not in b.sides:
        return None
    free = min(abs(v0), abs(v1)) - a.protection - b.protection
    if free < 3.2:
        return None
    # The axis runs down the NAVIGABLE gap, halfway between the protected faces.
    change = (a.protection - b.protection) * .5
    start = plus(a.point(low), scale(a.v, .5 * v0 + side * change))
    end = plus(a.point(high), scale(a.v, .5 * v1 + side * change))
    u, length = oriented(start, end)
    return Gap(a, b, start, end, atan2(u[1], u[0]), length, free)


def finger_pairs(rails):
    eligible = [r for r in rails if FINGER_MIN_LENGTH <= r.length <= FINGER_MAX_LENGTH
                and r.feature.kind != "quay"]
    if len(eligible) < 2:
        return []
    index = sh.STRtree([r.line for r in eligible])
    gaps = []
    for i, r in enumerate(eligible):
        pairs = index.query(r.line, predicate="dwithin", distance=MAX_PAIR_WIDTH)
        for j in sorted(pairs):
            if j <= i:
                continue
            pair = paired_gap(r, eligible[j])
            if pair is not None:
                gaps.append(pair)
    return gaps


def angle_agreement(a, b):
    return abs(cos(a - b))


def attached_fingers(rails):
    """Find short jetties with a transverse attachment and repeated neighbours."""
    trunk = [r for r in rails if r.length >= 6.8]
    trunk_tree = sh.STRtree([r.line for r in trunk])
    found = []
    for rail in rails:
        if not 5.4 <= rail.length <= 24.5 or rail.feature.kind == "quay":
            continue
        close = []
        for end in (rail.a, rail.b):
            point = sh.Point(*end)
            ranks = [
                trunk[i].line.distance(point)
                for i in trunk_tree.query(point, predicate="dwithin", distance=2.5)
                if trunk[i].token != rail.token and abs(dot(rail.u, trunk[i].u)) <= .44
                and trunk[i].length >= max(6.8, .61 * rail.length)
            ]
            close.append(min(ranks, default=None))
        if (close[0] is None) == (close[1] is None):
            continue
        base, tip, u = (rail.a, rail.b, rail.u) if close[0] is not None else (
            rail.b, rail.a, scale(rail.u, -1.)
        )
        found.append(Finger(rail, base, tip, u))
    if not found:
        return []
    points = [sh.Point(*f.base) for f in found]
    base_tree = sh.STRtree(points)
    result = []
    for i, finger in enumerate(found):
        lateral = (-finger.u[1], finger.u[0])
        for j in base_tree.query(points[i], predicate="dwithin", distance=19.):
            other = found[j]
            delta = minus(other.base, finger.base)
            if (i != j and dot(finger.u, other.u) >= cos(pi / 12.)
                    and 3.4 <= abs(dot(delta, lateral)) <= 18.
                    and abs(dot(delta, finger.u)) <= 3.2
                    and .54 <= finger.rail.length / other.rail.length <= 1.84):
                result.append(finger)
                break
    return result
