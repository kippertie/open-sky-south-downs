"""Extract public perimeter lines and explicitly mapped surface details near club plans."""

import argparse
from concurrent.futures import ProcessPoolExecutor
import gzip
import hashlib
import json
import math
from pathlib import Path

import osmium
from pyproj import Transformer
import shapely as sh

from ...clubs import club_catalogue


TO_WGS84 = Transformer.from_crs(27700, 4326, always_xy=True)
TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
BARRIERS = frozenset(("fence", "wall", "hedge", "gate", "entrance", "lift_gate", "swing_gate"))
AIRWAY = frozenset(("guidance_line", "runway_marking", "threshold", "runway_end", "approach_light"))
TAGS = frozenset(("barrier", "aeroway", "fence_type", "wall", "material", "height", "surface", "marking",
                  "marking:type", "colour", "disused", "abandoned"))
REVISION = 1


def hash_file(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def search_extents(path):
    with club_catalogue.connect(path) as db:
        selected = db.execute("""
            SELECT l.id,l.search FROM location l JOIN site s ON s.code=l.site_code
            WHERE l.source_uid IS NOT NULL
              AND NOT EXISTS (
                SELECT 1 FROM feature f WHERE f.uid=l.source_uid
                AND json_extract(f.tags,'$.site_type') IN ('historical','open_ground')
              )
        """)
        return [(row["id"], sh.to_wkb(sh.from_wkb(row["search"]).buffer(35, quad_segs=2)))
                for row in selected]


def geographic_boxes(zones):
    cells = set()
    for g in zones:
        w, s, e, n = TO_WGS84.transform_bounds(*g.bounds)
        # Nearby ways can start outside the field, especially farm fences
        # split at a lane junction. Keep one extra cell each way.
        for x in range(math.floor(w * 100) - 1, math.floor(e * 100) + 2):
            for y in range(math.floor(s * 100) - 1, math.floor(n * 100) + 2):
                cells.add((x, y))
    return cells


def extract(item):
    file, data = item
    numbers = [n for n, _ in data]
    zones = [sh.from_wkb(wkb) for _, wkb in data]
    cells = geographic_boxes(zones)
    tree = sh.STRtree(zones)
    reader = (osmium.FileProcessor(file, thread_pool=osmium.io.ThreadPool(2))
              .with_locations("flex_mem").with_filter(osmium.filter.KeyFilter("barrier", "aeroway")))
    found = []
    count = 0
    for ob in reader:
        tags = ob.tags
        barrier, air = tags.get("barrier"), tags.get("aeroway")
        if barrier not in BARRIERS and air not in AIRWAY:
            continue
        if tags.get("disused") == "yes" or tags.get("abandoned") == "yes":
            continue
        is_point = ob.is_node()
        if not is_point and (not ob.is_way() or not 2 <= len(ob.nodes) <= 3500):
            continue
        refs = (ob.location,) if is_point else (ob.nodes[0].location, ob.nodes[-1].location, ob.nodes[len(ob.nodes)//2].location)
        if not any(p.valid() and (math.floor(p.lon * 100), math.floor(p.lat * 100)) in cells for p in refs):
            continue
        if is_point:
            geom = sh.Point(*TO_BNG.transform(ob.location.lon, ob.location.lat))
        else:
            coords = [(n.location.lon, n.location.lat) for n in ob.nodes if n.location.valid()]
            if len(coords) < 2:
                continue
            lon, lat = zip(*coords, strict=True)
            x, y = TO_BNG.transform(lon, lat)
            geom = sh.LineString(zip(x, y, strict=True))
            if not .3 <= geom.length <= 16000.:
                continue
        matches = tree.query(geom, predicate="intersects")
        if len(matches) == 0:
            continue
        info = {k: v for k, v in tags if k in TAGS}
        for j in matches:
            clipped = geom.intersection(zones[j]) if not is_point else geom
            for part in sh.get_parts(clipped):
                if not part.is_empty and part.geom_type in ("Point", "LineString") and (
                        part.geom_type == "Point" or part.length >= 1.1):
                    found.append([numbers[j], ("n" if is_point else "w") + str(ob.id), info,
                                  sh.to_wkb(sh.set_precision(part, .02), hex=True)])
                    count += 1
    return file.name, count, found


def read(path):
    with gzip.open(path, "rt") as f:
        return json.load(f)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("clubs", type=Path)
    p.add_argument("vector", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    args = p.parse_args()
    inputs = sorted(args.vector.glob("*.osm.pbf"))
    if not inputs:
        p.error("No local OSM extracts")
    signature = {"revision": REVISION, "clubs": hash_file(args.clubs),
                 "vector": [[f.name, f.stat().st_size, f.stat().st_mtime_ns] for f in inputs]}
    if args.output.is_file() and read(args.output).get("inputs") == signature:
        print("Reused matching airfield perimeter extraction", flush=True)
        return
    search = search_extents(args.clubs)
    data = {}
    with ProcessPoolExecutor(max_workers=args.jobs) as workers:
        for name, count, rows in workers.map(extract, ((p, search) for p in inputs)):
            if count:
                print(name, count, flush=True)
            for loc, uid, tags, wkb in rows:
                data.setdefault((loc, uid, wkb), [loc, uid, tags, wkb])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    stage = args.output.with_suffix(".part")
    with gzip.open(stage, "wt", compresslevel=5) as f:
        json.dump({"inputs": signature, "records": list(data.values())}, f, separators=(",", ":"))
    stage.replace(args.output)
    print("Retained", len(data), "perimeter segments and markers", flush=True)


if __name__ == "__main__":
    main()
