"""Collect named English bridge alignments for the focused LiDAR request."""

import argparse
from collections import defaultdict
import re
from pathlib import Path
import time

import osmium
import shapely as sh

from extract import clean, geometry, write_json


BRIDGE_NAME = re.compile(r"\b(bridge|crossing|viaduct|aqueduct)\b", re.I)
CONSTRUCTION = frozenset(("construction", "proposed", "demolished", "disused", "no"))
MAJOR_ROADS = frozenset(("motorway", "trunk", "primary", "secondary"))
BRIDGE_KEYS = ("bridge", "bridge:name", "man_made", "historic")


def scan(path):
    candidates = []
    processor = (osmium.FileProcessor(path, thread_pool=osmium.io.ThreadPool(2))
                 .with_locations("flex_mem")
                 .with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
                 .with_filter(osmium.filter.KeyFilter(*BRIDGE_KEYS)))
    for way in processor:
        t = way.tags
        bridge = t.get("bridge")
        structure = t.get("man_made") == "bridge" or t.get("historic") == "bridge"
        if not structure and (not bridge or bridge in CONSTRUCTION):
            continue
        if t.get("construction") or t.get("demolished") or t.get("access") == "private":
            continue
        name = t.get("bridge:name") or t.get("name") or ""
        road = t.get("highway")
        rail = t.get("railway") in ("rail", "light_rail", "narrow_gauge")
        known = bool(t.get("wikidata") or t.get("wikipedia") or t.get("heritage"))
        if not name or not (BRIDGE_NAME.search(name) or structure and known):
            continue
        g = clean(geometry(way, "line"), "line")
        if g is None:
            continue
        span = g.length
        if way.is_closed() and structure:
            polygon = sh.Polygon(g.coords)
            if polygon.is_valid and polygon.area > 10:
                g = polygon
                env = g.minimum_rotated_rectangle.exterior
                span = max(sh.LineString([a, b]).length for a, b in zip(env.coords, list(env.coords)[1:]))
        if span < (19 if known else 28) or span > 6000:
            continue
        if not (road in MAJOR_ROADS or structure or rail or known or bridge in ("viaduct", "suspension")):
            continue
        tags = {k: v for k in ("bridge", "bridge:structure", "man_made", "historic", "wikidata",
                             "wikipedia", "heritage", "highway", "railway") if (v := t.get(k))}
        candidates.append((name, "w" + str(way.id), tags, g, span))
    return candidates


def group(rows):
    by_name = defaultdict(list)
    for row in rows:
        by_name[row[0].casefold()].append(row)
    for name_rows in by_name.values():
        clusters = []
        for name, uid, tags, g, span in sorted(name_rows, key=lambda row: -row[-1]):
            placed = False
            for bundle in clusters:
                if any(g.distance(existing[3]) <= 105 for existing in bundle):
                    bundle.append((name, uid, tags, g, span))
                    placed = True
                    break
            if not placed:
                clusters.append([(name, uid, tags, g, span)])
        for bundle in clusters:
            name, uid, tags, g, span = bundle[0]
            whole = sh.union_all([row[3] for row in bundle])
            if whole.is_empty:
                continue
            # The longest segment and the grouped alignment's actual extent
            # are stronger than the sum of overlapping mapped carriageways.
            extent = whole.bounds
            span = max(span, ((extent[2] - extent[0]) ** 2 + (extent[3] - extent[1]) ** 2) ** .5)
            conserved = any(row[2].get("historic") == "bridge" or row[2].get("wikidata") or
                            row[2].get("heritage") for row in bundle)
            if span >= 70 or conserved:
                yield [uid, name, round(span, 1), conserved, tags, sh.to_wkb(whole, hex=True, byte_order=1)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vector", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    rows = []
    start = time.monotonic()
    for county in sorted(args.vector.glob("*.osm.pbf")):
        if county.name in ("wales.osm.pbf", "scotland.osm.pbf"):
            continue
        result = scan(county)
        rows.extend(result)
        print(county.name, len(result), round(time.monotonic() - start, 1), flush=True)
    out = sorted(group(rows), key=lambda row: row[0])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    write_json(args.output, {"features": out, "units": "EPSG:27700"})
    print("Named bridge groups", len(out), flush=True)


if __name__ == "__main__":
    main()
