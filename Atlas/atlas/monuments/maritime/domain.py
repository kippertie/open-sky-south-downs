"""Organize observed waterfront geometry before proposing any craft placement."""

from __future__ import annotations

from collections import defaultdict
from contextlib import closing
from dataclasses import dataclass
from math import atan2, floor, hypot, pi
import json
from pathlib import Path
import sqlite3

import numpy as np
import shapely as sh

from .extract import descriptor, matching, raw_path


CONTEXT = frozenset(("marina", "mooring_area", "harbour", "small_craft_facility", "dock_basin", "lake"))
CRAFT_CONTEXT = frozenset(("marina", "mooring_area", "small_craft_facility"))
STRUCTURES = frozenset(("pier", "pontoon", "jetty", "quay", "slipway", "breakwater", "mooring_fitting"))
BERTHS = frozenset(("berth", "mooring"))
GUARDS = frozenset(("waterway_guard", "breakwater", "slipway"))
DANGEROUS_TYPES = frozenset(("large_commercial", "ferry", "residential_vessel"))
LEGACY = {
    "Amberley existing craft and landing stages": sh.box(502480., 111810., 502578., 112030.),
    "Lewes existing quay stretches": sh.box(541896., 110143., 542001., 110379.),
}
SOLENT = sh.box(392000., 83700., 471000., 119800.)
WALES = sh.box(156000., 159000., 343000., 429000.)
SOUTHERN = sh.box(99000., -4200., 665000., 222000.)


def line_parts(shape):
    if shape.geom_type == "LineString":
        yield shape
    elif shape.geom_type in ("MultiLineString", "GeometryCollection"):
        for part in shape.geoms:
            yield from line_parts(part)


def tangent(line, station):
    w = min(4.5, max(.8, .14 * line.length))
    left = line.interpolate(max(0., station - w))
    right = line.interpolate(min(line.length, station + w))
    dx = right.x - left.x
    dy = right.y - left.y
    return atan2(dy, dx) if hypot(dx, dy) > .2 else None


def measured(shape, role):
    if role == "point":
        return shape.x, shape.y, None, None, None
    if role == "axis":
        items = sorted(line_parts(shape), key=lambda g: -g.length)
        if not items:
            point = shape.representative_point()
            return point.x, point.y, None, None, None
        axis = items[0]
        middle = axis.interpolate(axis.length * .5)
        angle = tangent(axis, axis.length * .5)
        return middle.x, middle.y, angle % pi if angle is not None else None, shape.length, None
    point = shape.representative_point()
    if not shape.area:
        return point.x, point.y, None, None, None
    envelope = shape.minimum_rotated_rectangle
    nodes = list(envelope.exterior.coords)
    d = [(nodes[i + 1][0] - nodes[i][0], nodes[i + 1][1] - nodes[i][1]) for i in range(4)]
    sizes = [hypot(*v) for v in d]
    major, minor = max(sizes), min(sizes)
    x, y = d[sizes.index(major)]
    direction = atan2(y, x) % pi if major >= 1.11 * minor else None
    return point.x, point.y, direction, major, minor


@dataclass
class Feature:
    uid: str
    source: str
    geometry: object
    kind: str
    geometry_role: str
    status: str
    mooring_class: str | None
    craft_class: str | None
    surface: str | None
    material: str | None
    floating: bool | None
    mapped_length_m: float | None
    mapped_width_m: float | None
    vessel_limit_m: float | None
    easting: float = 0.
    northing: float = 0.
    axis_rad: float | None = None
    geometry_length_m: float | None = None
    geometry_width_m: float | None = None
    water_kind: str | None = None
    wet_fraction: float | None = None
    foreshore_fraction: float | None = None
    near_water_m: float | None = None
    legacy_scene: str | None = None
    context: Feature | None = None
    alias: Feature | None = None
    priority: int = 0
    id: int = 0

    @property
    def point(self):
        return sh.Point(self.easting, self.northing)

    @property
    def structure_span(self):
        return self.geometry_length_m or self.mapped_length_m

    def annotate(self, water, interest):
        self.easting, self.northing, self.axis_rad, self.geometry_length_m, self.geometry_width_m = measured(
            self.geometry, self.geometry_role)
        if self.kind != "waterway_guard":
            self.wet_fraction, self.foreshore_fraction, self.near_water_m, self.water_kind = water.describe(self.geometry)
        for name, bounds in LEGACY.items():
            if self.geometry.intersects(bounds):
                self.legacy_scene = name
                break
        self.priority = interest.rank(self)


class Interest:
    def __init__(self, cache, directives):
        self.cells = None
        self.covered = None
        packed = cache / "priority" / "interest.npz"
        if packed.is_file():
            with np.load(packed) as data:
                if "low" in data and "high" in data:
                    self.cells = np.maximum(data["low"], data["high"] * .65)
        if directives.is_file():
            self.covered = set(map(tuple, json.loads(directives.read_text())))
            original = directives.parents[1] / "extent.json"
            if original.is_file():
                self.covered.update(map(tuple, json.loads(original.read_text())))

    def rank(self, feature):
        x, y = feature.easting, feature.northing
        if self.covered:
            key = (64000 + 12000 * floor((x - 64000.) / 12000.),
                   -4200 + 12000 * floor((y + 4200.) / 12000.))
            if key not in self.covered:
                return 0
        if SOLENT.covers(feature.point):
            return 4
        if WALES.covers(feature.point) or SOUTHERN.covers(feature.point):
            return 3
        if self.cells is not None:
            j, i = int((y + 4200.) // 600.), int((x - 64000.) // 600.)
            if 0 <= j < self.cells.shape[0] and 0 <= i < self.cells.shape[1] and self.cells[j, i] >= .58:
                return 3
        return 2 if feature.kind in CRAFT_CONTEXT or feature.kind in BERTHS else 1


def read_raw(paths, root):
    selected = {}
    repeats = 0
    sources = []
    for source in paths:
        path = raw_path(root, source)
        meta = matching(path, descriptor(source))
        if meta is None:
            raise ValueError(f"Missing or stale maritime extract for {source.name}")
        information = meta["descriptor"] | {"pbf_timestamp": meta["timestamp"], "extraction": meta["counts"]}
        sources.append(information)
        with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            for uid, version, rank, fields, blob in db.execute("SELECT uid,version,rank,tags,geometry FROM feature"):
                if uid in selected:
                    repeats += 1
                merit = (version, rank, meta["timestamp"] or "", len(blob))
                copy = selected.get(uid)
                if copy is None or merit > copy[0]:
                    selected[uid] = (merit, source.name, fields, blob)
    result = [Feature(uid, path, sh.from_wkb(blob), **json.loads(fields))
              for uid, (_rank, path, fields, blob) in sorted(selected.items())]
    # Retain inland waters as supporting geometry where they actually
    # contain maritime observations, rather than duplicating all GB lakes.
    fixtures = sh.STRtree([f.geometry for f in result if f.kind in BERTHS | CRAFT_CONTEXT and f.status == "mapped"])
    result = [f for f in result if f.kind != "lake" or len(fixtures.query(f.geometry, predicate="intersects"))]
    return result, sources, repeats


def grade_context(point, context):
    distance = context.geometry.distance(point)
    interior = context.geometry_role == "area" and context.geometry.covers(point)
    if context.kind in ("marina", "mooring_area"):
        reach = 145. if context.geometry_role == "point" else 33.
        merit = 32. if interior else 11. if context.geometry_role == "area" else 6.
    elif context.kind == "small_craft_facility":
        reach = 115.
        merit = 18. if interior else 4.
    elif context.kind == "lake":
        reach = 0.
        merit = 3. if interior else -20.
    else:
        reach = 12. if context.geometry_role == "area" else 0.
        merit = 5. if interior else -22.
    if distance > reach:
        return None
    return merit - .21 * distance + min(4., .00002 * context.geometry.area)


def relate(features):
    """Choose conservative context links and exact alias identities."""
    by_shape = defaultdict(list)
    for f in features:
        form = "pier family" if f.kind in ("pier", "pontoon", "jetty") else f.kind
        by_shape[form, f.geometry.wkb].append(f)
    aliases = 0
    for copies in by_shape.values():
        if len(copies) < 2:
            continue
        canonical = min(copies, key=lambda p: (
            p.status != "mapped", p.kind != "pontoon", p.kind != "jetty", p.floating is None, p.uid))
        for copy in copies:
            if copy is not canonical:
                copy.alias = canonical
                aliases += 1

    context = [p for p in features if p.kind in CONTEXT and p.alias is None and p.status == "mapped"]
    tree = sh.STRtree([f.geometry for f in context])
    linked = 0
    for f in features:
        if f.alias is not None or f.kind in GUARDS:
            continue
        if f.kind in CONTEXT and f.geometry_role == "area":
            continue
        point = f.point
        options = []
        for key in tree.query(point, predicate="dwithin", distance=152.):
            site = context[key]
            if site is f:
                continue
            if site.kind == "lake" and f.kind not in BERTHS:
                continue
            if f.kind in CONTEXT and (f.kind != site.kind or site.geometry_role != "area"):
                continue
            rank = grade_context(point, site)
            if rank is not None:
                options.append((rank, site.uid, site))
        if options:
            f.context = max(options, key=lambda r: (r[0], r[1]))[-1]
            linked += 1
            if f.kind == "marina" and f.geometry_role == "point" and f.context.kind == "marina" and f.context.geometry.covers(point):
                f.alias = f.context
                aliases += 1
    return aliases, linked
