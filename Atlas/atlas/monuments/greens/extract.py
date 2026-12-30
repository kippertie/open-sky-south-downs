"""Extract civic point, line and area evidence from existing Geofabrik snapshots."""

from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, as_completed
from contextlib import closing
import hashlib
import json
import math
from pathlib import Path
import sqlite3

import osmium
from pyproj import Transformer
import shapely as sh

from .tags import GROUND, PAIRS, fields, kind

TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
PRECISION_M = .1
EXTENT = (-160000., -10000., 755000., 1260000.)
RANK = {"point": 1, "line": 2, "area": 3}
SCHEMA = """
PRAGMA temp_store=MEMORY;
CREATE TABLE raw (
    uid TEXT PRIMARY KEY, version INTEGER NOT NULL, rank INTEGER NOT NULL,
    kind TEXT NOT NULL, role TEXT NOT NULL, attributes TEXT NOT NULL, geometry BLOB NOT NULL
) WITHOUT ROWID;
CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
"""
INSERT = """
INSERT INTO raw VALUES (?,?,?,?,?,?,?)
ON CONFLICT(uid) DO UPDATE SET
    version=excluded.version, rank=excluded.rank, kind=excluded.kind, role=excluded.role,
    attributes=excluded.attributes, geometry=excluded.geometry
WHERE (excluded.version, excluded.rank, length(excluded.geometry))>
      (raw.version, raw.rank, length(raw.geometry))
"""


def compact(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"))


def descriptor(source):
    stat = source.stat()
    digest = hashlib.sha256()
    for path in (Path(__file__), Path(__file__).with_name("tags.py"),
                 Path(__file__).resolve().parents[2] / "landuse" / "categories.py"):
        digest.update(path.read_bytes())
    return {"filename": source.name, "mtime_ns": stat.st_mtime_ns, "bytes": stat.st_size,
            "extractor_sha256": digest.hexdigest()}


def transform(obj, role, selected):
    if role == "point":
        geometry = sh.Point(*TO_BNG.transform(obj.location.lon, obj.location.lat))
    else:
        maker = FACTORY.create_multipolygon if role == "area" else FACTORY.create_linestring
        geometry = sh.transform(sh.from_wkb(maker(obj)), TO_BNG.transform, interleaved=False)
    if not sh.is_valid(geometry):
        geometry = sh.make_valid(geometry, method="structure", keep_collapsed=False)
    if geometry.geom_type == "GeometryCollection":
        geometry = sh.union_all([
            part for part in geometry.geoms if part.geom_type in {"Polygon", "MultiPolygon"}
        ])
    if geometry.is_empty or not all(map(math.isfinite, geometry.bounds)):
        return None
    w, s, e, n = geometry.bounds
    if not (EXTENT[0] <= w <= e <= EXTENT[2] and EXTENT[1] <= s <= n <= EXTENT[3]):
        return None
    if role == "area":
        if geometry.geom_type not in {"Polygon", "MultiPolygon"}:
            return None
        if selected in GROUND:
            low, high = .8, 6e6 if selected in {"cemetery", "village_green"} else 1e6
        else:
            low, high = .18, 50000.
        if not low <= geometry.area <= high or max(e - w, n - s) > 6000:
            return None
        if geometry.geom_type == "MultiPolygon" and len(geometry.geoms) == 1:
            geometry = geometry.geoms[0]
    if role == "line" and not .4 <= geometry.length <= 25.:
        return None
    geometry = sh.set_precision(geometry, PRECISION_M)
    return None if geometry.is_empty else sh.normalize(geometry)


def extract(source, raw_dir, force=False):
    region = source.name.split(".")[0]
    target = raw_dir / f"{region}.sqlite3"
    expected = descriptor(source)
    if target.is_file() and not force:
        with closing(sqlite3.connect(target.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            values = dict(db.execute("SELECT key,value FROM metadata"))
        if values["descriptor"] == compact(expected):
            return region, "reused", json.loads(values["counts"])
    temp = target.with_suffix(".partial")
    temp.unlink(missing_ok=True)
    counts = Counter()
    try:
        processor = (osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(1))
                     .with_locations("flex_mem")
                     .with_areas(osmium.filter.TagFilter(*PAIRS))
                     .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.WAY | osmium.osm.AREA))
                     .with_filter(osmium.filter.TagFilter(*PAIRS)))
        stamp = processor.header.get("osmosis_replication_timestamp")
        with closing(sqlite3.connect(temp)) as db:
            db.executescript(SCHEMA)
            batch = []
            for obj in processor:
                role = "area" if obj.is_area() else "point" if obj.is_node() else "line"
                tags = obj.tags
                selected = kind(tags, role)
                if selected is None or (role == "line" and obj.is_closed()):
                    continue
                from_way = obj.from_way() if role == "area" else role == "line"
                prefix = "w" if from_way else "r" if role == "area" else "n"
                uid = f"{prefix}{obj.orig_id() if role == 'area' else obj.id}"
                try:
                    geometry = transform(obj, role, selected)
                except (ValueError, RuntimeError, osmium.InvalidLocationError, sh.errors.GEOSException):
                    geometry = None
                if geometry is None:
                    counts["unusable_geometry"] += 1
                    continue
                attributes = fields(tags, selected, role, from_way)
                blob = sh.to_wkb(geometry, output_dimension=2, byte_order=1)
                batch.append((uid, obj.version, RANK[role], selected, role, compact(attributes), blob))
                counts[selected] += 1
                if len(batch) >= 4000:
                    db.executemany(INSERT, batch)
                    batch.clear()
            db.executemany(INSERT, batch)
            counts["raw_features"] = db.execute("SELECT count(*) FROM raw").fetchone()[0]
            db.executemany("INSERT INTO metadata VALUES (?,?)", (
                ("descriptor", compact(expected)), ("snapshot", compact(stamp)), ("counts", compact(counts)),
            ))
            db.commit()
        temp.replace(target)
    finally:
        temp.unlink(missing_ok=True)
    return region, "built", dict(counts)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--cache", required=True, type=Path)
    cli.add_argument("--out", required=True, type=Path)
    cli.add_argument("--jobs", type=int, choices=(1, 2, 3), default=2)
    cli.add_argument("--force", action="store_true")
    args = cli.parse_args()
    paths = sorted((args.cache / "vector").glob("*.osm.pbf"), key=lambda p: (-p.stat().st_size, p.name))
    if len(paths) != 49:
        cli.error(f"Expected 49 regional PBFs, found {len(paths)}")
    raw = args.out.resolve() / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(args.jobs) as pool:
        futures = [pool.submit(extract, p, raw, args.force) for p in paths]
        for future in as_completed(futures):
            region, state, report = future.result()
            print(region, state, compact(report), flush=True)


if __name__ == "__main__":
    main()
