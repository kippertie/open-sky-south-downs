"""Extract OSM bridge spans, structural outlines, piers and approach ways."""

import argparse
from concurrent.futures import ProcessPoolExecutor, as_completed
import math
from pathlib import Path
import re
import time

import osmium
import shapely as sh

from extract import clean, code, geometry, header_for, read_json, write_json


REVISION = 2
NAME_BRIDGE = re.compile(r"\b(bridge|crossing|viaduct|aqueduct|pont|pontydd|pìos)\b", re.I)
INACTIVE = frozenset(("no", "removed", "razed", "construction", "proposed", "demolished"))
FREIGHT = frozenset(("rail", "light_rail", "narrow_gauge", "tram", "monorail", "disused"))
ROAD_MAJOR = frozenset(("motorway", "trunk", "primary", "secondary", "tertiary",
                         "motorway_link", "trunk_link", "primary_link", "secondary_link",
                         "tertiary_link", "unclassified", "residential"))
PATHS = frozenset(("footway", "cycleway", "path", "bridleway", "pedestrian", "steps", "track"))
SUPPORT_TAGS = frozenset(("pier", "pylon", "tower", "abutment", "pillar", "arch"))
KEYS = frozenset("""
name name:en name:cy name:gd alt_name official_name bridge:name ref wikidata wikipedia
type bridge bridge:structure bridge:material bridge:movable bridge:support bridge:span
bridge:spans bridge:clearance bridge:abutment bridge:pier bridge:pier:width
bridge:height height min_height length width est_width material colour start_date historic heritage
highway railway waterway man_made building building:part access route
lanes lanes:forward lanes:backward oneway tracks gauge tracktype layer surface
incline maxspeed embankment railway:bridge rail:tracks
seamark:type seamark:bridge:category seamark:bridge:clearance_height
""".split())
SCAN_KEYS = ("bridge", "bridge:name", "bridge:structure", "bridge:support", "man_made",
             "seamark:type", "historic", "railway:bridge", "type")


def transport(tags):
    highway = tags.get("highway")
    railway = tags.get("railway")
    if railway in FREIGHT:
        return "rail"
    if highway in PATHS:
        return "path"
    if highway and highway not in INACTIVE and highway not in ("elevator", "platform", "bus_stop"):
        return "road"
    if tags.get("waterway") in ("canal", "river", "stream") and tags.get("bridge") not in (None, "no"):
        return "aqueduct"
    return None


def role(tags, mode):
    if tags.get("location") == "underground" or any(
            tags.get(key) not in (None, "no") for key in ("tunnel", "demolished", "construction")):
        return None
    if tags.get("bridge") in INACTIVE:
        return None
    if tags.get("bridge:support") in SUPPORT_TAGS:
        return "support"
    if tags.get("man_made") in ("bridge_pier", "bridge_tower", "bridge_abutment"):
        return "support"
    if tags.get("seamark:type") in ("bridge_pier", "bridge_pylon"):
        return "support"
    if tags.get("bridge:structure") in ("pylon", "pier", "tower", "abutment") and not transport(tags):
        return "support"
    if (mode == "line" and tags.get("bridge:movable") and not transport(tags) and
            (tags.get("name") or tags.get("wikidata"))):
        # A transporter has a structural axis and a moving ferry route, with
        # no fixed road deck at the elevation of the gantry.
        return "structure"
    if tags.get("man_made") == "bridge" or tags.get("historic") == "bridge" or tags.get("type") == "bridge":
        if mode != "line" or tags.get("man_made") == "bridge" and tags.get("area") == "yes":
            return "structure"
        if not transport(tags):
            return "structure"
    if transport(tags) and (tags.get("bridge") or tags.get("railway:bridge") == "yes") and mode == "line":
        return "span"
    if (tags.get("man_made") == "pier" and mode != "point" and tags.get("name") and
            (tags.get("wikidata") or tags.get("wikipedia") or tags.get("historic"))):
        return "pier"
    return None


def main_feature(source):
    processor = (osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(2))
                 .with_locations("flex_mem")
                 .with_areas(osmium.filter.TagFilter(("man_made", "bridge"), ("man_made", "pier"),
                                                     ("historic", "bridge"), ("type", "bridge"),
                                                     ("bridge:support", "pier"), ("bridge:support", "tower"),
                                                     ("bridge:support", "pylon"),
                                                     ("man_made", "bridge_tower"), ("man_made", "bridge_pier")))
                 .with_filter(osmium.filter.KeyFilter(*SCAN_KEYS)))
    result = {}
    relations = {}
    for obj in processor:
        tags = obj.tags
        mode = ("area" if obj.is_area() else "line" if obj.is_way() else
                "point" if obj.is_node() else "relation")
        kind = role(tags, mode)
        if kind is None:
            continue
        clean_tags = {key: value for key, value in tags if key in KEYS}
        if mode == "relation":
            relations[code(obj)] = (clean_tags, kind, [[m.type + str(m.ref), m.role] for m in obj.members])
            continue
        uid = ("w" if obj.from_way() else "r") + str(obj.orig_id()) if mode == "area" else code(obj)
        if mode == "line" and kind != "span" and obj.is_closed() and tags.get("area") != "no":
            # Closed outlines from the area manager preserve inner rings.
            continue
        if mode == "area" and tags.get("area") == "no":
            continue
        g = clean(geometry(obj, mode), mode)
        if g is None:
            continue
        if kind == "span":
            if not 2. <= g.length <= 10000:
                continue
            nids = [obj.nodes[0].ref, obj.nodes[-1].ref]
        else:
            nids = []
        if kind in ("structure", "pier") and mode != "point" and g.length > 18000:
            continue
        record = [uid, kind, transport(tags), clean_tags, nids, sh.to_wkb(g, hex=True, byte_order=1)]
        if uid not in result or mode == "area":
            result[uid] = record
    return result, relations


def extract(source, output):
    start = time.monotonic()
    file = output / (source.name.removesuffix(".osm.pbf") + ".json.gz")
    facts = header_for(source) | {"bridge_extraction_revision": REVISION}
    if file.exists() and read_json(file)["source"] == facts:
        return source.name, "cached"
    rows, relations = main_feature(source)
    write_json(file, {"source": facts, "rows": [rows[k] for k in sorted(rows)],
                      "relations": relations})
    return source.name, len(rows), len(relations), round(time.monotonic() - start, 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vector", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--only", nargs="+")
    args = parser.parse_args()
    args.scratch.mkdir(parents=True, exist_ok=True)
    source = sorted(args.vector.glob("*.osm.pbf"))
    if args.only:
        order = {name: ix for ix, name in enumerate(args.only)}
        source = sorted((p for p in source if p.name[:-8] in order), key=lambda p: order[p.name[:-8]])
        if len(source) != len(order):
            parser.error("One or more requested map extracts are missing")
    with ProcessPoolExecutor(max_workers=args.jobs) as pool:
        futures = [pool.submit(extract, path, args.scratch) for path in source]
        for result in as_completed(futures):
            print(*result.result(), flush=True)


if __name__ == "__main__":
    main()
