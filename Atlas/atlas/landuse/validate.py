"""Verify polygon values and representative parts of the GB land-use index."""

from __future__ import annotations

import argparse
from concurrent.futures import ProcessPoolExecutor
from contextlib import closing
import hashlib
import json
from pathlib import Path
import sqlite3
from statistics import median
import time
import zlib

import numpy as np
import shapely as sh

from . import COORD_SCALE, FILENAME, _read
from .categories import BITS, CATEGORIES, classify


WINDOWS = {
    "central London": ((524000, 174000, 536000, 186000),
                       ("park", "commercial", "retail", "residential", "paved", "footway", "water")),
    "Royal Docks": ((537000, 176000, 546000, 185000), ("industrial", "airfield", "storage", "water", "parking")),
    "Cardiff docks": ((316000, 170400, 324000, 178400), ("industrial", "port", "storage", "parking", "water")),
    "Southampton docks": ((435000, 107000, 447000, 119000), ("industrial", "port", "storage", "paved", "parking")),
    "Purbeck": ((394000, 78200, 406000, 90200), ("heath", "beach", "woodland", "farmland", "water")),
    "Eryri": ((254900, 348400, 266900, 360400), ("woodland", "bare_rock", "heath", "grass", "water")),
    "Talgarth": ((312000, 227000, 324000, 239000), ("woodland", "meadow", "grass", "farmland", "airfield")),
    "Portmoak": ((313000, 696000, 322000, 705000), ("woodland", "farmland", "grass", "water", "airfield")),
    "Cairngorms": ((279550, 796500, 291550, 808500), ("woodland", "conifer", "heath", "farmland", "water")),
    "Lasham": ((464700, 140400, 470700, 146400), ("woodland", "farmland", "grass", "airfield")),
    "Challock": ((594800, 146300, 600800, 152300), ("woodland", "farmland", "grass", "airfield")),
}


def smoke_tags():
    examples = [
        ({"highway": "residential", "surface": "asphalt"}, True, ()),
        ({"area:highway": "footway", "surface": "paving_stones"}, True, ("footway", "paved")),
        ({"highway": "service", "surface": "asphalt", "area": "yes", "bridge": "yes"}, True, ()),
        ({"landuse": "industrial", "building": "warehouse"}, True, ()),
        ({"landuse": "industrial", "industrial": "container_terminal", "type": "multipolygon"}, False,
         ("industrial", "port", "storage")),
        ({"landuse": "residential", "boundary": "administrative", "admin_level": "6"}, False, ()),
        ({"power": "generator", "generator:source": "solar", "location": "roof"}, True, ()),
        ({"natural": "wetland", "wetland": "tidalflat"}, True, ("wetland", "mud")),
        ({"natural": "wood", "leaf_type": "needleleaved"}, True, ("woodland", "conifer")),
        ({"leisure": "track", "surface": "asphalt"}, True, ()),
        ({"aeroway": "runway", "surface": "asphalt", "area": "yes"}, True, ("airfield", "paved")),
        ({"aeroway": "runway", "surface": "asphalt"}, True, ()),
        ({"landuse": "basin", "basin": "detention"}, True, ()),
    ]
    for tags, way, expected in examples:
        actual = classify(tags, way)
        if actual != sum(BITS[k] for k in expected):
            raise AssertionError((tags, expected, [k for k in BITS if actual & BITS[k]]))


def summary(job):
    name, path = job
    box, required = WINDOWS[name]
    start = time.monotonic()
    groups = _read(path, *box)
    dt_ms = (time.monotonic() - start) * 1000.
    if missing := set(required) - groups.keys():
        raise AssertionError(f"{name} missing evidence for {sorted(missing)}")
    inside = sh.box(*box)
    for category, values in groups.items():
        if not (values.ndim == 1 and values.dtype == np.dtype(object) and len(values)
                and np.all(sh.get_type_id(values) == 3) and np.all(sh.is_valid(values))
                and np.all(sh.intersects(values, inside))):
            raise AssertionError((name, category, "invalid read result"))
        if len(set(sh.to_wkb(values))) != len(values):
            raise AssertionError((name, category, "duplicate outlines"))
    key_areas = {}
    for expected in required:
        area = sh.area(sh.intersection(groups[expected], inside))
        key_areas[expected] = round(float(np.sum(area)) / 1e6, 3)
    return {"bbox_bng": list(box), "classes": len(groups), "category_polygons": {k: len(g) for k, g in groups.items()},
            "key_area_overlaps_counted_km2": key_areas, "read_ms": round(dt_ms, 2)}


def audit_records(path, thorough):
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        meta = dict((key, json.loads(value)) for key, value in db.execute("SELECT key,value FROM metadata"))
        expected = meta["summary"]["polygons"]
        assert meta["crs"] == "EPSG:27700" and tuple(meta["categories"]) == CATEGORIES
        assert db.execute("SELECT count(*) FROM polygon").fetchone()[0] == expected
        assert db.execute("SELECT count(*) FROM polygon_bbox").fetchone()[0] == expected
        assert db.execute("SELECT rtreecheck('polygon_bbox')").fetchone()[0] == "ok"
        records = db.execute("""
            SELECT p.geometry,b.min_e,b.min_n,b.max_e,b.max_n
            FROM polygon p CROSS JOIN polygon_bbox b ON p.id=b.id
            WHERE p.id%?=0 ORDER BY p.id
        """, (1 if thorough else 1409,))
        tested = 0
        while batch := records.fetchmany(8192):
            bodies = [zlib.decompress(data[0]) if data[0][0] == 0x78 else data[0] for data in batch]
            sample = sh.from_wkb(np.asarray(bodies, dtype=object))
            bounds = np.asarray([data[1:] for data in batch], dtype=np.int32)
            assert np.all(np.isfinite(sh.bounds(sample))) and np.all(sh.is_valid(sample))
            assert np.all(sh.get_type_id(sample) == 3)
            assert np.any(bounds) and np.array_equal(np.rint(sh.bounds(sample) * COORD_SCALE).astype(np.int32), bounds)
            tested += len(batch)
    return expected, tested


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("index", nargs="?", type=Path, default=Path("cache/landuse") / FILENAME)
    parser.add_argument("--all-polygons", action="store_true", help="Decode and validate every national polygon")
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    smoke_tags()
    with args.index.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    published = args.index.with_suffix(".audit.json")
    if published.is_file():
        assert json.loads(published.read_text())["sha256"] == digest
    total, sample = audit_records(args.index, args.all_polygons)
    with ProcessPoolExecutor(max_workers=args.jobs) as workers:
        results = dict(zip(WINDOWS, workers.map(summary, ((k, args.index) for k in WINDOWS)), strict=True))
    if _read(args.index, 740000, 35000, 752000, 47000):
        raise AssertionError("Unmapped offshore test box returned land polygons")
    assert results["Southampton docks"]["key_area_overlaps_counted_km2"]["port"] > 1.
    result = {"source_sha256": digest, "total_polygons": total, "verified_polygon_payloads": sample,
              "parallel_read_jobs": args.jobs, "median_window_read_ms": median(r["read_ms"] for r in results.values()),
              "spot_checks": results}
    dest = args.index.with_suffix(".validation.json")
    stage = dest.with_suffix(".partial")
    stage.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    stage.replace(dest)
    print(f"Verified {sample:,} of {total:,} polygon payloads and {len(results)} spot checks. "
          f"Median read {result['median_window_read_ms']:.0f} ms.")


if __name__ == "__main__":
    main()
