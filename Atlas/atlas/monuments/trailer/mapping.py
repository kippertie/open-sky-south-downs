"""Find locally mapped trailer-parking and rigging evidence in the existing PBFs."""

from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, as_completed
from contextlib import closing
import gzip
import hashlib
import json
from math import floor
from pathlib import Path
import re

import osmium
from pyproj import Transformer
import shapely as sh

from ...clubs import club_catalogue as clubs


VERSION = 1
TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
TO_GEO = Transformer.from_crs(27700, 4326, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
LOCAL_KEYS = ("parking", "amenity", "aeroway", "landuse", "leisure", "tourism", "name")
TRAILERS = re.compile(r"\b(?:glider|sailplane|gliding|aircraft)\b[^;]{0,30}\btrailers?\b|\btrailers?\s+(?:parking|park|storage)\b", re.I)
RIGGING = re.compile(r"\b(?:glider\s+)?(?:rigging|de[- ]?rigging)\s+(?:bay|area|apron|ground|strip)\b", re.I)
PRIVATE_SITE = frozenset(("historical", "open_ground"))


def descriptor(club_path, sources):
    with club_path.open("rb") as f:
        club_hash = hashlib.file_digest(f, "sha256").hexdigest()
    return {"revision": VERSION, "clubs": club_hash,
            "regions": [[p.name, p.stat().st_size, p.stat().st_mtime_ns] for p in sources]}


def extents(path):
    result = []
    with closing(clubs.connect(path)) as db:
        for s in clubs.site_list(db):
            if s["label"].startswith(("RAF ", "RNS ")):
                continue
            for l in clubs.locations(db, s["code"]):
                if l["source_uid"] is None:
                    continue
                source = db.execute("SELECT tags FROM feature WHERE uid=?", (l["source_uid"],)).fetchone()
                tags = json.loads(source[0]) if source else {}
                if tags.get("site_type") in PRIVATE_SITE or tags.get("landuse") == "military":
                    continue
                input_shape = l["geometry"]
                if input_shape is not None and input_shape.area:
                    search = input_shape.buffer(80., quad_segs=3)
                else:
                    search = sh.Point(l["easting"], l["northing"]).buffer(640.)
                result.append((l["id"], sh.to_wkb(search)))
    return result


def geographic_boxes(zones):
    cells = set()
    for g in zones:
        w, s, e, n = TO_GEO.transform_bounds(*g.bounds)
        for x in range(floor(w * 100) - 1, floor(e * 100) + 2):
            for y in range(floor(s * 100) - 1, floor(n * 100) + 2):
                cells.add((x, y))
    return cells


def kind(tags):
    if tags.get("disused") == "yes" or tags.get("abandoned") == "yes" or tags.get("building", "no") != "no":
        return None
    names = " / ".join(tags.get(key, "") for key in ("name", "description", "ref"))
    parking = tags.get("parking")
    aviation = tags.get("aeroway")
    if aviation in ("rigging_area", "rigging") or RIGGING.search(names):
        return "rigging"
    if parking in ("glider_trailer", "aircraft_trailer") or TRAILERS.search(names):
        return "trailer_parking"
    if parking in ("trailer", "trailers"):
        return "general_trailer_parking"
    if tags.get("tourism") in ("camp_site", "caravan_site"):
        return "camping"
    return None


def near_one(obj, cells):
    if obj.is_node():
        try:
            loc = obj.location
            return loc.valid() and (floor(loc.lon * 100), floor(loc.lat * 100)) in cells
        except osmium.InvalidLocationError:
            return False
    try:
        for ring in obj.outer_rings():
            if any(n.location.valid() and (floor(n.location.lon * 100), floor(n.location.lat * 100)) in cells
                   for n in (ring[0], ring[len(ring) // 2])):
                return True
    except (IndexError, osmium.InvalidLocationError):
        return False
    return False


def extract(job):
    path, scope = job
    ids = [i for i, _ in scope]
    zones = [sh.from_wkb(v) for _, v in scope]
    cells = geographic_boxes(zones)
    index = sh.STRtree(zones)
    reader = (osmium.FileProcessor(path, thread_pool=osmium.io.ThreadPool(2))
              .with_locations("flex_mem")
              .with_areas(osmium.filter.KeyFilter(*LOCAL_KEYS))
              .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.AREA))
              .with_filter(osmium.filter.KeyFilter(*LOCAL_KEYS)))
    rows = []
    for obj in reader:
        role = kind(obj.tags)
        if role is None or not near_one(obj, cells):
            continue
        try:
            if obj.is_node():
                shape = sh.Point(*TO_BNG.transform(obj.location.lon, obj.location.lat))
                uid = "n" + str(obj.id)
            else:
                raw = sh.from_wkb(FACTORY.create_multipolygon(obj))
                shape = sh.transform(raw, TO_BNG.transform, interleaved=False)
                if not sh.is_valid(shape):
                    shape = sh.make_valid(shape)
                uid = ("w" if obj.from_way() else "r") + str(obj.orig_id())
                if not 8. <= shape.area <= 80000.:
                    continue
        except (RuntimeError, ValueError, osmium.InvalidLocationError, sh.errors.GEOSException):
            continue
        for k in index.query(shape, predicate="intersects"):
            if shape.area > 0. and shape.intersection(zones[k]).area < .68 * shape.area:
                continue
            data = sh.to_wkb(sh.normalize(sh.set_precision(shape, .1)), hex=True)
            rows.append((ids[k], uid, role, data))
    return path.name, rows


def read(path):
    with gzip.open(path, "rt") as f:
        return json.load(f)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=Path("cache"))
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    club_path = args.cache / "clubs" / "clubs.sqlite3"
    sources = sorted((args.cache / "vector").glob("*.osm.pbf"))
    if not sources:
        parser.error("Existing regional PBFs are required")
    state = descriptor(club_path, sources)
    folder = args.cache / "monuments" / "trailer"
    folder.mkdir(parents=True, exist_ok=True)
    output = folder / "mapping.json.gz"
    if output.is_file() and read(output)["inputs"] == state:
        print(f"Reused {output}")
        return
    scope = extents(club_path)
    results = set()
    sources.sort(key=lambda f: -f.stat().st_size)
    with ProcessPoolExecutor(max_workers=args.jobs) as workers:
        pending = [workers.submit(extract, (f, scope)) for f in sources]
        for future in as_completed(pending):
            name, rows = future.result()
            if rows:
                print(name, len(rows), flush=True)
            results.update(rows)
    part = output.with_suffix(".partial")
    with gzip.open(part, "wt", compresslevel=5) as stream:
        json.dump({"inputs": state, "records": sorted(results)}, stream, separators=(",", ":"))
    part.replace(output)
    print("Mapped trailer context", dict(Counter(r[2] for r in results)), flush=True)


if __name__ == "__main__":
    main()
