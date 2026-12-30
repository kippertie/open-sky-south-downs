"""Extract portable, deduplicable OSM land-use polygons from regional PBFs."""

from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, as_completed
import hashlib
import json
import math
from pathlib import Path
import sqlite3
import time
from contextlib import closing

import osmium
from pyproj import Transformer
import shapely as sh

from .categories import BITS, KEYS, classify


REVISION = 2
PRECISION_M = .10
BOUNDS = (-100000., -55000., 790000., 1320000.)
PROJECTION = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
CLASS_RULE_HASH = hashlib.sha256(Path(__file__).with_name("categories.py").read_bytes()).hexdigest()

SCHEMA = """
PRAGMA page_size=16384;
PRAGMA journal_mode=OFF;
PRAGMA synchronous=OFF;
CREATE TABLE feature (
    osm_key INTEGER PRIMARY KEY,
    version INTEGER NOT NULL,
    categories INTEGER NOT NULL,
    area REAL NOT NULL,
    geometry BLOB NOT NULL
);
CREATE TABLE metadata (key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
"""


def descriptor(source):
    stat = source.stat()
    return {
        "source": source.name,
        "pbf_bytes": stat.st_size,
        "mtime_ns": stat.st_mtime_ns,
        "extract_revision": REVISION,
        "classification_sha256": CLASS_RULE_HASH,
    }


def reusable(path, expected):
    if not path.is_file():
        return None
    try:
        with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            stored = dict(db.execute("SELECT key,value FROM metadata"))
    except sqlite3.Error:
        return None
    if json.loads(stored.get("descriptor", "{}")) != expected:
        return None
    return json.loads(stored["results"])


def polygon_parts(geometry):
    if geometry.geom_type == "Polygon":
        yield geometry
    elif geometry.geom_type in ("MultiPolygon", "GeometryCollection"):
        for p in geometry.geoms:
            yield from polygon_parts(p)


def clean(area, stats):
    try:
        geo = sh.from_wkb(FACTORY.create_multipolygon(area))
        geo = sh.transform(geo, PROJECTION.transform, interleaved=False)
    except (RuntimeError, ValueError, osmium.InvalidLocationError, sh.errors.GEOSException):
        stats["invalid_source_geometry"] += 1
        return None
    if geo.is_empty or not all(math.isfinite(d) for d in geo.bounds):
        stats["empty_or_nonfinite"] += 1
        return None
    w, s, e, n = geo.bounds
    if e < BOUNDS[0] or n < BOUNDS[1] or w > BOUNDS[2] or s > BOUNDS[3] or max(e - w, n - s) > 210000.:
        stats["outside_scope_or_extreme_span"] += 1
        return None
    try:
        if not sh.is_valid(geo):
            geo = sh.make_valid(geo, method="structure", keep_collapsed=False)
            stats["repaired"] += 1
        geo = sh.set_precision(geo, PRECISION_M)
    except sh.errors.GEOSException:
        stats["geometry_repair_failure"] += 1
        return None
    parts = [one for one in polygon_parts(geo) if one.area >= .22]
    if not parts:
        stats["submetre_or_empty"] += 1
        return None
    if sum(one.area for one in parts) > 1.65e9:
        stats["extreme_area"] += 1
        return None
    return sh.normalize(parts[0] if len(parts) == 1 else sh.MultiPolygon(parts))


def raw_path(root, source):
    return root / f"{source.name.removesuffix('.osm.pbf')}.sqlite3"


def extract(job):
    source, root = job
    dest = raw_path(root, source)
    expected = descriptor(source)
    cached = reusable(dest, expected)
    if cached is not None:
        return source.name, cached, "reused"
    clock = time.monotonic()
    begin = osmium.FileProcessor(source).header
    stamp = begin.get("osmosis_replication_timestamp")
    processor = (osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(2))
                 .with_locations("flex_mem")
                 .with_areas(osmium.filter.KeyFilter(*KEYS))
                 .with_filter(osmium.filter.EntityFilter(osmium.osm.AREA))
                 .with_filter(osmium.filter.KeyFilter(*KEYS)))
    stage = dest.with_suffix(".part")
    if stage.exists():
        stage.unlink()
    stats = Counter()
    batch = []
    sql = "INSERT INTO feature VALUES (?, ?, ?, ?, ?)"
    try:
        with closing(sqlite3.connect(stage)) as db:
            db.executescript(SCHEMA)
            for a in processor:
                is_way = a.from_way()
                mask = classify(a.tags, is_way)
                if not mask:
                    continue
                shape = clean(a, stats)
                if shape is None:
                    continue
                if mask & BITS["power"] and a.tags.get("power") == "generator" and (
                        a.tags.get("location") not in ("ground", "surface", "outdoor") and shape.area < 250.):
                    mask &= ~BITS["power"]
                    if not mask:
                        stats["small_generators_without_ground_tag"] += 1
                        continue
                key = 2 * a.orig_id() + int(not is_way)
                geometry = sh.to_wkb(shape, output_dimension=2, byte_order=1, include_srid=False)
                batch.append((key, a.version, mask, shape.area, geometry))
                stats["ways" if is_way else "relations"] += 1
                if len(batch) >= 4096:
                    db.executemany(sql, batch)
                    batch.clear()
            if batch:
                db.executemany(sql, batch)
            stats["seconds"] = round(time.monotonic() - clock, 3)
            db.executemany("INSERT INTO metadata VALUES (?,?)", (
                ("descriptor", json.dumps(expected)),
                ("timestamp", json.dumps(stamp)),
                ("results", json.dumps(dict(stats))),
            ))
            db.commit()
        stage.replace(dest)
    except BaseException:
        stage.unlink(missing_ok=True)
        raise
    return source.name, dict(stats), "built"


def inputs(vector):
    regions = sorted(vector.glob("*.osm.pbf"))
    if not regions:
        raise ValueError(f"No regional PBF inputs in {vector}")
    if any(not f.is_file() or f.stat().st_size == 0 for f in regions):
        raise ValueError("One or more regional extract files are unavailable")
    return regions


def survey(regions, destination, jobs):
    destination.mkdir(parents=True, exist_ok=True)
    queue = sorted(regions, key=lambda file: -file.stat().st_size)
    with ProcessPoolExecutor(max_workers=jobs) as workers:
        pending = [workers.submit(extract, (f, destination)) for f in queue]
        for item in as_completed(pending):
            name, summary, method = item.result()
            print(name, method, summary, flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("vector", type=Path)
    p.add_argument("cache", type=Path)
    p.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    p.add_argument("--region", action="append", help="Optional exact regional stem for checking extraction")
    options = p.parse_args()
    all_regions = inputs(options.vector)
    if options.region:
        wanted = set(options.region)
        chosen = [f for f in all_regions if f.name.removesuffix(".osm.pbf") in wanted]
        if len(chosen) != len(wanted):
            p.error("Use regional filenames without the .osm.pbf extension")
    else:
        chosen = all_regions
    survey(chosen, options.cache / "raw", options.jobs)


if __name__ == "__main__":
    main()
