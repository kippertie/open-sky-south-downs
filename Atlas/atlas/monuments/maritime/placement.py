"""Place sparse illustrative boat footprints alongside observed marina fabric."""

from __future__ import annotations

from collections import Counter, defaultdict
from dataclasses import dataclass
from math import atan2, ceil, cos, floor, pi, sin, tau
import zlib

import shapely as sh

from .domain import (BERTHS, CRAFT_CONTEXT, DANGEROUS_TYPES, GUARDS, LEGACY,
                     STRUCTURES, Feature, line_parts, tangent)


_SMALL_CRAFT = frozenset(("small_craft", "sailing", "motor", "dinghy", "rowing", "paddle", "small_fishing"))
_BODY = ((-.5, -.29), (-.43, -.43), (-.19, -.5), (.12, -.48), (.35, -.30), (.5, 0.),
         (.35, .30), (.12, .48), (-.19, .5), (-.43, .43), (-.5, .29))


@dataclass(frozen=True)
class Position:
    uid: str
    feature: Feature
    context: Feature | None
    method: str
    craft_class: str
    mooring_class: str | None
    easting: float
    northing: float
    heading: float
    heading_evidence: str
    length: float
    beam: float
    water_kind: str
    water_source: str
    clearance: float
    foreshore_clearance: float | None
    confidence: float
    priority: int
    geometry: object


def boat(x, y, heading, length, beam):
    c, s = cos(heading), sin(heading)
    return sh.Polygon([(x + length * u * c - beam * v * s, y + length * u * s + beam * v * c) for u, v in _BODY])


def grid_group(feature):
    return floor(feature.northing / 3000.), floor(feature.easting / 3000.)


def protected(feature):
    g = feature.geometry
    if feature.kind == "waterway_guard":
        if feature.geometry_role == "area":
            return g.buffer(2., quad_segs=3)
        return g.buffer(7.8 if feature.geometry_role == "axis" else 6., quad_segs=4)
    if feature.kind == "slipway":
        return g.buffer(6.2, quad_segs=4)
    if feature.kind not in STRUCTURES:
        return None
    if feature.geometry_role == "area":
        return g.buffer(.38 if feature.kind == "pontoon" else .56, quad_segs=3)
    half = .5 * feature.mapped_width_m if feature.mapped_width_m else None
    width = max(.65, half) if half is not None else {
        "pier": 1.28, "jetty": 1.02, "pontoon": .89, "quay": .46,
        "breakwater": 1.8, "mooring_fitting": .4,
    }.get(feature.kind, .8)
    return g.buffer(min(29., width), quad_segs=4)


def layout_axis(feature):
    g = feature.geometry
    if feature.geometry_role == "axis":
        return max(line_parts(g), key=lambda part: part.length, default=None)
    if feature.geometry_role != "area" or feature.axis_rad is None or not feature.geometry_length_m:
        return None
    half = 1.1 * feature.geometry_length_m
    c, s = cos(feature.axis_rad), sin(feature.axis_rad)
    rect = g.minimum_rotated_rectangle.centroid
    a = (rect.x - half * c, rect.y - half * s)
    b = (rect.x + half * c, rect.y + half * s)
    return max(line_parts(g.intersection(sh.LineString((a, b)))), key=lambda part: part.length, default=None)


def size_for(source, context, seed, extent=None):
    explicit = source.craft_class if source.craft_class in _SMALL_CRAFT else None
    if explicit in (None, "small_craft") and context and context.craft_class in _SMALL_CRAFT:
        explicit = context.craft_class
    class_ = explicit or "small_craft"
    if explicit == "sailing":
        length = 6.8 + seed % 39 * .10
    elif explicit == "motor":
        length = 5.1 + seed % 31 * .1
    elif explicit in ("paddle", "rowing", "dinghy"):
        length = 3.4 + seed % 19 * .10
    elif explicit == "small_fishing":
        length = 5.4 + seed % 28 * .10
    else:
        length = 5.8 + seed % 36 * .10
    limit = source.vessel_limit_m
    if limit is not None:
        length = min(length, .91 * limit)
    if extent is not None:
        length = min(length, max(4.2, extent - 1.45))
    if length < 3.05:
        return None
    beam = max(1.7, min(3.2, .31 * length + .17)) if class_ not in ("rowing", "paddle", "dinghy") else max(.79, min(1.7, .29 * length))
    return class_, round(length, 2), round(beam, 2)


class Occupied:
    def __init__(self, size=34.):
        self.size = size
        self.cells = defaultdict(list)

    def boxes(self, geometry):
        w, s, e, n = geometry.bounds
        for x in range(floor(w / self.size), floor(e / self.size) + 1):
            for y in range(floor(s / self.size), floor(n / self.size) + 1):
                yield x, y

    def clear(self, shape):
        return all(not candidate.intersects(shape) for key in self.boxes(shape) for candidate in self.cells[key])

    def add(self, shape):
        for key in self.boxes(shape):
            self.cells[key].append(shape)


class Planner:
    def __init__(self, features, water):
        self.features = features
        self.water = water
        self.guards = []
        self.counters = Counter()
        self.occupied = Occupied()
        self.positions = []
        self.capacity = Counter()
        self.structures = []
        self.axes = {}
        for r in features:
            if r.alias is not None or r.status == "inactive":
                continue
            if r.kind in STRUCTURES | GUARDS:
                shape = protected(r)
                if shape is not None and not shape.is_empty:
                    self.guards.append(shape)
            if r.kind in ("pier", "jetty", "pontoon", "quay") and r.legacy_scene is None:
                axis = layout_axis(r)
                if axis is not None and 3.4 <= axis.length <= 360.:
                    self.axes[r.uid] = axis
                    self.structures.append(r)
        self.guards.extend(LEGACY.values())
        self.guard_tree = sh.STRtree(self.guards)
        self.struct_tree = sh.STRtree([self.axes[f.uid] for f in self.structures])

    def blocked(self, geometry):
        return (len(self.guard_tree.query(geometry, predicate="intersects")) > 0
                or not self.occupied.clear(geometry))

    def context_ok(self, anchor, shape, context):
        if context is None:
            return True
        if context.status != "mapped":
            return False
        if context.kind == "lake":
            return context.geometry.covers(shape)
        if context.geometry_role == "area" and context.kind in CRAFT_CONTEXT:
            return context.geometry.buffer(6.4, quad_segs=4).covers(shape)
        return shape.distance(context.geometry) <= (135. if context.geometry_role == "point" else 27.)

    def max_in_site(self, context):
        if context is None:
            return 9999
        if context.kind == "mooring_area":
            return 8
        if context.kind == "lake":
            return 10
        if context.geometry_role != "area":
            return 8 if context.priority >= 3 else 5
        return min(26 if context.priority >= 3 else 14, max(4, round(context.geometry.area ** .5 / 9.3)))

    def add(self, anchor, context, token, method, xy, heading, size, basis, *, confidence, mooring=None, swing=None):
        key = context.uid if context else None
        if self.capacity[key] >= self.max_in_site(context):
            self.counters["context_budget"] += 1
            return False
        kind, length, beam = size
        x, y = xy
        body = boat(x, y, heading, length, beam)
        booking = body.buffer(.82, quad_segs=3)
        if not self.context_ok(anchor, body, context):
            self.counters["outside_mapped_facility"] += 1
            return False
        if self.blocked(booking):
            self.counters["structure_or_duplicate"] += 1
            return False
        qualified = self.water.under(body, guard=.86)
        if qualified is None:
            self.counters["uncertain_water_or_foreshore"] += 1
            return False
        if swing is not None:
            qualified_swing = self.water.under(swing, guard=.45)
            if qualified_swing is None or qualified_swing.kind != qualified.kind or self.blocked(swing):
                self.counters["inadequate_swing_envelope"] += 1
                return False
        priority = max(anchor.priority, context.priority if context else 0, 1)
        position = Position(f"{anchor.uid}/{token}", anchor, context, method, kind, mooring or anchor.mooring_class,
                            x, y, heading % tau, basis, length, beam, qualified.kind, qualified.source,
                            qualified.boundary_clearance_m, qualified.foreshore_clearance_m, confidence, priority, body)
        self.positions.append(position)
        self.occupied.add(swing if swing is not None else booking)
        self.capacity[key] += int(key is not None)
        self.counters[method] += 1
        return True

    def nearest_axis(self, point, radius):
        probes = self.struct_tree.query(point, predicate="dwithin", distance=radius)
        matches = []
        for i in probes:
            feature = self.structures[i]
            line = self.axes[feature.uid]
            station = line.project(point)
            angle = tangent(line, station)
            if angle is not None:
                matches.append((line.distance(point), feature.uid, line.interpolate(station), angle))
        return min(matches, key=lambda row: (row[0], row[1])) if matches else None

    def point_swing(self, f, context, seed):
        if context is None:
            self.counters["swing_mooring_without_mapped_harbour_or_lake"] += 1
            return
        if context.kind == "lake" and f.water_kind != "inland_surface_water":
            return
        if context.kind not in CRAFT_CONTEXT and context.kind != "lake" and context.craft_class not in _SMALL_CRAFT:
            self.counters["ambiguous_harbour_mooring"] += 1
            return
        size = size_for(f, context, seed)
        if size is None:
            return
        _, length, _ = size
        rode = min(1.7, .19 * length)
        swing = f.point.buffer(length + rode + .4, quad_segs=9)
        seed_angle = seed % 3600 * pi / 1800.
        cx = f.easting - (rode + .5 * length) * cos(seed_angle)
        cy = f.northing - (rode + .5 * length) * sin(seed_angle)
        self.add(f, context, "swing", "mapped swing mooring", (cx, cy), seed_angle, size,
                 "illustrative heading around a mapped mooring point", confidence=.85,
                 mooring="swing", swing=swing)

    def mapped_berth(self, f, context, seed):
        line = layout_axis(f)
        if context is None:
            self.counters["berth_without_mapped_harbour_or_lake"] += 1
            return
        if context.kind not in CRAFT_CONTEXT and context.kind != "lake" and f.craft_class not in _SMALL_CRAFT:
            self.counters["unclassified_berth_without_small_craft_context"] += 1
            return
        size = size_for(f, context, seed, line.length if line is not None and line.length < 20. else None)
        if size is None:
            return
        _, length, beam = size
        centre = line.interpolate(.5, normalized=True) if line is not None else f.point
        neighbour = self.nearest_axis(centre, 14.)
        if f.mooring_class == "stern_to" and neighbour is not None:
            base, tangent_angle = neighbour[2], neighbour[3]
            for normal in (tangent_angle + pi * .5, tangent_angle - pi * .5):
                for offset in (.5 * length + 1.6, .5 * length + 2.25):
                    xy = (base.x + offset * cos(normal), base.y + offset * sin(normal))
                    if centre.distance(sh.Point(*xy)) <= 8.1 and self.add(
                            f, context, "stern-to", "mapped berth", xy, normal, size,
                            "recorded stern-to mooring, normal to the adjacent quay",
                            confidence=.85, mooring="stern_to"):
                        return
            return
        if line is not None:
            direction = tangent(line, line.length * .5)
            evidence = "axis of the mapped berth"
        elif neighbour is not None:
            direction = neighbour[-1]
            evidence = "local tangent of adjacent mapped structure"
        elif context is not None and context.axis_rad is not None:
            direction = context.axis_rad
            evidence = "long axis of the mapped marina, illustrative"
        elif f.axis_rad is not None:
            direction = f.axis_rad
            evidence = "long axis of mapped berth outline"
        else:
            self.counters["berth_without_orientation_cue"] += 1
            return
        if direction is None:
            return
        direction += pi if seed % 2 else 0.
        placements = [(centre.x, centre.y)]
        perpendicular = (-sin(direction), cos(direction))
        base = centre if neighbour is None else neighbour[2]
        for offset in (beam * .5 + 1.75, beam * .5 + 2.6, beam * .5 + 3.55):
            for s in (-1., 1.):
                place = (base.x + s * offset * perpendicular[0], base.y + s * offset * perpendicular[1])
                if centre.distance(sh.Point(*place)) <= 6.55:
                    placements.append(place)
        for xy in placements:
            if self.add(f, context, "berth", "mapped berth", xy, direction, size, evidence,
                        confidence=.88 if line is not None or neighbour else .72,
                        mooring=f.mooring_class or "alongside"):
                return

    def alongside(self, structure, context):
        axis = self.axes[structure.uid]
        length = axis.length
        if not (4.2 <= length <= 250.) or structure.kind == "quay":
            return
        if (structure.status != "mapped" or structure.legacy_scene or structure.priority == 0 or
                structure.mooring_class == "commercial" or structure.craft_class in DANGEROUS_TYPES):
            return
        if context.kind not in CRAFT_CONTEXT or context.status != "mapped":
            return
        if structure.foreshore_fraction is not None and structure.foreshore_fraction > .76:
            return
        if structure.geometry_role == "area":
            half_width = .5 * (structure.geometry_width_m or 2.1)
        elif structure.mapped_width_m is not None:
            half_width = max(.75, .5 * structure.mapped_width_m)
        else:
            half_width = .91 if structure.kind == "pontoon" or structure.floating else 1.25
        if half_width > 9.:
            return

        seed = zlib.crc32(structure.uid.encode())
        if length < 24.:
            where = [.52 * length]
        else:
            count = min(7, max(1, int(length // 18.)))
            where = [length * (i + .53) / count for i in range(count)]
        for n, station in enumerate(where):
            if self.capacity[context.uid] >= self.max_in_site(context):
                break
            size = size_for(structure, context, seed + n * 37, length if length < 18. else None)
            if size is None:
                continue
            direction = tangent(axis, station)
            if direction is None:
                continue
            p = axis.interpolate(station)
            if context.geometry_role == "area" and context.geometry.distance(p) > 11.:
                continue
            if context.geometry_role == "point" and context.geometry.distance(p) > 103.:
                continue
            if structure.kind == "pier" and not structure.floating and structure.geometry_role == "area" and length > 110.:
                continue
            wings = (-1., 1.) if seed % 2 else (1., -1.)
            for side in wings:
                record = False
                for space in (.96, 1.58, 2.28):
                    separation = half_width + .5 * size[2] + space
                    x, y = p.x - side * separation * sin(direction), p.y + side * separation * cos(direction)
                    bearing = direction + (pi if (n + seed) % 3 else 0.)
                    if self.add(structure, context, f"side-{n}", "along mapped marina structure", (x, y), bearing,
                                size, "local tangent of the mapped pontoon or pier", mooring="alongside",
                                confidence=.77 if structure.kind == "pontoon" or structure.floating else .68):
                        record = True
                        break
                if record:
                    break

    def mooring_grid(self, zone):
        if (zone.geometry_role != "area" or zone.geometry.area < 550. or zone.geometry.area > 750000. or
                zone.kind != "mooring_area" or zone.status != "mapped" or zone.priority == 0 or zone.legacy_scene):
            return
        if zone.craft_class in DANGEROUS_TYPES or zone.mooring_class in ("commercial", "fixed_fitting", "alongside", "stern_to"):
            return
        if zone.foreshore_fraction is not None and zone.foreshore_fraction > .48:
            return
        w, s, e, n = zone.geometry.bounds
        base = zlib.crc32(zone.uid.encode())
        pitch = min(52., max(23., zone.geometry.area ** .5 / 11.))
        count_x, count_y = max(1, ceil((e - w) / pitch)), max(1, ceil((n - s) / pitch))
        trials = []
        for j in range(count_y):
            for i in range(count_x):
                x = w + (i + .55) * (e - w) / count_x
                y = s + (j + .54) * (n - s) / count_y
                identifier = f"{i}-{j}"
                roll = zlib.crc32(identifier.encode(), base)
                trials.append((roll, x, y, identifier))
        for roll, x, y, identifier in sorted(trials):
            if self.capacity[zone.uid] >= min(self.max_in_site(zone), 5 if zone.priority >= 3 else 3):
                break
            size = size_for(zone, zone, roll)
            if size is None:
                continue
            _, length, beam = size
            if not zone.geometry.covers(sh.Point(x, y).buffer(.5 * length + 1.4, quad_segs=5)):
                continue
            angle = (zone.axis_rad or 0.) + (pi if base % 2 else 0.) + (roll % 35 - 17) * pi / 180.
            self.add(zone, zone, f"area-{identifier}", "within mapped mooring area", (x, y), angle,
                     size, "illustrative heading within a mapped mooring area", confidence=.58,
                     mooring="swing", swing=sh.Point(x, y).buffer(.7 * length + .9, quad_segs=6))

    def run(self):
        mapped = [f for f in self.features if f.kind in BERTHS and f.alias is None and f.status == "mapped"
                  and f.priority > 0 and f.legacy_scene is None and f.craft_class not in DANGEROUS_TYPES
                  and f.mooring_class != "commercial"]
        mapped.sort(key=lambda f: (-f.priority, grid_group(f), f.kind != "berth", f.uid))
        for f in mapped:
            seed = zlib.crc32(f.uid.encode())
            zone = f.context
            if zone is not None and zone.craft_class in DANGEROUS_TYPES and f.craft_class not in _SMALL_CRAFT:
                continue
            if f.geometry_role == "point" and f.mooring_class == "swing":
                self.point_swing(f, zone, seed)
            elif f.kind == "berth" or (zone is not None and zone.kind in CRAFT_CONTEXT and (
                    f.geometry_role == "axis" or f.mooring_class in ("alongside", "finger", "stern_to", "visitor"))):
                self.mapped_berth(f, zone, seed)
        structure = [(f, f.context) for f in self.structures if f.context is not None and f.context.kind in CRAFT_CONTEXT]
        structure.sort(key=lambda t: (-t[1].priority, grid_group(t[1]), t[1].uid, t[0].kind != "pontoon",
                                      t[0].floating is not True, self.axes[t[0].uid].length > 27., t[0].uid))
        for pier, zone in structure:
            self.alongside(pier, zone)
        for f in sorted(self.features, key=lambda p: (-p.priority, p.uid)):
            if f.kind == "mooring_area" and f.alias is None:
                self.mooring_grid(f)
        return self.positions
