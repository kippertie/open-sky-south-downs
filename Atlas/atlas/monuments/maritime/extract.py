"""Extract maritime geometry from the project's local Geofabrik PBFs."""

from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, as_completed
from contextlib import closing
from dataclasses import asdict
import hashlib
import json
import math
from pathlib import Path
import sqlite3
import time

import osmium
from pyproj import Transformer
import shapely as sh

from .tags import KEYS, classify


REVISION = 3
PRECISION_M = .1
EXTENT = (-145000., -45000., 805000., 1310000.)
TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
CLASSIFIER_SHA = hashlib.sha256(Path(__file__).with_name("tags.py").read_bytes()).hexdigest()
RANK = {"point": 1, "axis": 2, "area": 3}

SCHEMA = """
PRAGMA page_size=8192;
PRAGMA journal_mode=OFF;
PRAGMA synchronous=OFF;
CREATE TABLE feature (
    uid TEXT PRIMARY KEY, version INTEGER NOT NULL, rank INTEGER NOT NULL,
    tags TEXT NOT NULL, geometry BLOB NOT NULL
) WITHOUT ROWID;
CREATE TABLE metadata (key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;
"""
INSERT = """
    INSERT INTO feature VALUES (?,?,?,?,?)
    ON CONFLICT(uid) DO UPDATE SET version=excluded.version,rank=excluded.rank,
        tags=excluded.tags,geometry=excluded.geometry
    WHERE (excluded.version,excluded.rank) > (feature.version,feature.rank)
"""


def inputs(vector):
    paths = sorted(vector.glob("*.osm.pbf"))
    if not paths or any(not p.is_file() or p.stat().st_size == 0 for p in paths):
        raise ValueError(f"Regional cached extracts are unavailable in {vector}")
    return paths


def raw_path(folder, path):
    return folder / f"{path.name.removesuffix('.osm.pbf')}.sqlite3"


def descriptor(path):
    stat = path.stat()
    return {"source": path.name, "bytes": stat.st_size, "mtime_ns": stat.st_mtime_ns,
            "revision": REVISION, "classifier_sha256": CLASSIFIER_SHA}


def matching(destination, expected):
    if not destination.is_file():
        return None
    try:
        with closing(sqlite3.connect(destination.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            values = dict((k, json.loads(v)) for k, v in db.execute("SELECT key,value FROM metadata"))
    except (sqlite3.Error, ValueError):
        return None
    return values if values.get("descriptor") == expected else None


def poly_parts(geometry):
    if geometry.geom_type == "Polygon":
        yield geometry
    elif geometry.geom_type in ("MultiPolygon", "GeometryCollection"):
        for p in geometry.geoms:
            yield from poly_parts(p)


def geometry(obj, role):
    if role == "point":
        if not obj.location.valid():
            return None
        return sh.Point(*TO_BNG.transform(obj.location.lon, obj.location.lat))
    fn = FACTORY.create_multipolygon if role == "area" else FACTORY.create_linestring
    wgs = sh.from_wkb(fn(obj))
    bng = sh.transform(wgs, TO_BNG.transform, interleaved=False)
    if role == "area" and not bng.is_valid:
        parts = list(poly_parts(sh.make_valid(bng, method="structure", keep_collapsed=False)))
        bng = sh.union_all(parts)
    return bng


def extract(job):
    source, folder = job
    dest = raw_path(folder, source)
    expected = descriptor(source)
    cached = matching(dest, expected)
    if cached is not None:
        return source.name, cached["counts"], "reused"
    start = time.monotonic()
    header = osmium.FileProcessor(source).header
    stamp = header.get("osmosis_replication_timestamp")
    processor = (osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(2))
                 .with_locations("flex_mem")
                 .with_areas(osmium.filter.KeyFilter(*KEYS))
                 .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.WAY | osmium.osm.AREA))
                 .with_filter(osmium.filter.KeyFilter(*KEYS)))
    temp = dest.with_suffix(".partial")
    temp.unlink(missing_ok=True)
    counts = Counter()
    batch = []
    try:
        with closing(sqlite3.connect(temp)) as db:
            db.executescript(SCHEMA)
            for obj in processor:
                role = "point" if obj.is_node() else "axis" if obj.is_way() else "area"
                data = classify(obj.tags, role)
                if not data:
                    continue
                if role == "area":
                    kind, ident = ("w" if obj.from_way() else "r"), obj.orig_id()
                else:
                    kind, ident = ("n" if role == "point" else "w"), obj.id
                try:
                    g = geometry(obj, role)
                    if g is None or g.is_empty or not all(math.isfinite(n) for n in g.bounds):
                        continue
                    a, b, c, d = g.bounds
                    if c < EXTENT[0] or d < EXTENT[1] or a > EXTENT[2] or b > EXTENT[3]:
                        continue
                    if role == "area" and (g.area < .8 or g.area > 260e6):
                        continue
                    if data.kind == "lake" and g.area < 65000.:
                        continue
                    if role == "axis" and not .55 <= g.length <= 12000.:
                        continue
                    g = sh.set_precision(g, PRECISION_M)
                    if g.is_empty:
                        continue
                except (ValueError, RuntimeError, osmium.InvalidLocationError, sh.errors.GEOSException):
                    counts["unusable_geometry"] += 1
                    continue
                row = asdict(data)
                row["geometry_role"] = role
                data_wkb = sh.to_wkb(sh.normalize(g), output_dimension=2, byte_order=1)
                batch.append((kind + str(ident), obj.version, RANK[role],
                              json.dumps(row, separators=(",", ":")), data_wkb))
                counts[data.kind] += 1
                if len(batch) >= 4000:
                    db.executemany(INSERT, batch)
                    batch.clear()
            if batch:
                db.executemany(INSERT, batch)
            counts["retained"] = db.execute("SELECT count(*) FROM feature").fetchone()[0]
            counts["seconds"] = round(time.monotonic() - start, 3)
            db.executemany("INSERT INTO metadata VALUES (?,?)", (
                ("descriptor", json.dumps(expected)), ("timestamp", json.dumps(stamp)),
                ("counts", json.dumps(counts)),
            ))
            db.commit()
        temp.replace(dest)
    except BaseException:
        temp.unlink(missing_ok=True)
        raise
    return source.name, dict(counts), "built"


def survey(paths, folder, jobs):
    folder.mkdir(parents=True, exist_ok=True)
    queue = sorted(paths, key=lambda p: -p.stat().st_size)
    with ProcessPoolExecutor(max_workers=jobs) as workers:
        jobs = [workers.submit(extract, (p, folder)) for p in queue]
        for job in as_completed(jobs):
            name, result, state = job.result()
            if result["retained"]:
                print(name, state, result["retained"], "features", flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("vector", nargs="?", type=Path, default=Path("cache/vector"))
    p.add_argument("cache", nargs="?", type=Path, default=Path("cache/monuments/maritime"))
    p.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    p.add_argument("--region", action="append", help="Optional exact PBF region stem for a trial")
    opts = p.parse_args()
    files = inputs(opts.vector)
    if opts.region:
        stems = set(opts.region)
        files = [p for p in files if p.name.removesuffix(".osm.pbf") in stems]
        if len(files) != len(stems):
            p.error("Unknown regional PBF stem")
    survey(files, opts.cache / "raw", opts.jobs)


if __name__ == "__main__":
    main()
