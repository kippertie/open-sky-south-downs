"""Extract mapped aerodrome and local building evidence for the Atlas club list."""

import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor, as_completed
import hashlib
import json
import math
import re
from pathlib import Path
import sys
import time

import osmium
from pyproj import Transformer
import shapely as sh


TOWN_CODE = Path(__file__).resolve().parent.parent / "towns"
if str(TOWN_CODE) not in sys.path:
    sys.path.insert(0, str(TOWN_CODE))
from extract import clean, code, geometry, header_for, read_json, write_json


REVISION = 2
REFERENCES = Path(__file__).with_name("club_references.json")
TO_LONLAT = Transformer.from_crs(27700, 4326, always_xy=True)
AEROWAY = frozenset(("aerodrome", "airstrip", "runway", "taxiway", "apron", "helipad",
                     "hangar", "windsock", "parking_position", "terminal", "control_tower",
                     "holding_position", "taxilane", "glider_landing_area"))
OUTSIDE_ROLE = frozenset(("aerodrome", "airstrip", "runway", "windsock", "taxiway", "apron",
                           "aeronautical_parking", "clubhouse", "hangar"))
ORDINARY_PRIVATE = frozenset(("house", "detached", "bungalow", "residential", "apartments",
                              "semidetached_house", "terrace", "garage", "garages",
                              "static_caravan", "hut", "farm"))
PUBLIC_KEYS = frozenset("""
aeroway aerodrome aerodrome:type gliding sport club leisure access
type landuse amenity parking parking:condition parking:orientation
building building:part building:use building:levels building:min_level building:height building:colour
building:material building:architecture building:condition height min_height
roof:shape roof:height roof:material roof:colour roof:direction roof:orientation roof:levels
man_made tower:type width est_width length surface
runway:surface runway:ref designation markings lit area paved
abandoned disused disused:aeroway abandoned:aeroway demolished location ref icao iata
""".split())
FILTERS = [
    ("amenity", "parking"), ("parking", "aircraft"), ("parking", "trailers"),
    ("parking", "trailer"), ("parking", "surface"), ("sport", "gliding"),
    ("gliding", "yes"), ("club", "aviation"), ("club", "gliding"),
    ("man_made", "windsock"), ("man_made", "control_tower"),
    ("tower:type", "control"), ("building", "clubhouse"), ("building", "hangar"),
    ("building", "terminal"), ("building", "control_tower"),
]
FILTER_KEYS = ("aeroway", "disused:aeroway", "abandoned:aeroway", "building", "building:part", "club", "parking", "amenity",
               "man_made", "sport", "gliding", "tower:type")
IMPORTANT_USE = frozenset(("clubhouse", "hangar", "terminal", "control_tower"))
RUNWAY_CODES = frozenset(("active", "disused", "abandoned", "closed", "historic"))


def inventory(matches, seed_osm):
    sites = json.loads(matches.read_text())
    raw = json.loads(seed_osm.read_text())
    references = json.loads(REFERENCES.read_text())
    extras = {}
    for key, (tag, wkb) in raw.items():
        label = tag.get("name", "").casefold()
        if tag.get("aeroway") in ("aerodrome", "airstrip") and "predannack" in label and "lane" not in label:
            g = sh.from_geojson(wkb)
            if not g.is_empty:
                existing = extras.get("RNS Culdrose & Predannack")
                if existing is None or g.area > existing[1].area:
                    extras["RNS Culdrose & Predannack"] = key, g
    zones = {}
    for name, record in sites.items():
        centre = sh.Point(*record["bn"])
        uid = record.get("osm")
        evidence = sh.from_geojson(raw[uid][1]) if uid in raw else None
        if evidence is not None and evidence.area > 4000:
            zone = sh.union_all([centre.buffer(1840), evidence.buffer(520)])
        else:
            zone = centre.buffer(3100 if not uid else 2550)
        if name in extras:
            zone = sh.union_all([zone, extras[name][1].buffer(1340)])
        correction = references.get(name, {}).get("bng")
        if correction:
            zone = sh.union_all([zone, sh.Point(*correction).buffer(2600)])
        zones[name] = zone
    return sites, zones


def quick_cells(zones):
    """Reject objects outside local work areas before projecting their rings."""
    covered = set()
    for zone in zones:
        x0, y0, x1, y1 = zone.bounds
        bounds = TO_LONLAT.transform_bounds(x0 - 170, y0 - 170, x1 + 170, y1 + 170)
        l, b, r, t = bounds
        for i in range(math.floor(l * 100), math.floor(r * 100) + 1):
            for j in range(math.floor(b * 100), math.floor(t * 100) + 1):
                covered.add((i, j))
    return covered


def mode_of(item):
    if item.is_area():
        return "area"
    if item.is_way():
        return "line"
    if item.is_node():
        return "point"
    return "relation"


def feature_mode(tags, mode):
    if any(tags.get(key) in ("yes", "demolished", "razed", "removed", "destroyed")
           for key in ("demolished", "removed", "building:condition")):
        return None
    if tags.get("location") in ("underground", "underwater"):
        return None
    aeroway = tags.get("aeroway")
    if aeroway in (None, "abandoned", "disused"):
        aeroway = tags.get("disused:aeroway") or tags.get("abandoned:aeroway")
    if aeroway == "airfield":
        return "aerodrome"
    building = tags.get("building")
    name = (tags.get("name") or "").casefold()
    gliding = "gliding" in tags.get("sport", "") or tags.get("club") in ("gliding", "aviation")
    if aeroway in AEROWAY:
        if aeroway == "parking_position":
            return "aeronautical_parking"
        if aeroway == "glider_landing_area":
            return "runway"
        return aeroway
    if tags.get("man_made") == "windsock":
        return "windsock"
    if tags.get("tower:type") == "control" or tags.get("man_made") == "control_tower":
        return "control_tower"
    if building in IMPORTANT_USE:
        return building
    if tags.get("amenity") == "parking" or tags.get("parking") in ("aircraft", "aeroplane", "airplane", "trailer", "trailers"):
        if tags.get("parking") in ("aircraft", "aeroplane", "airplane") or any(
                token in name for token in ("aircraft parking", "glider parking", "airplane parking", "parking apron")):
            return "aircraft_parking"
        if tags.get("parking") in ("trailer", "trailers") and (
                "glid" in name or "airfield" in name or gliding) or any(
                token in name for token in ("glider trailer", "aircraft trailer", "sailplane trailer")):
            return "trailer_parking"
        return "vehicle_parking"
    if aeroway in ("aviation_club", "clubhouse") or gliding or (
            tags.get("leisure") == "sports_club" and "gliding" in name) or (
            building not in (None, "no") and
            ("gliding club" in name or "gliding centre" in name or "gliding center" in name)):
        if mode == "point" or building not in (None, "no"):
            return "clubhouse"
        if mode == "area":
            return "club_area"
    if building and building not in ("no", "construction", "demolished") and building not in ORDINARY_PRIVATE:
        if mode == "area":
            return "building"
    if (entry := tags.get("building:part")) and entry not in ("no", "construction", "demolished") and mode == "area":
        return "building_part"
    return None


def public_name(name, role):
    if not name or role in ("building", "building_part"):
        return None
    if role == "hangar":
        if "memorial" in name.casefold():
            return "Memorial Hangar"
        if re.fullmatch(r"(?:(?:glider|tug|aircraft|maintenance|storage) )?hangar(?:[- #]?[\da-z]{1,3})?",
                        name, re.IGNORECASE):
            return name
        return None
    if role in ("clubhouse", "terminal", "control_tower", "apron", "aircraft_parking",
                "trailer_parking", "vehicle_parking", "aeronautical_parking", "windsock"):
        if re.search(r"\b(?:gliding (?:club|centre)|airfield|clubhouse|terminal|control tower|"
                     r"glider (?:parking|trailers?)|apron|windsock|car park)\b", name, re.IGNORECASE):
            return name if "memorial" not in name.casefold() else None
        return None
    return name


def geographic_vertex(item, mode):
    if mode == "point":
        return item.location
    if mode == "area":
        ring = next(iter(item.outer_rings()), None)
        return ring[0].location if ring and len(ring) else None
    if mode == "line" and len(item.nodes):
        return item.nodes[0].location


def records(path, zones, cells):
    ordered = sorted(zones)
    areas = [zones[key] for key in ordered]
    idx = sh.STRtree(areas)
    processor = (
        osmium.FileProcessor(path, thread_pool=osmium.io.ThreadPool(2))
        .with_locations("flex_mem")
        .with_areas(osmium.filter.KeyFilter(*FILTER_KEYS))
        .with_filter(osmium.filter.KeyFilter(*FILTER_KEYS))
    )
    data, relation = {}, {}
    for item in processor:
        mode = mode_of(item)
        tags = item.tags
        role = feature_mode(tags, mode)
        if role is None:
            continue
        # Do not copy free-text map notes, individual owners or private
        # residential labels. Public airfield, club and facility names are kept.
        info = {key: value for key, value in tags if key in PUBLIC_KEYS}
        name = public_name(tags.get("name"), role)
        if name:
            info["name"] = name
        if mode == "relation":
            if tags.get("type") in ("multipolygon", "site", "boundary"):
                relation[code(item)] = (role, info,
                                        [[m.type + str(m.ref), m.role] for m in item.members])
            continue
        if mode == "line":
            if role in ("building", "building_part", "aerodrome", "airstrip", "club_area"):
                continue
            if item.is_closed() and tags.get("area") == "yes":
                continue
            if item.is_closed() and role not in ("runway", "taxiway", "taxilane", "holding_position"):
                continue
        try:
            loc = geographic_vertex(item, mode)
            if loc is None or not loc.valid():
                continue
            if (math.floor(loc.lon * 100), math.floor(loc.lat * 100)) not in cells:
                continue
        except (IndexError, StopIteration, osmium.InvalidLocationError):
            continue
        g = clean(geometry(item, mode), mode)
        if g is None or (g.area > 18e6 and role != "aerodrome"):
            continue
        candidates = idx.query(g, predicate="intersects")
        if not len(candidates):
            continue
        if mode == "area":
            ident = ("w" if item.from_way() else "r") + str(item.orig_id())
        else:
            ident = code(item)
        previous = data.get(ident)
        if previous is None or mode == "area":
            data[ident] = [role, info, sh.to_wkb(g, hex=True, byte_order=1), [ordered[i] for i in candidates]]
    expected = {uid for uid in relation if uid in data}
    expected.update(uid for uid, (_, _, members) in relation.items() if any(p in data for p, _ in members))
    return data, {uid: relation[uid] for uid in sorted(expected)}


def do_extract(path, out, sites, seed_osm, signature):
    started = time.monotonic()
    name = path.name.removesuffix(".osm.pbf")
    final = out / (name + ".json.gz")
    header = header_for(path) | {"club_extraction_revision": REVISION, "club_matching_sha256": signature}
    if final.exists() and read_json(final)["source"] == header:
        return name, "cached"
    _, zones = inventory(sites, seed_osm)
    cells = quick_cells(zones.values())
    data, relations = records(path, zones, cells)
    write_json(final, {"source": header, "objects": data, "relations": relations})
    return name, len(data), len(relations), round(time.monotonic() - started, 1)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("vector", type=Path)
    p.add_argument("matches", type=Path)
    p.add_argument("seed_osm", type=Path)
    p.add_argument("raw", type=Path)
    p.add_argument("--only", nargs="+")
    p.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    args = p.parse_args()
    source = sorted(args.vector.glob("*.osm.pbf"))
    if args.only:
        priority = {key: i for i, key in enumerate(args.only)}
        source = sorted((f for f in source if f.name[:-8] in priority), key=lambda f: priority[f.name[:-8]])
        if len(source) != len(priority):
            p.error("One or more named OSM regions are missing")
    published_bng = {name: data["bng"] for name, data in json.loads(REFERENCES.read_text()).items()
                     if "bng" in data}
    reference_positions = json.dumps(published_bng, sort_keys=True).encode()
    signature = hashlib.sha256(args.matches.read_bytes() + args.seed_osm.read_bytes() +
                               reference_positions).hexdigest()
    args.raw.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(max_workers=args.jobs) as pool:
        work = [pool.submit(do_extract, f, args.raw, args.matches, args.seed_osm, signature) for f in source]
        for item in as_completed(work):
            print(*item.result(), flush=True)


if __name__ == "__main__":
    main()
