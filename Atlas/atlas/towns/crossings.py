"""Assemble measured bridge structures and mapped transport axes in British National Grid."""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from functools import lru_cache
import json
import math
from pathlib import Path
import re
import sqlite3
import time

import numpy as np
from pyogrio.raw import read as read_shapefile
import shapely as sh

from classify import distance, number
from crossings_extract import NAME_BRIDGE, ROAD_MAJOR, SUPPORT_TAGS
from extract import read_json


APP_ID = 1330858837
BRIDGE_VERSION = 1
SCHEMA = Path(__file__).with_name("crossings.sql")
REFERENCES = Path(__file__).with_name("crossing_references.json")
LINEAR = ("LineString", "MultiLineString")
BROAD_NAME = re.compile(r"\b(bridge|crossing|viaduct)\s+(road|street|lane|court|view|close|way)\b", re.I)
PARALLEL_NAME = re.compile(
    r"\s*(?:\((?:(?:east|west|north|south)\s+)?(?:cycleway|footway|carriageway)\)"
    r"|(?:north|south|east|west)\s+cantilever)\s*$", re.I
)

DESCRIPTION = {
    "suspension": "suspension", "suspended": "suspension",
    "cable-stayed": "cable_stayed", "cable_stayed": "cable_stayed", "cable stay": "cable_stayed",
    "arch": "arch", "arch_bridge": "arch", "segmental_arch": "arch", "tied_arch": "tied_arch",
    "humpback": "arch", "arch;beam": "arch", "beam": "beam", "girder": "beam",
    "box_girder": "box_girder", "truss": "truss", "cantilever": "cantilever",
    "viaduct": "viaduct", "pontoon": "pontoon", "floating": "pontoon",
    "bascule": "bascule", "swing": "swing", "lift": "vertical_lift",
    "vertical_lift": "vertical_lift", "transporter": "transporter",
    "covered": "covered", "slab": "slab", "simple-beam": "beam",
}
MAJOR_DESIGNS = frozenset(("suspension", "cable_stayed", "cantilever", "transporter",
                           "vertical_lift", "bascule", "tied_arch"))
LAYER = re.compile(r"^[+-]?[0-9]+$")


@dataclass
class Evidence:
    uid: str
    role: str
    transport: str | None
    tags: dict
    nodes: tuple
    geom: object
    source: str

    @property
    def layer(self):
        text = self.tags.get("layer", "")
        return int(text) if LAYER.fullmatch(text) else None

    @property
    def name(self):
        own = self.tags.get("bridge:name") or self.tags.get("name:en") or self.tags.get("name")
        if own and (self.role != "span" or self.tags.get("bridge:name") or
                    NAME_BRIDGE.search(own) and not BROAD_NAME.search(own)):
            return own

    @property
    def known(self):
        return bool(self.tags.get("heritage") or self.tags.get("wikidata") or self.tags.get("wikipedia"))


@dataclass
class Crossing:
    uid: str
    name: str | None
    items: list
    axes: list
    outline: object | None
    main: object
    design: str
    design_source: str
    material: str | None
    modes: str
    width: float
    width_source: str
    priority: int
    water: dict
    tags: dict


@dataclass
class Axis:
    geom: object
    mode: str
    width_m: float
    width_source: str
    parts: list


class Groups:
    def __init__(self, n):
        self.parent = list(range(n))
        self.rank = [0] * n

    def root(self, i):
        while self.parent[i] != i:
            self.parent[i] = self.parent[self.parent[i]]
            i = self.parent[i]
        return i

    def connect(self, i, j):
        a, b = self.root(i), self.root(j)
        if a == b:
            return
        if self.rank[a] < self.rank[b]:
            a, b = b, a
        self.parent[b] = a
        if self.rank[a] == self.rank[b]:
            self.rank[a] += 1


def name_key(name):
    if not name:
        return ""
    return re.sub(r"[^\w]+", "", re.sub(r"^the\s+", "", PARALLEL_NAME.sub("", name).casefold()))


def same_identity(a, b):
    return bool(a.tags.get("wikidata") and a.tags["wikidata"] == b.tags.get("wikidata"))


def similarity(a, b):
    if a.name and b.name:
        av, bv = name_key(a.name), name_key(b.name)
        if av == bv:
            return True
        if same_identity(a, b):
            return True
        aliases_a = (a.tags.get("alt_name", "") + ";" + a.tags.get("official_name", "")).split(";")
        aliases_b = (b.tags.get("alt_name", "") + ";" + b.tags.get("official_name", "")).split(";")
        return av in {name_key(n) for n in aliases_b} or bv in {name_key(n) for n in aliases_a}
    return True


def segment_width(item):
    t = item.tags
    tagged = distance(t.get("width"), maximum=90, minimum=.70)
    if tagged:
        return tagged, "OSM width"
    estimate = distance(t.get("est_width"), maximum=90, minimum=.70)
    if estimate:
        return estimate, "OSM estimated width"
    if item.transport == "rail":
        tracks = number(t.get("tracks") or t.get("rail:tracks"), maximum=12)
        if tracks and tracks >= 1:
            return round(4.25 * tracks, 2), "OSM track count"
        gauge = number(t.get("gauge"), maximum=2000)
        if gauge is not None:
            return round(max(2.05, 1.45 + gauge / 1000), 2), "OSM gauge estimate"
        return 4., "rail class estimate"
    if item.transport == "path":
        return (2.8 if t.get("highway") in ("cycleway", "pedestrian") else 2.05), "path class estimate"
    if item.transport == "aqueduct":
        return 5.0, "waterway class estimate"
    lanes = number(t.get("lanes"), maximum=20)
    if not lanes:
        forward = number(t.get("lanes:forward"), maximum=12)
        reverse = number(t.get("lanes:backward"), maximum=12)
        lanes = (forward or 0) + (reverse or 0)
    road_class = t.get("highway", "")
    if lanes:
        lane_width = 3.6 if road_class in ("motorway", "trunk", "primary") else 3.25
        shoulders = 1.45 if road_class == "motorway" else .76
        return round(lanes * lane_width + shoulders, 2), "OSM lane count estimate"
    road_width = {"motorway": 11.6, "trunk": 9.4, "primary": 8.9, "secondary": 7.9,
                  "tertiary": 7.1, "service": 4.8, "residential": 6.5,
                  "unclassified": 6.25, "motorway_link": 6.3, "trunk_link": 6.3}
    default = road_width.get(road_class, 5.9)
    if t.get("oneway") in ("yes", "1", "-1") and road_class not in ("motorway", "trunk"):
        default = min(default, 5.5)
    return default, "road class estimate"


def direction(line):
    if line.geom_type != "LineString" or line.length < .1:
        return None
    start, end = np.array(line.coords[0]), np.array(line.coords[-1])
    d = end - start
    length = np.linalg.norm(d)
    return d / length if length > .2 else None


def parallel(a, b, threshold=.78):
    d1, d2 = direction(a), direction(b)
    return d1 is None or d2 is None or abs(float(d1 @ d2)) >= threshold


def endpoint_outward(line, at_end):
    s = min(max(line.length * .32, 1), 8)
    here = line.interpolate(line.length if at_end else 0.)
    there = line.interpolate(line.length - s if at_end else s)
    d = np.array(there.coords[0]) - np.array(here.coords[0])
    size = float(np.linalg.norm(d))
    return d / size if size > .1 else None


def valid_layer(a, b):
    if a.layer is None or b.layer is None or a.layer == b.layer or same_identity(a, b):
        return True
    return (a.role != b.role and a.name and b.name and name_key(a.name) == name_key(b.name)
            and abs(a.layer - b.layer) <= 2)


def same_road_style(a, b):
    if a.transport != b.transport:
        return False
    a_ref, b_ref = a.tags.get("ref"), b.tags.get("ref")
    if a_ref and b_ref and a_ref != b_ref and not (a.name and b.name and similarity(a, b)):
        return False
    return True


def read_inputs(raw):
    records = {}
    relations = {}
    source = {}
    for f in sorted(raw.glob("*.json.gz")):
        root = read_json(f)
        region = "osm:" + f.name.removesuffix(".json.gz")
        source[region] = root["source"]
        for uid, role, mode, t, nodes, wkb in root["rows"]:
            g = sh.from_wkb(wkb)
            if uid not in records or (g.area, g.length, len(t)) > (
                    records[uid].geom.area, records[uid].geom.length, len(records[uid].tags)):
                records[uid] = Evidence(uid, role, mode, t, tuple(nodes), g, region)
        for uid, (t, role, members) in root["relations"].items():
            if uid not in relations or len(members) > len(relations[uid][2]):
                relations[uid] = t, role, members, region
    if not source:
        raise ValueError("No OSM bridge inventory")
    return records, relations, source


def assign_structures(spans, structures, relations):
    """Associate span ways with actual or explicitly grouped deck structures."""
    outline_ids = [i for i, st in enumerate(structures) if st.geom.area >= 10]
    inset = [structures[i].geom.buffer(2.4, quad_segs=2) for i in outline_ids]
    tree = sh.STRtree(inset)
    uid_slot = {st.uid: i for i, st in enumerate(structures)}
    explicit = defaultdict(set)
    for uid, (_, _, members, _) in relations.items():
        owner = uid_slot.get(uid)
        if owner is None:
            continue
        for member, relation_role in members:
            if relation_role not in ("inner", "support", "pier", "pylon", "abutment"):
                explicit[member].add(owner)
    found = {}
    for j, part in enumerate(spans):
        if part.uid in explicit:
            found[j] = min(explicit[part.uid])
            continue
        f = part.geom
        best = None
        for entry in tree.query(f, predicate="intersects"):
            i = outline_ids[entry]
            candidate = structures[i]
            if not valid_layer(part, candidate) or not similarity(part, candidate):
                continue
            occupancy = f.intersection(inset[entry]).length / f.length
            if occupancy < .66:
                continue
            if part.transport == "path" and not part.name and occupancy < .85:
                continue
            minrect = candidate.geom.minimum_rotated_rectangle
            xy = np.array(minrect.exterior.coords)
            delta = np.diff(xy, axis=0)
            lengths = np.hypot(delta[:, 0], delta[:, 1])
            if max(lengths) > 2.4 * min(lengths):
                lead = delta[np.argmax(lengths)]
                vec = direction(f)
                if vec is not None and abs(float(lead @ vec)) < .67 * max(lengths) and not part.name:
                    continue
            score = (int(bool(part.name and candidate.name)), occupancy, -candidate.geom.area, -i)
            if best is None or score > best[0]:
                best = score, i
        if best is not None:
            found[j] = best[1]
    return found


def build_groups(spans, structures, relations):
    groups = Groups(len(spans) + len(structures))
    owner = assign_structures(spans, structures, relations)
    for span, shape in owner.items():
        groups.connect(span, len(spans) + shape)
    structure_slots = {item.uid: i for i, item in enumerate(structures)}
    for rel, (_, _, members, _) in relations.items():
        if rel in structure_slots:
            for member, _ in members:
                if member in structure_slots and structures[structure_slots[member]].role == "structure":
                    groups.connect(len(spans) + structure_slots[rel], len(spans) + structure_slots[member])
    # Unnamed adjacent bridge ways can join at their real OSM endpoint only
    # when transport mode, level and tangent support the same crossing.
    node_members = defaultdict(list)
    for i, span in enumerate(spans):
        for end, node_id in enumerate(span.nodes):
            if node_id:
                node_members[node_id].append((i, end))
    for common in node_members.values():
        for k, (a, i) in enumerate(common):
            for b, j in common[k+1:]:
                x, y = spans[a], spans[b]
                if a == b or not valid_layer(x, y) or not similarity(x, y) or not same_road_style(x, y):
                    continue
                if a in owner and b in owner and groups.root(a) != groups.root(b):
                    continue
                v, w = endpoint_outward(x.geom, i), endpoint_outward(y.geom, j)
                if v is not None and w is not None and float(v @ w) < -.52:
                    groups.connect(a, b)

    # Parallel carriageways and named segments may lie several metres apart.
    # A consistent name or Wikidata ID links them without relying on road class.
    named = defaultdict(list)
    for i, item in enumerate([*spans, *structures]):
        if item.name:
            named[name_key(item.name)].append(i)
        if item.tags.get("wikidata"):
            named[item.tags["wikidata"]].append(i)
    every = spans + structures
    for same_name in named.values():
        if len(same_name) < 2:
            continue
        values = [every[i].geom for i in same_name]
        tree = sh.STRtree(values)
        for a, first in enumerate(values):
            for b in tree.query(first.buffer(75, quad_segs=2), predicate="intersects"):
                if b <= a:
                    continue
                i, j = same_name[a], same_name[b]
                x, y = every[i], every[j]
                if x.role == "pier" or y.role == "pier" or not valid_layer(x, y):
                    continue
                nearby_decks = same_identity(x, y) or (
                    x.name and y.name and name_key(x.name) == name_key(y.name))
                if x.role == "span" and y.role == "span" and (
                        not nearby_decks and not same_road_style(x, y) or not parallel(x.geom, y.geom, .66)):
                    continue
                groups.connect(i, j)
    result = defaultdict(list)
    for i, item in enumerate(every):
        result[groups.root(i)].append(item)
    return result.values()


def relation_shapes(records, relations):
    result = []
    for uid, (t, role, members, source) in relations.items():
        if uid in records or role != "structure":
            continue
        geometry_parts = [records[m].geom for m, relation_role in members if m in records
                          and records[m].role != "support" and relation_role != "inner"]
        if not geometry_parts:
            continue
        union = sh.union_all(geometry_parts)
        result.append(Evidence(uid, "structure", None, t, (), union, source))
    return result


def line_parts(items, mode):
    lines = [item for item in items if item.role == "span" and item.transport == mode]
    if not lines:
        return []
    # Merge joined segments without forcing separated carriageways into a
    # synthetic centreline or dissolving their geometry into a convex hull.
    together = sh.line_merge(sh.union_all([item.geom for item in lines]))
    chains = [g for g in sh.get_parts(together) if g.geom_type == "LineString" and g.length >= 4]
    result = []
    for chain in chains:
        envelope = chain.buffer(.60, quad_segs=2)
        own = [item for item in lines if envelope.intersection(item.geom).length >= .50 * item.geom.length]
        supplied = [(segment_width(item), item.geom.length) for item in own]
        if supplied:
            (width, provenance), _ = max(supplied, key=lambda v: ("class estimate" not in v[0][1], v[1]))
        else:
            width, provenance = {"road": 7.5, "rail": 4., "path": 2.05, "aqueduct": 5.}[mode], "transport estimate"
        result.append(Axis(chain, mode, width, provenance, own))
    return sorted(result, key=lambda a: (-a.geom.length, a.geom.wkb))


def longest_source_line(items):
    shapes = []
    for item in items:
        if item.role not in ("structure", "pier"):
            continue
        shapes.extend(g for g in sh.get_parts(item.geom) if g.geom_type == "LineString")
    if not shapes:
        return None
    merged = sh.line_merge(sh.union_all(shapes))
    parts = [g for g in sh.get_parts(merged) if g.geom_type == "LineString"]
    return max(parts, key=lambda g: g.length) if parts else None


def outline_axis(outline):
    # Last resort for a surveyed outline without a mapped traffic way. Label
    # this derived axis separately from real lane or track centre lines.
    if not outline or outline.is_empty:
        return None
    if outline.geom_type == "MultiPolygon":
        outline = max(sh.get_parts(outline), key=lambda g: g.area)
    rectangle = outline.minimum_rotated_rectangle
    if rectangle.geom_type != "Polygon":
        return None
    coords = np.array(rectangle.exterior.coords)[:4]
    edges = np.roll(coords, -1, axis=0) - coords
    first = int(np.argmin(np.linalg.norm(edges, axis=1)))
    a = .5 * (coords[first] + coords[(first + 1) % 4])
    b = .5 * (coords[(first + 2) % 4] + coords[(first + 3) % 4])
    axes = sh.get_parts(outline.intersection(sh.LineString([a, b])))
    return max((g for g in axes if g.geom_type == "LineString"), key=lambda g: g.length, default=None)


def cross_section_width(line, outline):
    sections = []
    for frac in (.21, .32, .43, .54, .65, .76):
        s = line.length * frac
        here = np.array(line.interpolate(s).coords[0])
        p = np.array(line.interpolate(max(0, s - 5)).coords[0])
        q = np.array(line.interpolate(min(line.length, s + 5)).coords[0])
        tangent = q - p
        norm = np.linalg.norm(tangent)
        if norm < .1:
            continue
        normal = np.array([-tangent[1], tangent[0]]) / norm
        cross = sh.LineString([here - 70 * normal, here + 70 * normal])
        parts = [g for g in sh.get_parts(outline.intersection(cross))
                 if g.geom_type == "LineString" and g.distance(sh.Point(here)) <= 1.2]
        if parts:
            width = max(g.length for g in parts)
            if 1. <= width <= 130.:
                sections.append(width)
    if len(sections) >= 3:
        return round(float(np.median(sections)), 2)


def classify_structure(items, name):
    for key in ("bridge:movable", "bridge:structure", "bridge", "seamark:bridge:category"):
        votes = Counter(DESCRIPTION[value] for item in items
                        if (value := item.tags.get(key, "").lower()) in DESCRIPTION)
        if votes:
            return votes.most_common(1)[0][0], "OSM " + key
    lname = (name or "").lower()
    cases = (("suspension bridge", "suspension"), ("transporter bridge", "transporter"),
             ("swing bridge", "swing"), ("lift bridge", "vertical_lift"),
             ("arch bridge", "arch"), ("viaduct", "viaduct"),
             ("pontoon", "pontoon"))
    for text, value in cases:
        if text in lname:
            return value, "OSM name"
    if any(item.role == "pier" for item in items):
        return "pier", "OSM man_made"
    return "unspecified", "undetermined"


def sheet_key(x, y):
    e = math.floor(x / 100000)
    n = math.floor(y / 100000)
    a = (19 - n) - (19 - n) % 5 + (e + 10) // 5
    b = (19 - n) * 5 % 25 + e % 5
    if not 0 <= a < 25 or not 0 <= b < 25:
        return None
    return chr(65 + a + int(a >= 8)) + chr(65 + b + int(b >= 8))


def sheet_bounds(bounds):
    x0, y0, x1, y1 = bounds
    result = set()
    for e in range(math.floor(x0 / 100000), math.floor(x1 / 100000) + 1):
        for n in range(math.floor(y0 / 100000), math.floor(y1 / 100000) + 1):
            label = sheet_key(e * 100000, n * 100000)
            if label:
                result.add(label)
    return sorted(result)


class WaterIndex:
    def __init__(self, vector):
        self.vector = vector

    @lru_cache(maxsize=12)
    def sheet(self, label, kind):
        shp = self.vector / f"{label}_{kind}.shp"
        if not shp.is_file():
            return (), sh.STRtree([])
        rows = read_shapefile(shp, columns=[])
        if rows[0]["crs"] != "EPSG:27700":
            raise ValueError(f"Unexpected CRS for {shp.name}")
        g = sh.from_wkb(rows[2], on_invalid="ignore")
        return g, sh.STRtree(g)

    def surfaces(self, line):
        result = {}
        for kind in ("TidalWater", "Foreshore", "SurfaceWater_Area"):
            pieces = []
            for label in sheet_bounds(line.bounds):
                geometries, tree = self.sheet(label, kind)
                for i in tree.query(line):
                    g = geometries[i]
                    if not g.is_valid:
                        g = sh.make_valid(g)
                    if g.intersects(line):
                        pieces.append(line.intersection(g))
            result[kind] = sh.union_all(pieces)
        return result

    def station_classes(self, points, width):
        tangent = np.gradient(points, axis=0)
        normal = tangent[:, [1, 0]] * [-1., 1.]
        normal /= np.maximum(.05, np.linalg.norm(normal, axis=1))[:, None]
        near = max(8., .64 * width + 5.)
        far = max(16., 1.10 * width + 8.)
        offsets = np.array([0., -near, near, -far, far])
        stencil = points[:, None, :] + normal[:, None, :] * offsets[None, :, None]
        flat = stencil.reshape(-1, 2)
        env = sh.box(*flat.min(axis=0), *flat.max(axis=0))
        observed = np.full(len(flat), "", dtype=object)
        kinds = (("SurfaceWater_Area", "freshwater"), ("Foreshore", "foreshore"), ("TidalWater", "tidal"))
        for dataset, label in kinds:
            mask = np.zeros(len(flat), dtype=bool)
            for square in sheet_bounds(env.bounds):
                geometries, tree = self.sheet(square, dataset)
                for i in tree.query(env):
                    region = geometries[i]
                    if not region.is_valid:
                        region = sh.make_valid(region)
                    mask |= sh.intersects_xy(region, flat[:, 0], flat[:, 1])
            observed[mask] = label
        matrix = observed.reshape(len(points), -1)
        result = matrix[:, 0].copy()
        confidence = np.where(result != "", "OS directly under axis", None).astype(object)
        # OpenMap Local often cuts a polygon hole for a mapped bridge.
        # Require a compatible water class on both sides before spanning it.
        for i, row in enumerate(matrix):
            if result[i]:
                continue
            left = {row[1], row[3]} - {""}
            right = {row[2], row[4]} - {""}
            estuary = {"foreshore", "tidal"}
            if left & estuary and right & estuary:
                result[i] = "tidal" if "tidal" in left | right else "foreshore"
            elif "freshwater" in left and "freshwater" in right:
                result[i] = "freshwater"
            if result[i]:
                confidence[i] = "OS on both sides"
        return np.where(result == "", None, result), confidence

    def summarize(self, line, width=None):
        surfaces = self.surfaces(line)
        out = {kind: round(g.length, 2) for kind, g in surfaces.items() if not g.is_empty}
        if width is not None:
            distance = np.linspace(0., line.length, int(math.ceil(line.length / 16)) + 2)
            points = sh.get_coordinates(sh.line_interpolate_point(line, distance))
            kinds, evidence = self.station_classes(points, width)
            step = float(distance[1] - distance[0])
            for kind in ("tidal", "foreshore", "freshwater"):
                count = int(((kinds == kind) & (evidence == "OS on both sides")).sum())
                if count:
                    out[kind + "_adjacent_m"] = round(min(line.length, count * step), 2)
        return out


def choose_geometry(group, water, references):
    structures = [item for item in group if item.role in ("structure", "pier")]
    candidates = [item.geom for item in structures if item.geom.area >= 7.]
    outline = sh.union_all(candidates) if candidates else None
    axes = [axis for mode in ("road", "rail", "aqueduct", "path") for axis in line_parts(group, mode)]
    longest = max((axis.geom.length for axis in axes), default=0.)
    axes.sort(key=lambda axis: (
        not (axis.mode in ("rail","road") and axis.geom.length >= .77 * longest),
        -axis.geom.length, axis.mode, axis.geom.wkb
    ))
    if not axes:
        line = longest_source_line(group)
        mode = "alignment"
        if line is None and outline is not None:
            line = outline_axis(outline)
            mode = "outline_axis"
        if line is None or line.length < 6.:
            return None
        width = cross_section_width(line, outline) if outline is not None else None
        axes = [Axis(line, mode, width or 5., "OSM outline section" if width else "structure estimate", [])]
    main = axes[0].geom
    canonical = max(group, key=lambda item: (
        bool(item.name), item.role in ("structure", "pier"), item.role == "structure",
        item.known, len(item.tags), item.geom.length, item.uid
    ))
    name = canonical.name
    known = any(part.known for part in group)
    design, design_source = classify_structure(group, name)
    reference = next((references[tag] for item in [canonical, *group]
                      if (tag := item.tags.get("wikidata")) in references), None)
    if reference:
        design = reference.get("design", design)
        design_source = "published engineering description"
    width = cross_section_width(main, outline) if outline is not None else None
    width_source = "OSM outline section"
    tagged_widths = [w for item in structures if (w := distance(item.tags.get("width"), maximum=130, minimum=1.))]
    if tagged_widths:
        width = max(tagged_widths)
        width_source = "OSM structure width"
    if not width:
        width, width_source = axes[0].width_m, axes[0].width_source
    material = next((item.tags.get("bridge:material") or item.tags.get("material")
                     for item in [canonical, *structures, *group]
                     if item.tags.get("bridge:material") or item.tags.get("material")), None)
    if reference:
        material = reference.get("structural_material", material)
    length = main.length
    strong = design in MAJOR_DESIGNS or known and length >= 37. or length >= 225.
    if not strong and not name and length < (80. if axes[0].mode == "path" else 34.):
        return None
    if not strong and name and length < (17. if known else 31.):
        return None
    wet = water.summarize(main, width=width if strong or name else None)
    river_m = max(wet.values(), default=0.)
    if reference or length >= 210. or design in MAJOR_DESIGNS and name or known and name and length >= 70:
        priority = 4
    elif name and (length >= 75. or river_m >= 24. or known) or length >= 145 or design == "viaduct":
        priority = 3
    elif length >= 70. or (river_m >= max(10., .25 * length) and axes[0].mode != "path"):
        priority = 2
    elif name and river_m >= 7.:
        priority = 2
    else:
        return None
    modes = ",".join(sorted({axis.mode for axis in axes}))
    important_tags = dict(canonical.tags)
    for item in sorted(group, key=lambda it: -it.geom.length):
        for k, v in item.tags.items():
            if k not in ("name", "name:en", "name:cy", "name:gd") and k not in important_tags:
                important_tags[k] = v
    if name:
        important_tags["name"] = name
    if reference:
        important_tags["reviewed_reference"] = reference
    return Crossing(uid=canonical.uid, name=name, items=group, axes=axes, outline=outline, main=main,
                    design=design, design_source=design_source, material=material, modes=modes,
                    width=width, width_source=width_source, priority=priority, water=wet, tags=important_tags)


def support_groups(bridges, supports, relations):
    geometries = [b.main.buffer(min(70., max(12., b.width * .72)), quad_segs=2) for b in bridges]
    tree = sh.STRtree(geometries)
    known = {item.uid: j for j, bridge in enumerate(bridges) for item in bridge.items}
    explicit = {}
    for parent, (_, _, members, _) in relations.items():
        if parent not in known:
            continue
        for uid, role in members:
            if role in SUPPORT_TAGS or role in ("support", "foundations"):
                explicit[uid] = known[parent]
    assigned = defaultdict(list)
    for s in supports:
        pt = s.geom.representative_point()
        if s.uid in explicit:
            assigned[explicit[s.uid]].append((s, "OSM relation member", 1.))
            continue
        choices = []
        for j in tree.query(pt, predicate="intersects"):
            b = bridges[j]
            d = b.main.distance(pt)
            station = b.main.project(pt)
            if station <= .1 or station >= b.main.length - .1:
                continue
            if s.name and b.name and name_key(b.name) not in name_key(s.name) and name_key(s.name) not in name_key(b.name):
                continue
            choices.append((d / max(4.5, b.width), d, int(j)))
        choices.sort()
        if choices and (len(choices) == 1 or choices[0][0] < choices[1][0] * .78):
            rel, d, idx = choices[0]
            assigned[idx].append((s, "OSM mapped support proximity", round(max(.3, 1 - rel * .54), 3)))
    return assigned


def wkb(geometry):
    return sh.to_wkb(geometry, byte_order=1) if geometry is not None else None


def json_text(data):
    return json.dumps(data, ensure_ascii=False, sort_keys=True, separators=(",", ":"))


def documentary_layout(bridge, actual_supports):
    ref = bridge.tags.get("reviewed_reference", {})
    scheme = ref.get("documentary_station_scheme")
    pylon_height = ref.get("pylon_height_m")
    if sum(s.tags.get("bridge:support") in ("pylon", "tower") for s, _, _ in actual_supports) >= 2:
        return
    if not scheme:
        return
    main_span = ref["main_spans_m"][0]
    line = bridge.main
    extent = line.length
    start, finish = line.coords[0], line.coords[-1]
    if scheme == "north_south_side_spans":
        start_side = "north" if start[1] >= finish[1] else "south"
        first, second = [ref[f"{side}_side_span_m"] for side in (
            start_side, "south" if start_side == "north" else "north"
        )]
    elif scheme == "cable_section_between_approaches":
        start_side = "east" if start[0] >= finish[0] else "west"
        side = .5 * (ref["cable_section_m"] - main_span)
        first, second = [side + ref[f"{end}_viaduct_m"] for end in (
            start_side, "west" if start_side == "east" else "east"
        )]
    elif scheme == "main_span_only":
        first = second = 0.
        if isinstance(pylon_height, list) and start[0] < finish[0]:
            pylon_height = pylon_height[::-1]
    elif scheme == "eastern_approach_and_side_spans":
        west, east = ref["side_spans_m"]
        east += ref["east_approach_m"]
        first, second = (west, east) if start[0] < finish[0] else (east, west)
    else:
        return
    mapped_total = first + main_span + second
    discrepancy = abs(extent - mapped_total)
    if discrepancy > max(14., .045 * mapped_total):
        return
    for i, station in enumerate((extent * first / mapped_total,
                                 extent * (first + main_span) / mapped_total)):
        point = line.interpolate(station)
        if any(point.distance(s.geom) < max(11., discrepancy / 2) and
               s.tags.get("bridge:support") in ("pylon", "tower") for s, _, _ in actual_supports):
            continue
        h = pylon_height[i] if isinstance(pylon_height, list) else pylon_height
        yield (i + 1, "pylon", round(station, 2), round(point.x, 3), round(point.y, 3),
               h, ref.get("pylon_height_reference"), round(max(4, discrepancy * .56), 2),
               "published layout projected along OSM axis")


def write_database(dest, bridges, mapped_support, sources, vector):
    stage = dest.with_suffix(dest.suffix + ".part")
    if stage.exists():
        stage.unlink()
    with sqlite3.connect(stage) as db:
        db.executescript(SCHEMA.read_text())
        db.executemany("INSERT INTO source VALUES (?,?)",
                       ((key, json_text(value)) for key, value in sorted(sources.items())))
        db.executemany("INSERT INTO meta VALUES (?,?)", (
            ("crs", "EPSG:27700"),
            ("odbl", "© OpenStreetMap contributors via Geofabrik. Open Database Licence 1.0."),
            ("os", "Contains OS data © Crown copyright and database right 2026. Open Government Licence v3.0."),
            ("geometry", "Little-endian WKB. Axis and width evidence separately identified."),
        ))
        for i, bridge in enumerate(bridges, 1):
            supports = mapped_support.get(i - 1, ())
            indexed = [axis.geom for axis in bridge.axes]
            if bridge.outline is not None:
                indexed.append(bridge.outline)
            indexed.extend(s.geom for s, _, _ in supports)
            bounds = sh.total_bounds(indexed)
            anchor = bridge.main.interpolate(.50, normalized=True)
            db.execute("INSERT INTO bridge VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)", (
                i, bridge.uid, bridge.name, bridge.priority, bridge.design, bridge.design_source,
                bridge.material, bridge.modes, round(bridge.main.length, 2), bridge.width,
                bridge.width_source, round(anchor.x, 3), round(anchor.y, 3), wkb(bridge.main),
                wkb(bridge.outline), json_text(bridge.water), json_text(bridge.tags)
            ))
            db.execute("INSERT INTO bounds VALUES (?,?,?,?,?)", (i, bounds[0], bounds[2], bounds[1], bounds[3]))
            for j, axis in enumerate(bridge.axes):
                db.execute("INSERT INTO axis VALUES (?,?,?,?,?,?,?,?)", (
                    i, j, axis.mode, round(axis.geom.length, 2), axis.width_m, axis.width_source,
                    wkb(axis.geom), json_text([item.uid for item in axis.parts])
                ))
            for part in sorted(bridge.items, key=lambda item: item.uid):
                db.execute("INSERT INTO part VALUES (?,?,?,?,?,?,?,?,?)", (
                    i, part.uid, part.role, part.source, part.transport, part.layer, wkb(part.geom),
                    json_text(part.tags), json_text(part.nodes)
                ))
            for support, evidence, confidence in sorted(supports, key=lambda r: r[0].uid):
                p = support.geom.representative_point()
                station = bridge.main.project(p)
                kind = support.tags.get("bridge:support") or support.tags.get("man_made", "support")
                db.execute("INSERT INTO support VALUES (?,?,?,?,?,?,?,?,?,?,?,?)", (
                    i, support.uid, kind, support.source, round(station, 2), round(p.x, 3), round(p.y, 3),
                    distance(support.tags.get("height"), maximum=300, minimum=.3),
                    evidence, confidence, wkb(support.geom), json_text(support.tags)
                ))
            db.executemany("INSERT INTO layout_hint VALUES (?,?,?,?,?,?,?,?,?,?)", (
                (i, *hint) for hint in documentary_layout(bridge, supports)
            ))
        attach_os_alignment(db, vector, bridges)
        db.execute("ANALYZE")
        db.commit()
        if db.execute("PRAGMA quick_check").fetchone()[0] != "ok" or db.execute("PRAGMA foreign_key_check").fetchone():
            raise RuntimeError("Bridge database integrity check failed")
    stage.replace(dest)


def attach_os_alignment(db, vector, bridges):
    # Surveyed transport lines give independent horizontal alignment for the
    # largest bridges. The OSM network remains the source of way identities.
    by_sheet = defaultdict(list)
    for i, bridge in enumerate(bridges, 1):
        if bridge.main.length < 595 and not bridge.tags.get("reviewed_reference"):
            continue
        for j, axis in enumerate(bridge.axes):
            if axis.mode not in ("road", "rail") or axis.geom.length < 110:
                continue
            radius = min(13., max(5.5, .6 * axis.width_m))
            corridor = axis.geom.buffer(radius, quad_segs=2, cap_style="flat")
            for sheet in sheet_bounds(corridor.bounds):
                by_sheet[sheet, axis.mode].append((i, j, axis, corridor))
    inserts = {}
    for (sheet, mode), items in sorted(by_sheet.items()):
        name = "Road" if mode == "road" else "RailwayTrack"
        path = vector / f"{sheet}_{name}.shp"
        if not path.is_file():
            continue
        regions = [item[3] for item in items]
        limits = sh.total_bounds(regions)
        tree = sh.STRtree(regions)
        fields = ["ID", "CLASSIFICA", "DRAWLEVEL", "DISTNAME", "ROADNUMBER"] if mode == "road" else ["ID", "CLASSIFICA"]
        data = read_shapefile(path, columns=fields, bbox=tuple(limits))
        if data[0]["crs"] != "EPSG:27700":
            raise ValueError(f"Unexpected BNG source for {path.name}")
        survey = sh.from_wkb(data[2], on_invalid="ignore")
        cols = {key: ar for key, ar in zip(data[0]["fields"], data[3])}
        for index, slot in tree.query(survey).T:
            os_line = survey[index]
            i, j, axis, corridor = items[slot]
            if not isinstance(os_line, (sh.LineString, sh.MultiLineString)) or os_line.length < 9:
                continue
            clipped = corridor.intersection(os_line)
            if clipped.length < max(18., min(50., .07 * axis.geom.length)):
                continue
            best = max((line for line in sh.get_parts(clipped) if line.geom_type == "LineString"),
                       key=lambda line: line.length, default=None)
            if best is None or best.length < 18 or not parallel(axis.geom, best, .54):
                continue
            coordinates = sh.line_interpolate_point(best, [.22, .50, .78], normalized=True)
            misfit = float(np.median(sh.distance(coordinates, axis.geom)))
            if misfit > 8.5:
                continue
            row = {key.lower(): str(values[index]) for key, values in cols.items()
                   if key != "ID" and values[index] is not None}
            uid = str(cols["ID"][index])
            key = i, j, uid
            previous = inserts.get(key)
            if previous is None or best.length > previous[0]:
                inserts[key] = (best.length, path.name, wkb(best), round(misfit, 2), json_text(row))
    db.executemany("INSERT INTO os_axis_part VALUES (?,?,?,?,?,?,?,?)", (
        (i, j, uid, evidence[1], evidence[2], round(evidence[0], 2), evidence[3], evidence[4])
        for (i, j, uid), evidence in sorted(inserts.items())
    ))


def build(args):
    start = time.monotonic()
    records, relations, sources = read_inputs(args.raw)
    span = [r for r in records.values() if r.role == "span" and r.transport and r.geom.geom_type == "LineString"]
    structures = [r for r in records.values() if r.role in ("structure", "pier") and r.geom.geom_type != "Point"]
    structures += relation_shapes(records, relations)
    supports = [r for r in records.values() if r.role == "support"]
    print(len(span), "OSM transport spans", len(structures), "structures", len(supports),
          "explicit support records", flush=True)
    groups = build_groups(span, structures, relations)
    water = WaterIndex(args.vector)
    references = json.loads(REFERENCES.read_text())
    bridges = []
    for result in groups:
        bridge = choose_geometry(result, water, references)
        if bridge is not None:
            bridges.append(bridge)
    bridges.sort(key=lambda b: (-b.priority, -(b.main.length), b.uid))
    print(len(bridges), "selected crossings; priorities", dict(Counter(b.priority for b in bridges)), flush=True)
    mapped_support = support_groups(bridges, supports, relations)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    write_database(args.output, bridges, mapped_support, sources, args.vector)
    print("Published", args.output, args.output.stat().st_size,
          "with", sum(map(len, mapped_support.values())), "mapped supports",
          "seconds", round(time.monotonic() - start, 1), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("vector", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args)


if __name__ == "__main__":
    main()
