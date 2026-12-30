"""Build defensive placement clearances from existing club and ground layers."""

from __future__ import annotations

from collections import defaultdict
from dataclasses import dataclass
from functools import lru_cache
import json
from math import floor
from pathlib import Path
import struct
import zlib

import numpy as np
import shapely as sh

from ... import landuse, turf
from ..airfields.selection import make_plan
from ..model import polygons


# Lasham, Parham, Ringmer, Odiham and Bognor are authored in the current club
# dataset. Their physical scenery extents are also in the legacy geometry.
EXCLUDE_SITES = frozenset(("Lasham", "Parham", "Ringmer", "Odiham", "Bognor Airfield", "Challock"))
DOCUMENTS = {
    "Portmoak": "https://pilots.scottishglidingcentre.co.uk/airfieldmanual/3._portmoak_airfield_and_facilities",
    "Feshiebridge": "https://www.gliding.org/clubhistory",
    "Talgarth": "https://www.blackmountainsgliding.co.uk/pilot-briefing/airfield-details/",
}
_RECORD = struct.Struct("<qBBfI")
_ROAD_KINDS = frozenset(range(1, 20)) | {21, 22, 25, 26, 71, 72, 73, 74, 76}
_HALF_WIDTH = {1: 6.3, 2: 5.2, 3: 4.6, 4: 3.9, 5: 3.35, 6: 3.0, 7: 2.75, 8: 1.9, 9: 1.7,
              10: 1.6, 11: 1.45, 12: 1.05, 13: .92, 14: 1.25, 15: .92, 16: 3.1,
              17: 3.3, 18: 3.0, 19: 2.9, 21: 6., 22: 16., 25: 2.9, 26: 1.1, 74: 1.6, 76: 1.9}


def union(items):
    return sh.union_all([g for g in items if g is not None and not g.is_empty])


def tiles(bounds):
    west, south, east, north = bounds
    x0 = floor((west - 64000.) / 12000.)
    x1 = floor((east - 64000.) / 12000.)
    y0 = floor((south + 4200.) / 12000.)
    y1 = floor((north + 4200.) / 12000.)
    return [(64000 + 12000 * x, -4200 + 12000 * y) for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)]


@lru_cache(maxsize=12)
def tile_records(root, x, y):
    packed = []
    seen = set()
    for path in sorted(root.glob(f"*/{x}_{y}.z")):
        source = path.parent.name
        if source.endswith(".new"):
            continue
        is_osm = source.startswith("osm_")
        with path.open("rb") as f:
            while length := f.read(4):
                payload = zlib.decompress(f.read(struct.unpack("<I", length)[0]))
                pos = 0
                while pos < len(payload):
                    ident, kind, flags, width, size = _RECORD.unpack_from(payload, pos)
                    pos += _RECORD.size
                    key = (kind, ident) if is_osm else None
                    if kind in _ROAD_KINDS and not (kind <= 26 and flags & 2):
                        if key is None or key not in seen:
                            packed.append((kind, width, payload[pos:pos + size]))
                            if key is not None:
                                seen.add(key)
                    pos += size
    if not packed:
        return [], [], [], None
    kinds, widths, blob = zip(*packed)
    g = sh.from_wkb(np.asarray(blob, dtype=object), on_invalid="ignore")
    okay = ~sh.is_missing(g) & ~sh.is_empty(g)
    kinds, widths, g = np.asarray(kinds)[okay], np.asarray(widths)[okay], g[okay]
    return kinds, widths, g, sh.STRtree(g)


def vector_clearance(root, bounds):
    area = sh.box(*bounds)
    out = defaultdict(list)
    for x, y in tiles(bounds):
        kinds, widths, geoms, index = tile_records(root, x, y)
        if index is None:
            continue
        for i in index.query(area, predicate="intersects"):
            g, k, width = geoms[i], int(kinds[i]), float(widths[i])
            if not sh.is_valid(g):
                g = sh.make_valid(g)
            if k in (71, 72):
                out["built"].append(g.buffer(3.5))
            elif k in (73,):
                out["water"].append(g.buffer(3.2))
            else:
                half = _HALF_WIDTH[k]
                if k == 76 and width:
                    half = min(max(half, width), 7.)
                elif 2.3 <= width <= 125.:
                    half = max(half, width * .5)
                gap = 20. if k == 22 else 3.6 if k in (16, 21, 74, 76) else 2.5 if k in (25, 26) else 1.55 if 10 <= k <= 15 else 2.35
                role = "flight" if k in (21, 22) else "water" if k in (25, 26) else "roads"
                out[role].append(g.buffer(half + gap, quad_segs=3, cap_style="flat"))
    return {key: union(value) for key, value in out.items()}


def airborne_guard(plan, ground_use, extra):
    protect = [plan.safety, plan.movement]
    for line in ground_use.get("strips", ()):
        poly, axis, width = line["geometry"], line["axis"], line["width_m"]
        if poly is not None:
            protect.append(poly.buffer(8., quad_segs=3))
        # Give every unresolved parallel approach the same conservative
        # visual clearance, including both ends and their flight fan.
        half = .5 * width + 9. if width else 29.
        protect.append(axis.buffer(half, quad_segs=4, cap_style="square", join_style="mitre"))
        a, b = axis.coords[0], axis.coords[-1]
        protect.extend(sh.Point(*point).buffer(max(27., half), quad_segs=5) for point in (a, b))
    for line in ground_use.get("taxiway_axes", ()):
        half = .5 * line["width_m"] + 4. if line["width_m"] else 7.1
        protect.append(line["axis"].buffer(half, quad_segs=3))
    protect.extend(p.buffer(3.5, quad_segs=3) for p in ground_use.get("taxiway", ()))
    protect.append(extra.get("flight"))
    return union(protect)


@dataclass
class Site:
    plan: object
    area: object
    facility: object
    documentary: str | None
    trailer: object
    rigging: object
    cubicles: object
    camping: object
    forbidden: object
    flight: object
    road: object
    water: object

    @property
    def name(self):
        return self.plan.label

    @property
    def id(self):
        return self.plan.location["id"]

    def context(self, body):
        if self.trailer.covers(body):
            return "mapped trailer park"
        if self.rigging.covers(body):
            return "mapped rigging area"
        if self.documentary:
            return "club documents trailer parking"
        return "repeated narrow objects in the mapped club compound"

    def clear(self, area):
        return self.area.covers(area) and not self.forbidden.intersects(area)


def new_site(db, label, loc, legacy, mapping, old_props, layer_root):
    plan = make_plan(db, loc, label, legacy)
    if label in EXCLUDE_SITES or plan.profile != "club":
        return None, "legacy, shared, open or historical site"

    exact = [f["geometry"] for f in plan.features if f["site_role"] == "trailer_parking" and f["geometry"].area > 10.]
    exact.extend(g for _uid, role, g in mapping if role in ("trailer_parking", "general_trailer_parking") and g.area > 10.)
    trailer = union(exact)
    rigging = union(g for _uid, role, g in mapping if role == "rigging" and g.area > 10.)
    camping = union(g for _uid, role, g in mapping if role == "camping" and g.area > 10.)
    facility = union(f["geometry"] for f in plan.features if f["site_role"] in
                     ("hangar", "clubhouse", "candidate_clubhouse", "club_facility_marker", "candidate_hangar") and
                     (f["site_role"] != "candidate_hangar" or f["confidence"] >= .64))
    if facility.is_empty and trailer.is_empty and rigging.is_empty:
        return None, "no mapped gliding facilities to constrain parking"
    site_bottom = plan.location["geometry_role"]
    radius = 190. if site_bottom == "boundary" else 115.
    active = plan.bounds.buffer(22. if site_bottom == "boundary" else 0., quad_segs=4)
    compound = facility.buffer(radius, quad_segs=4).intersection(active)
    compound = union((compound, trailer, rigging))
    if compound.is_empty or compound.area < 25.:
        return None, "no bounded club compound"
    if (compound.bounds[2] - compound.bounds[0]) * (compound.bounds[3] - compound.bounds[1]) > 1850000.:
        return None, "facilities are too dispersed for a focused survey"
    bounds = compound.buffer(18.).bounds
    indexed = vector_clearance(layer_root, bounds)
    ground_use = turf.read(*bounds)
    mapped_ground = landuse.read(*bounds)
    flight = airborne_guard(plan, ground_use, indexed)
    water = union((*mapped_ground.get("water", ()), indexed.get("water"))).buffer(3.1)
    roads = indexed.get("roads", sh.GeometryCollection())
    offices = union((plan.built.buffer(3.6), indexed.get("built")))
    parking = union(f["geometry"].buffer(3.5, quad_segs=4) for f in plan.features if f["site_role"] in
                    ("vehicle_parking", "aeronautical_parking") and not f["state"])
    parking = parking.union(union(mapped_ground.get("parking", ())).buffer(2.4)).difference(trailer.buffer(.4))
    central_aprons = union(f["geometry"].buffer(1.8) for f in plan.aprons if not f["state"]).difference(trailer.union(rigging))
    trees = union(mapped_ground.get("woodland", ())).buffer(-.85)
    socks = [f["geometry"] for f in plan.features if f["site_role"] == "windsock" and not f["state"]]
    socks.extend(legacy.socks[i] for i in legacy.sock_tree.query(compound.buffer(48.), predicate="intersects"))
    windsocks = union(p.buffer(29., quad_segs=5) for p in socks)
    prior = union(old_props.get(loc["id"], ())).buffer(2.6)
    forbidden = union((flight, water, roads, offices, parking, central_aprons, windsocks, trees,
                       camping, prior, legacy.maintained))
    potential = union(p for p in polygons(compound.difference(forbidden)) if p.area >= 28.)
    if potential.is_empty:
        return None, "no cleared parking space outside safety masks"
    return Site(plan, potential, facility, DOCUMENTS.get(label), trailer, rigging, parking, camping,
                forbidden, flight, roads, water), None


def stored_mapping(data):
    out = defaultdict(list)
    for loc, uid, role, blob in data["records"]:
        g = sh.from_wkb(bytes.fromhex(blob))
        if not g.is_empty:
            out[loc].append((uid, role, g))
    return out


def stored_props(path):
    result = defaultdict(list)
    if path.is_file():
        report = json.loads(path.read_text())
        for loc in report["locations"]:
            for asset in loc["static"]:
                coords = asset.get("static_clearance_polygon")
                if coords:
                    result[loc["location"]].append(sh.Polygon(coords))
    return result
