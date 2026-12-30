"""Assemble mapped gliding-field scenery into compact British National Grid plans."""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
import hashlib
from pathlib import Path
import re
import sqlite3
import json
import math
import time
import unicodedata

import numpy as np
from pyogrio import read_info
from pyogrio.raw import read
from pyproj.enums import TransformDirection
import shapely as sh

from collect_clubs import REFERENCES, TO_LONLAT, inventory
from classify import distance, heights
from crossings import sheet_bounds
from extract import read_json


SCHEMA = Path(__file__).with_name("schema.sql")
APP_ID = 1330858840
PUBLIC_ROLES = frozenset(("aerodrome", "airstrip", "club_area", "runway", "taxiway", "apron", "helipad",
                          "hangar", "windsock", "aeronautical_parking", "terminal", "control_tower", "holding_position",
                          "taxilane", "aircraft_parking", "trailer_parking", "clubhouse"))
AERO_LOCATIONS = frozenset(("aerodrome", "airstrip", "club_area"))
SOLID = frozenset(("building", "building_part", "hangar", "control_tower", "terminal", "clubhouse"))
NEAR_BUILDING = frozenset(("building", "building_part"))
IDENTITY_ALIASES = {
    "Drumshade": ("Kirriemuir", "Drumshade"),
    "Haresfield": ("Haresfield",),
    "Kenley": ("Kenley",),
    "Selby": ("Burn Gliding Club", "Burn airfield"),
    "Riseley": ("Sackville Farm",),
    "The Park": ("Bath Wilts N Dorset Gliding Club", "the Park"),
    "Falguzeon": ("Dumfries and District Gliding Club", "Falgunzeon", "Falguzeon"),
    "Nympsfield": ("Bristol Gloucestershire Gliding Club", "Nympsfield"),
    "Halesland": ("Mendip Gliding Club", "Halesland"),
    "RNS Culdrose & Predannack": ("RNAS Culdrose", "Culdrose"),
    "Lleweni Parc": ("Lleweni", "Glyndwr Soaring Club", "Lleweni Parc"),
    "Llantisilio": ("North Wales Gliding Club", "Llantisilio"),
    "Sutton Bank": ("Yorkshire Gliding Club", "Sutton Bank"),
    "Portmoak": ("Scottish Gliding Centre", "Portmoak"),
    "Long Mynd": ("Midland Gliding Club", "Long Mynd"),
    "Feshiebridge": ("Cairngorm Gliding Club", "Feshiebridge"),
    "Challock": ("Kent Gliding Club", "Challock"),
    "Talgarth": ("Black Mountains Gliding Club", "Talgarth"),
    "Snitterfield": ("Stratford on Avon Gliding Club", "Snitterfield"),
    "Parham": ("Southdown Gliding Club", "Parham"),
    "Dunstable": ("London Gliding Club", "Dunstable"),
    "Bognor Airfield": ("Bognor Regis", "Bognor"),
    "Rougham": ("Bury St Edmunds Airfield", "Rougham"),
    "Kirton In Lindsey": ("Kirton in Lindsey", "Kirton Lindsey"),
    "Thame": ("Haddenham", "Thame"),
    "RAF Yeovilton": ("Royal Naval Air Station Yeovilton", "RNAS Yeovilton", "Yeovilton"),
}
AIR_LABEL = re.compile(r"\b(gliding|aerodrome|airfield|airstrip|airport|flying club|glider|air park)\b", re.I)
STRIP_ID = re.compile(r"\b[0-3][0-9][LRC]?\s*[/\\-]\s*[0-3][0-9][LRC]?\b", re.I)


@dataclass
class Feature:
    uid: str
    role: str
    tags: dict
    shape: object
    source_uid: str
    family: str = "OSM"
    geometry_role: str = ""
    ident: int = 0

    def __post_init__(self):
        if not self.geometry_role:
            if self.shape.geom_type == "Point":
                self.geometry_role = "marker"
            elif self.shape.area:
                self.geometry_role = ("boundary" if self.role in AERO_LOCATIONS else
                                      "footprint" if self.role in SOLID else "surface")
            else:
                self.geometry_role = "alignment"

    @property
    def name(self):
        return self.tags.get("name")

    @property
    def origin(self):
        return self.shape.representative_point()

    @property
    def condition(self):
        if self.tags.get("site_type") == "historical":
            return "historical_site"
        if (self.tags.get("abandoned") == "yes" or self.tags.get("abandoned:aeroway") or
                self.tags.get("aeroway") == "abandoned"):
            return "mapped_abandoned"
        if (self.tags.get("disused") == "yes" or self.tags.get("disused:aeroway") or
                self.tags.get("aeroway") == "disused"):
            return "mapped_disused"
        return None


@dataclass
class Location:
    ident: int
    code: int
    label: str
    source: Feature | None
    evidence: str
    geom: object | None
    origin: object
    search: object
    raw: list
    features: list
    runway_pairs: list
    references: dict


def norm(text):
    folded = unicodedata.normalize("NFKD", (text or "").casefold())
    return "".join(c for c in folded if c.isalnum())


def name_score(name, targets):
    label = norm(name)
    if not label:
        return 0
    normalized = [norm(x) for x in targets]
    if label in normalized:
        return 4
    if any(len(k) >= 6 and (k in label or len(label) >= 7 and label in k) for k in normalized):
        return 3
    return 0


def stable_stats(path):
    with path.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    return {"name": path.name, "bytes": path.stat().st_size, "sha256": digest}


def raw_data(directory):
    records = {}
    sources = {}
    relations = {}
    site_items = defaultdict(set)
    for file in sorted(directory.glob("*.json.gz")):
        batch = read_json(file)
        source = "osm:" + file.name.removesuffix(".json.gz")
        sources[source] = ("OpenStreetMap", batch["source"])
        for uid, (role, t, wkb, sites) in batch["objects"].items():
            g = sh.from_wkb(wkb)
            old = records.get(uid)
            if old is None or (g.area, g.length, len(t)) > (old.shape.area, old.shape.length, len(old.tags)):
                records[uid] = Feature(uid, role, t, g, source)
            for site in sites:
                site_items[site].add(uid)
        for uid, (role, t, members) in batch["relations"].items():
            old = relations.get(uid)
            if old is None or len(members) > len(old[2]):
                relations[uid] = role, t, members, source
    if not sources:
        raise ValueError("No Gliding Club OSM extractions")
    return records, sources, relations, site_items


def normalize_axis(g):
    if g.geom_type == "LineString":
        return g
    if g.geom_type == "MultiLineString":
        return max(sh.get_parts(g), key=lambda part: part.length)
    return None


def runway_outline_axis(g):
    if g.geom_type == "MultiPolygon":
        g = max(sh.get_parts(g), key=lambda p: p.area)
    rect = g.minimum_rotated_rectangle
    if rect.geom_type != "Polygon":
        return None
    corners = np.array(rect.exterior.coords)[:4]
    edges = np.roll(corners, -1, axis=0) - corners
    i = int(np.argmin(np.linalg.norm(edges, axis=1)))
    start = (corners[i] + corners[(i + 1) % 4]) * .5
    end = (corners[(i + 2) % 4] + corners[(i + 3) % 4]) * .5
    if np.linalg.norm(end - start) < 45:
        return None
    trace = g.intersection(sh.LineString([start, end]))
    axis = normalize_axis(trace)
    if axis is not None and axis.length > 35:
        # Deterministic direction follows increasing easting, then northing.
        return sh.LineString(reversed(axis.coords)) if axis.coords[-1] < axis.coords[0] else axis


def seed_record(uid, seeds):
    if uid not in seeds:
        return None
    tags, shape = seeds[uid]
    return Feature(uid, tags.get("aeroway", "aerodrome"), tags, sh.from_geojson(shape), "osm_seed")


def local_roles(items, roles):
    return [f for f in items if f.role in roles]


def candidate_site(original, items, site_name, anchor):
    own_names = [site_name, *IDENTITY_ALIASES.get(site_name, ())]
    if original:
        own_names.append(original.name)
    possible = []
    for f in items:
        if f.role not in AERO_LOCATIONS:
            continue
        identity = name_score(f.name, own_names)
        original_id = bool(original and f.uid == original.uid)
        distance_to_map = f.shape.distance(anchor)
        if not original_id and not identity:
            continue
        if not original_id and distance_to_map > (2100 if identity == 4 else 1200):
            continue
        physical = f.shape.area >= 2500
        score = (identity * 4. + 1.2 * int(original_id) + 3.35 * int(physical)
                 + float(f.tags.get("gliding") == "yes") * .7
                 - distance_to_map / 720 - f.origin.distance(anchor) / 4300)
        if f.role == "club_area":
            score -= 2.2
            if site_name == "Feshiebridge" and physical and identity and f.shape.distance(anchor) <= 185:
                score += 4.7
        possible.append((score, f.shape.area, f.uid, f))
    if possible:
        f = max(possible, key=lambda v: v[:3])[-1]
        return f, "OSM matched boundary" if f.shape.area >= 2500 else "OSM matched marker"
    if original:
        return original, "OSM directory match retained for review"
    return None, "unresolved directory seed"


def runway_near_seed(near, point, source):
    runways = local_roles(near, ("runway",))
    if not runways:
        return []
    local = [f for f in runways if f.shape.distance(point) <= (440 if source else 255)]
    plausible = [f for f in local if f.shape.length >= 120]
    if not plausible:
        return []
    first = min(plausible, key=lambda f: (f.shape.distance(point), -f.shape.length, f.uid))
    return [f for f in runways if f.shape.distance(first.shape) <= 250 and
            f.origin.distance(point) <= 1250 and f.shape.length >= 90]


def source_context(record, origin, all_near):
    if record and record.shape.area >= 2500:
        return record.shape.buffer(175, quad_segs=3), "mapped field and nearby structures"
    lines = runway_near_seed(all_near, origin, record)
    if lines:
        return sh.union_all([f.shape.buffer(195, quad_segs=3) for f in lines] + [
            origin.buffer(275, quad_segs=3)]), "extent from mapped airfield evidence"
    if record is not None:
        return origin.buffer(440, quad_segs=3), "marker-based search extent"
    return origin.buffer(275, quad_segs=3), "directory seed search extent"


def infer_other_location(site_name, items, existing):
    if site_name != "RNS Culdrose & Predannack":
        return []
    candidates = [f for f in items if f.role in AERO_LOCATIONS and f.name and
                  "predannack" in f.name.lower() and (not existing or f.uid != existing.uid)]
    if not candidates:
        return []
    best = max(candidates, key=lambda f: (f.shape.area, bool(f.tags.get("icao")), f.uid))
    return [best]


def building_association(f, shape, airports, airport_distance, field, seed):
    if f.shape.area < 5.:
        return None
    p = f.origin
    if f.role in ("hangar", "clubhouse", "terminal", "control_tower"):
        if p.distance(shape) <= 35 and (field or p.distance(seed) <= 530):
            return f.role, "OSM explicit facility", .93
        return None
    if f.role == "building_part":
        return None
    if field and field.shape.area >= 2500:
        distance = p.distance(field.shape)
        if distance > 25 and airport_distance > 38:
            return None
    elif airport_distance > 36:
        return None
    if f.shape.area > 250000 or f.shape.area < 14:
        return None
    return "site_building", "mapped footprint near aviation features", .78 if airport_distance < 25 else .64


def documented_facility(feature, location):
    if feature.shape.area < 10:
        return None
    support = None
    for building in location.references.get("facilities", ()):
        if "uid" in building and feature.uid != building["uid"]:
            continue
        if "bng" in building and not feature.shape.covers(sh.Point(*building["bng"])):
            continue
        support = building
        break
    if support is None:
        return None
    feature.tags["name"] = support["name"]
    for key, value in support.get("height_tags", {}).items():
        if key not in feature.tags:
            feature.tags[key] = value
            feature.tags["documentary:" + key] = value
    evidence = support.get("evidence", "published designated building point inside mapped footprint")
    return support["role"], evidence, support.get("confidence", .98)


def association(f, loc, air_convex, boundary):
    geom, origin, seed = f.shape, f.origin, loc.origin
    air_distance = origin.distance(air_convex) if not air_convex.is_empty else math.inf
    if f.role in SOLID:
        if independent := documented_facility(f, loc):
            return independent
        if f.role == "clubhouse" and f.geometry_role == "marker" and loc.search.covers(origin):
            if origin.distance(seed) <= 530 or boundary is not None and origin.distance(boundary) <= 20:
                return "club_facility_marker", "OSM mapped club location marker", .89
        return building_association(f, loc.search, air_convex, air_distance, loc.source, seed)
    if f.role in AERO_LOCATIONS:
        return None
    if f.role in ("runway", "taxiway", "taxilane", "apron", "holding_position", "helipad"):
        if geom.area:
            share = geom.intersection(loc.search).area / geom.area
        elif geom.length:
            share = geom.intersection(loc.search).length / geom.length
        else:
            share = float(loc.search.covers(origin))
        if share < (.62 if f.role == "runway" else .78):
            return None
        if loc.source is None and origin.distance(seed) > 280 and air_distance > 25:
            return None
        evidence = ("published geographic alignment" if f.family == "Public documentary" else
                    "OSM mapped aviation geometry")
        return f.role, evidence, min(.98, .60 + .35 * share)
    if f.role == "windsock":
        if not loc.search.covers(origin) or (boundary is None and air_distance > 125 and origin.distance(seed) > 235):
            return None
        return "windsock", "OSM mapped windsock marker", .93
    if f.role in ("aeronautical_parking", "aircraft_parking", "trailer_parking"):
        if not loc.search.covers(origin) or (boundary is None and air_distance > 130 and origin.distance(seed) > 225):
            return None
        return f.role, "OSM aviation or trailer parking description", .91
    if f.role == "vehicle_parking":
        if not loc.search.covers(origin) or (air_distance > 110 and not AIR_LABEL.search(f.name or "")):
            return None
        if boundary is not None and origin.distance(boundary) > 88 and air_distance > 40:
            return None
        return "vehicle_parking", "mapped parking associated by proximity", .73
    return None


def active_aviation_near(loc):
    ids = ("runway", "taxiway", "taxilane", "apron", "aeronautical_parking", "hangar",
           "clubhouse", "control_tower", "aircraft_parking")
    areas = [f.shape for f in loc.raw if f.role in ids
             and f.shape.intersects(loc.search) and (f.shape.area or f.shape.length)]
    return sh.union_all(areas)


def documentary_features(name, details, sources, records, origin):
    uid = "public:" + norm(name)
    sources[uid] = "Public documentary", details
    if "bng" in details:
        point = sh.Point(*details["bng"])
        basis = "published BNG location"
    elif details.get("retain_directory_position"):
        point = origin
        basis = "directory position with independently identified site"
    else:
        return []
    tags = {"name": details["name"], "position_evidence": basis}
    if "site_type" in details:
        tags["site_type"] = details["site_type"]
    marker = Feature(uid + ":site", "site_position", tags, point, uid, "Public documentary")
    records[marker.uid] = marker
    if "centreline_lonlat" not in details:
        return [marker]
    axis = sh.LineString([TO_LONLAT.transform(lon, lat, direction=TransformDirection.INVERSE)
                          for lon, lat in details["centreline_lonlat"]])
    runway_tags = {"surface": details["surface"], "width": str(details["width_m"])}
    line = Feature(uid + ":line", "runway", runway_tags, axis, uid, "Public documentary")
    records.update({feature.uid: feature for feature in (marker, line)})
    return [marker, line]


def assemble_locations(site_data, records, seeds, site_items, sources, references):
    result = {}
    meta = {}
    idx = 0
    for name, row in site_data.items():
        code = row["code"]
        origin = sh.Point(*row["bn"])
        raw = [records[k] for k in sorted(site_items.get(name, ()))]
        previous_uid = row.get("osm")
        previous = records.get(previous_uid) or seed_record(previous_uid, seeds)
        match, explanation = candidate_site(previous, raw, name, origin)
        details = references.get(name, {})
        documentary = documentary_features(name, details, sources, records, origin) if details else []
        if documentary:
            raw.extend(documentary)
            if match is None:
                match = documentary[0]
                explanation = ("public documentary site position" if "bng" in details else
                               "documented site identity with directory position")
        scope_status = None
        if name == "Isle of Man" and match is None:
            scope_status = "outside the available British survey inputs"
        locations = []
        for picked in [match, *infer_other_location(name, raw, match)]:
            point = picked.origin if picked else origin
            shape, evidence = source_context(picked, point, raw)
            if picked and picked.family == "Public documentary":
                evidence = picked.tags["position_evidence"]
                # Extend the field window only to an explicitly identified
                # surviving aviation structure in the documentary dataset.
                extras = [sh.Point(*f["bng"]).buffer(65) for f in details.get("facilities", ()) if "bng" in f]
                if extras:
                    shape = sh.union_all([shape, *extras])
            if picked and picked.uid not in records:
                records[picked.uid] = picked
            idx += 1
            loc = Location(idx, code, picked.name if picked and picked.name else name, picked,
                           evidence, picked.shape if picked else None, point, shape, raw, [], [], details)
            active = active_aviation_near(loc)
            boundary = picked.shape if picked and picked.shape.area >= 2500 else None
            for f in raw:
                if not f.shape.intersects(shape):
                    continue
                action = association(f, loc, active, boundary)
                if action:
                    loc.features.append((f, *action))
            if target := details.get("facility_uid"):
                facility = records.get(target)
                if facility and facility.shape.covers(sh.Point(*details["facility_bng"])):
                    loc.features.append((facility, "clubhouse", "Historic England listed clubhouse and hangar footprint", .99))
                    facility.tags["name"] = details["facility_name"]
                    loc.features = [
                        (feature, role, evidence, confidence) for feature, role, evidence, confidence in loc.features
                        if feature.uid != facility.uid or role == "clubhouse"
                    ]
            locations.append(loc)
            result[idx] = loc
        if scope_status:
            explanation = scope_status
        elif match is None and any(loc.features for loc in locations):
            explanation = "unresolved site identity with nearby mapped aviation evidence"
        status_note = references.get(name, {}).get("note")
        if status_note is None and match and previous_uid and previous_uid != match.uid:
            status_note = "Source match identifier changed during geometry review."
        meta[code] = (name, origin.x, origin.y, match.uid if match and match.family == "OSM" else None,
                      match.name if match else None, explanation, status_note)
    return result, meta


def dominant_rect(g):
    if g.area == 0:
        if g.geom_type == "LineString" and len(g.coords) >= 2:
            a, b = g.coords[0], g.coords[-1]
            if a != b:
                return round(math.atan2(b[1]-a[1], b[0]-a[0]) % math.pi, 6), None, None, None
        return (None,) * 4
    p = max(sh.get_parts(g), key=lambda q: q.area) if g.geom_type == "MultiPolygon" else g
    r = p.minimum_rotated_rectangle
    if r.geom_type != "Polygon":
        return (None,) * 4
    edges = np.diff(np.asarray(r.exterior.coords), axis=0)
    size = np.linalg.norm(edges, axis=1)
    i = int(np.argmax(size))
    return (round(math.atan2(edges[i, 1], edges[i, 0]) % math.pi, 6),
            round(float(max(size)), 2), round(float(min(size)), 2), round(g.area, 2))


def runway_width(line, outline):
    widths = []
    for frac in (.18, .30, .42, .54, .66, .78):
        s = frac * line.length
        p = np.array(line.interpolate(s).coords[0])
        a = np.array(line.interpolate(max(0, s-8)).coords[0])
        b = np.array(line.interpolate(min(line.length, s+8)).coords[0])
        diff = b-a
        norm = np.linalg.norm(diff)
        if norm < .05:
            continue
        normal = diff[[1,0]] * [-1,1] / norm
        cross = sh.LineString([p - 110 * normal, p + 110 * normal])
        hit = normalize_axis(outline.intersection(cross))
        if hit is not None and 2 <= hit.length <= 147:
            widths.append(hit.length)
    return round(float(np.median(widths)), 2) if len(widths) >= 3 else None


def compatible_strip(line, surface):
    lref, sref = line.tags.get("ref"), surface.tags.get("ref")
    if lref and sref and STRIP_ID.search(lref) and STRIP_ID.search(sref):
        if norm(lref) != norm(sref) and set(STRIP_ID.search(lref).group().replace("/", " ").split()) != (
                set(STRIP_ID.search(sref).group().replace("/", " ").split())):
            return 0
    if line.shape.length == 0:
        return 0
    overlap = surface.shape.buffer(5.5).intersection(line.shape).length / line.shape.length
    if overlap < .60:
        return 0
    return min(1., overlap)


def runway_pairs(locations, records, sources):
    sources["derived"] = ("Derived from mapped OSM outline", {"algorithm": "interior major-axis line"})
    for loc in locations.values():
        strips = [f for f, role, *_ in loc.features if role == "runway" and f.geometry_role == "surface"]
        aligned = [f for f, role, *_ in loc.features if role == "runway" and
                   f.geometry_role == "alignment" and not f.shape.is_ring]
        owned = set()
        for line in aligned:
            possible = [(compatible_strip(line, g), g.shape.area, g.uid, g) for g in strips]
            best = max((row for row in possible if row[0] > 0), key=lambda row: (row[0], row[1], row[2]), default=None)
            osm_width = distance(line.tags.get("width"), minimum=2, maximum=150)
            strip = None
            width = osm_width
            documentary = line.family == "Public documentary"
            width_source = ("published width" if documentary else "OSM width tag") if osm_width else None
            if best:
                overlap, _, uid, strip = best
                owned.add(uid)
                if width is None:
                    width = runway_width(line.shape, strip.shape)
                    width_source = "cross-sections of mapped strip" if width is not None else None
            else:
                overlap = None
            evidence = "published geographic alignment" if documentary else "OSM recorded centreline"
            loc.runway_pairs.append((line, strip, evidence, overlap, width, width_source))
        for strip in strips:
            if strip.uid in owned:
                continue
            axis = runway_outline_axis(strip.shape)
            if axis is None:
                continue
            uid = "axis:" + strip.uid
            line = records.get(uid)
            if line is None:
                tags = {k: strip.tags[k] for k in ("ref", "surface", "name", "abandoned", "disused",
                                                   "abandoned:aeroway", "disused:aeroway") if k in strip.tags}
                line = Feature(uid, "runway", tags, axis, "derived", "Derived", "alignment")
                records[uid] = line
            loc.features.append((line, "runway", "inferred from mapped strip outline", .56))
            width = runway_width(axis, strip.shape)
            loc.runway_pairs.append((line, strip, "inferred from mapped strip outline", None,
                                     width, "cross-sections of mapped strip" if width else None))


def source_sheet(p, family, layer, count):
    return family, {
        "file": p.name, "layer": layer, "features_in_grid_square": count,
        "bytes": {ext: p.with_suffix(ext).stat().st_size for ext in (".shp", ".dbf", ".shx", ".prj")},
        "attribution": "Contains OS data © Crown copyright and database right 2026.",
        "licence": "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/",
    }


def location_sheets(locations):
    parts = defaultdict(list)
    for loc in locations.values():
        for sheet in sheet_bounds(loc.search.bounds):
            parts[sheet].append(loc)
    return parts


def local_os_points(vector, locations, records, sources, meta):
    matches = defaultdict(list)
    for sheet, near in sorted(location_sheets(locations).items()):
        for layer in ("FunctionalSite", "ImportantBuilding"):
            file = vector / f"{sheet}_{layer}.shp"
            if not file.is_file():
                continue
            info = read_info(file)
            if info["crs"] != "EPSG:27700":
                raise ValueError(f"Unexpected CRS: {file.name}")
            theme = "SITETHEME" if layer == "FunctionalSite" else "BUILDGTHEM"
            bbox = tuple(sh.total_bounds([loc.search for loc in near]))
            data = read(file, columns=["ID", "DISTNAME", theme, "CLASSIFICA", "FEATCODE"], bbox=bbox)
            cols = dict(zip(data[0]["fields"], data[3]))
            source = "os:" + file.stem
            for i, wkb in enumerate(data[2]):
                name = cols["DISTNAME"][i]
                category = str(cols["CLASSIFICA"][i])
                theme_value = str(cols[theme][i])
                if not name or name == "Unknown" or not (
                        theme_value == "Air Transport" or AIR_LABEL.search(name)):
                    continue
                geom = sh.from_wkb(wkb)
                if geom is None or geom.is_empty or geom.geom_type != "Point":
                    continue
                options = []
                for loc in near:
                    candidate = meta[loc.code][0]
                    opts = [loc.label, candidate, *IDENTITY_ALIASES.get(candidate, ())]
                    score = name_score(name, opts)
                    d = geom.distance(loc.origin)
                    if score >= 3 and d <= (1500 if score == 4 else 1000) and loc.search.buffer(185).covers(geom):
                        options.append((score, -d, loc.ident))
                    elif theme_value == "Air Transport" and loc.geom is not None and loc.geom.area >= 2500                             and loc.geom.covers(geom) and d <= 900:
                        options.append((1, -d, loc.ident))
                if not options:
                    continue
                score, negative_distance, loc_id = max(options)
                uid = "os-site:" + str(cols["ID"][i])
                if uid not in records:
                    records[uid] = Feature(uid, "surveyed_aerodrome_marker",
                                           {"name": name, "os:theme": theme_value, "os:class": category},
                                           geom, source, "OS")
                sources[source] = source_sheet(file, "OS OpenMap Local", layer, info["features"])
                matches[loc_id].append((score, negative_distance, records[uid]))
    for uid, candidates in matches.items():
        loc = locations[uid]
        candidates.sort(key=lambda r: (-r[0], -r[1], r[2].uid))
        for score, _, marker in candidates[:6]:
            loc.features.append((marker, "surveyed_aerodrome_marker", "OS named air transport marker",
                                 .90 if score >= 3 else .63))
        top = candidates[0]
        if loc.source is None and top[0] >= 3:
            established = top[2]
            loc.source = established
            loc.geom = established.shape
            loc.origin = established.origin
            loc.label = established.name
            loc.evidence = "OS named aerodrome marker"
            search, _ = source_context(established, loc.origin, loc.raw)
            loc.search = search
            air = active_aviation_near(loc)
            unique = {f.uid for f, *_ in loc.features}
            for f in loc.raw:
                if f.uid in unique or not f.shape.intersects(search):
                    continue
                link = association(f, loc, air, None)
                if link:
                    loc.features.append((f, *link))
            row = list(meta[loc.code])
            row[4] = established.name
            row[5] = "OS named aerodrome marker"
            meta[loc.code] = tuple(row)


def valid_polygon(geom):
    if geom is None or geom.is_empty or not geom.area:
        return None
    if not geom.is_valid:
        repaired = sh.make_valid(geom)
        geom = sh.union_all([g for g in sh.get_parts(repaired)
                             if g.geom_type in ("Polygon", "MultiPolygon")])
    return geom if geom.area >= 4 else None


def candidate_hangar(geometry, proximity):
    _, long, short, area = dominant_rect(geometry)
    return bool(long and short and 160 <= area <= 26000 and 8. <= short and
                14.5 <= long <= 160 and area / (long * short) >= .73 and
                long / short <= 5.4 and proximity <= 29)


def os_hangar_role(f, loc, airport_shapes, all_access):
    p = f.origin
    boundary = loc.geom if loc.geom is not None and loc.geom.area >= 2500 else None
    runway = [g for role, g in airport_shapes if role == "runway"]
    movement = [g for role, g in airport_shapes if role in ("apron", "taxiway", "taxilane", "hangar")]
    anchors = [g for role, g in airport_shapes if role in ("clubhouse", "control_tower", "terminal")]
    dist_movement = min((p.distance(g) for g in movement), default=math.inf)
    dist_anchor = min((p.distance(g) for g in anchors), default=math.inf)
    guard = min(dist_movement, dist_anchor)
    if boundary is None:
        if guard > 45 or p.distance(loc.origin) > 700:
            return None
    elif not boundary.buffer(12).covers(p) and guard > 28:
        return None
    if f.shape.area < 12 or f.shape.area > 35000:
        return None
    if any(g.area and g.intersection(f.shape).area > f.shape.area * .55 for g in runway):
        return None
    if candidate_hangar(f.shape, dist_movement):
        return "candidate_hangar", "OS footprint and proximity to mapped apron or taxiway", .61
    if p.distance(all_access) <= 75 or boundary is not None and boundary.covers(p):
        return "site_building", "OS surveyed footprint associated by location", .70
    return None


def attach_os_buildings(vector, locations, records, sources):
    by_sheet = location_sheets(locations)
    area_before = {}
    for loc in locations.values():
        features = [(role, f.shape) for f, role, *_ in loc.features
                    if role in ("runway", "taxiway", "taxilane", "apron", "hangar", "clubhouse",
                               "control_tower", "terminal")]
        buildings = [f for f, role, *_ in loc.features if f.shape.area and f.role in SOLID]
        active = sh.union_all([g for role, g in features if role != "runway"])
        access = active if not active.is_empty else loc.origin
        area_before[loc.ident] = features, buildings, sh.STRtree([f.shape for f in buildings]), access
    relationships = {}
    for sheet, near in sorted(by_sheet.items()):
        file = vector / f"{sheet}_Building.shp"
        if not file.is_file():
            continue
        source = "os:" + file.stem
        info = read_info(file)
        if info["crs"] != "EPSG:27700":
            raise ValueError(f"Unexpected CRS: {file.name}")
        areas = [loc.search for loc in near]
        tree = sh.STRtree(areas)
        box = tuple(sh.total_bounds(areas))
        # Per-site windows keep the local footprint pool small even for the
        # large county road and building sheets.
        data = read(file, columns=["ID", "FEATCODE"], bbox=box)
        geometries = sh.from_wkb(data[2], on_invalid="ignore")
        os_ids, featcodes = data[3]
        chosen = defaultdict(list)
        for os_index, loc_index in tree.query(geometries).T:
            chosen[int(os_index)].append(int(loc_index))
        for os_index, site_indices in chosen.items():
            g = valid_polygon(geometries[os_index])
            if g is None:
                continue
            uid = "os-building:" + str(os_ids[os_index])
            f = Feature(uid, "building", {"os:featcode": str(featcodes[os_index])},
                        g, source, "OS")
            accepted = False
            for loc_idx in site_indices:
                loc = near[loc_idx]
                if not loc.search.covers(f.origin):
                    continue
                air, osm, t, access = area_before[loc.ident]
                overlapping = []
                for idx in t.query(g, predicate="intersects"):
                    candidate = osm[idx]
                    overlap = candidate.shape.intersection(g).area
                    a, b = overlap / candidate.shape.area, overlap / g.area
                    if a >= .45 and b >= .48 or a >= .15 and b >= .78:
                        overlapping.append((a, b, candidate.uid))
                independent = documented_facility(f, loc)
                if overlapping:
                    for a, b, candidate in overlapping:
                        relationships[candidate, uid] = round(a, 4), round(b, 4)
                    accepted = True
                    exact_preference = any(f.uid == building.get("uid")
                                           for building in loc.references.get("facilities", ()))
                    if independent is None or not exact_preference:
                        continue
                if match := independent or os_hangar_role(f, loc, air, access):
                    loc.features.append((f, *match))
                    accepted = True
            if accepted:
                records.setdefault(uid, f)
                sources[source] = source_sheet(file, "OS OpenMap Local", "Building", info["features"])
        print("OS footprints", sheet, len(chosen), "adjacent candidates", flush=True)
    return relationships


def refine_site_roles(locations):
    for loc in locations.values():
        markers = [f.shape for f, role, *_ in loc.features if role == "club_facility_marker"]
        candidates = [f for f, role, *_ in loc.features if role in ("site_building", "candidate_hangar")
                      and 28 <= f.shape.area <= 5000]
        mapped_movement = [f.shape for f, role, *_ in loc.features
                           if role in ("apron", "taxiway", "taxilane")]
        accepted = set()
        for marker in markers:
            near = [f for f in candidates if f.shape.distance(marker) <= 2.5]
            if len(near) == 1:
                accepted.add(near[0].uid)
        updated = []
        included = {f.uid for f, *_ in loc.features}
        compound_parts = {part for fac in loc.references.get("facilities", ())
                          if fac.get("uid") in included for part in fac.get("components", ())}
        for f, role, evidence, trust in loc.features:
            if f.uid in compound_parts:
                role, evidence, trust = "roof_part", "OSM subdivision of independently identified facility", .87
            elif f.uid in accepted:
                role, evidence, trust = "candidate_clubhouse", "mapped club marker coincides with surveyed footprint", .80
            elif role == "site_building" and f.family == "OSM" and mapped_movement:
                gap = min((f.origin.distance(g) for g in mapped_movement), default=math.inf)
                if candidate_hangar(f.shape, gap):
                    role, evidence, trust = "candidate_hangar", "mapped footprint and proximity to apron or taxiway", .65
            updated.append((f, role, evidence, trust))
        loc.features = updated


def building_parts(locations, records):
    """Keep explicitly mapped roof parts where their parent fabric is included."""
    for loc in locations.values():
        known = {f.uid for f, *_ in loc.features}
        footprints = [f.shape for f, _, _, _ in loc.features if f.role in SOLID and f.shape.area]
        tree = sh.STRtree(footprints)
        for f in loc.raw:
            if f.role != "building_part" or f.uid in known or not f.shape.area:
                continue
            possible = tree.query(f.shape, predicate="intersects")
            if any(f.shape.intersection(footprints[i]).area / f.shape.area >= .58 for i in possible):
                loc.features.append((f, "roof_part", "OSM mapped building part", .91))


def write_db(dest, sources, records, locations, meta, os_matches, source_matches, source_seed):
    temp = dest.with_suffix(dest.suffix + ".part")
    if temp.exists():
        temp.unlink()
    with sqlite3.connect(temp) as db:
        db.executescript(SCHEMA.read_text())
        db.execute("PRAGMA cache_size=-64000")
        db.executemany("INSERT INTO metadata VALUES (?,?)", (
            ("crs", "EPSG:27700"),
            ("geometry", "Little endian WKB. search geometries are evidence extents."),
            ("usage", "Local visual scenery plan. Map activity declarations and runway suitability are outside this dataset."),
            ("openstreetmap", "© OpenStreetMap contributors via Geofabrik. Open Database Licence 1.0."),
            ("os", "Contains OS data © Crown copyright and database right 2026. Open Government Licence v3.0."),
            ("club_match_list", json.dumps(source_matches)),
            ("original_seed_aeroways", json.dumps(source_seed)),
        ))
        db.executemany("INSERT INTO source VALUES (?,?,?)", (
            (uid, family, json.dumps(detail, sort_keys=True))
            for uid, (family, detail) in sorted(sources.items())
        ))
        db.executemany("INSERT INTO site VALUES (?,?,?,?,?,?,?,?)", (
            (code, *r) for code, r in sorted(meta.items())
        ))
        db.executemany("INSERT INTO site_documentation VALUES (?,?)", (
            (code, source) for code, r in sorted(meta.items()) if (source := "public:" + norm(r[0])) in sources
        ))
        needed = {f.uid for loc in locations.values() for f, *_ in loc.features}
        needed.update(child for parent, child in os_matches)
        needed.update(loc.source.uid for loc in locations.values() if loc.source)
        positions = {}
        rows = []
        for i, uid in enumerate(sorted(needed), 1):
            f = records[uid]
            if f.source_uid not in sources:
                raise ValueError(f"Missing provenance {f.source_uid} for {uid}")
            f.ident = i
            positions[uid] = i
            p = f.origin
            dim = heights(f.tags)
            extent = dominant_rect(f.shape)
            length = f.shape.length if f.geometry_role == "alignment" and f.role in (
                "runway", "taxiway", "taxilane") else None
            rows.append((i, uid, f.family, f.source_uid, f.role, f.geometry_role,
                         sh.to_wkb(f.shape, byte_order=1), round(p.x, 3), round(p.y, 3), f.name,
                         f.condition, f.tags.get("surface"), *extent, round(length, 2) if length else None,
                         dim.get("width_m"), json.dumps(dim, sort_keys=True), json.dumps(f.tags, ensure_ascii=False)))
        db.executemany("INSERT INTO feature VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)", rows)
        for loc in sorted(locations.values(), key=lambda item: item.ident):
            source_uid = loc.source.uid if loc.source else None
            geom_role = loc.source.geometry_role if loc.source else "unresolved"
            sql_geometry = sh.to_wkb(loc.geom, byte_order=1) if loc.geom is not None else None
            db.execute("INSERT INTO location VALUES (?,?,?,?,?,?,?,?,?,?)", (
                loc.ident, loc.code, loc.label, source_uid, loc.evidence, sql_geometry, geom_role,
                round(loc.origin.x, 3), round(loc.origin.y, 3), sh.to_wkb(loc.search, byte_order=1)
            ))
            west, south, east, north = loc.search.bounds
            db.execute("INSERT INTO location_bounds VALUES (?,?,?,?,?)", (loc.ident, west, east, south, north))
            aliases = {}
            for f, role, evidence, confidence in loc.features:
                old = aliases.get(f.uid)
                if old is None or confidence > old[-1]:
                    aliases[f.uid] = role, evidence, confidence
            db.executemany("INSERT INTO location_feature VALUES (?,?,?,?,?)", (
                (loc.ident, positions[uid], role, evidence, confidence)
                for uid, (role, evidence, confidence) in sorted(aliases.items())
            ))
            db.executemany("INSERT INTO runway_axis VALUES (?,?,?,?,?,?,?)", (
                (loc.ident, positions[axis.uid], positions[strip.uid] if strip else None,
                 evidence, coverage, width, source)
                for axis, strip, evidence, coverage, width, source in loc.runway_pairs
            ))
        db.executemany("INSERT INTO os_match VALUES (?,?,?,?)", (
            (positions[parent], positions[child], a, b)
            for (parent, child), (a, b) in sorted(os_matches.items())
        ))
        db.execute("ANALYZE")
        db.commit()
        if db.execute("PRAGMA quick_check").fetchone()[0] != "ok" or db.execute("PRAGMA foreign_key_check").fetchone():
            raise RuntimeError("Invalid local club plan database")
    temp.replace(dest)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("raw", type=Path)
    p.add_argument("vector", type=Path)
    p.add_argument("matches", type=Path)
    p.add_argument("seed_osm", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    start = time.monotonic()
    meta_sources, _ = inventory(args.matches, args.seed_osm)
    seeds = json.loads(args.seed_osm.read_text())
    references = json.loads(REFERENCES.read_text())
    objects, sources, _, site_items = raw_data(args.raw)
    sources["osm_seed"] = ("OpenStreetMap", stable_stats(args.seed_osm))
    locations, meta = assemble_locations(meta_sources, objects, seeds, site_items, sources, references)
    local_os_points(args.vector, locations, objects, sources, meta)
    building_parts(locations, objects)
    os_matches = attach_os_buildings(args.vector, locations, objects, sources)
    refine_site_roles(locations)
    runway_pairs(locations, objects, sources)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    write_db(args.output, sources, objects, locations, meta, os_matches,
             stable_stats(args.matches), stable_stats(args.seed_osm))
    print("Published", len(meta), "directory rows", len(locations), "locations", len(os_matches),
          "OS footprint associations", args.output.stat().st_size, "bytes; seconds",
          round(time.monotonic() - start, 1), flush=True)
    print("Ground feature types", dict(Counter(role for loc in locations.values() for _, role, *_ in loc.features)), flush=True)


if __name__ == "__main__":
    main()
