"""Extract explicitly mapped commercial frontages from cached Geofabrik PBFs."""

from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, as_completed
from contextlib import closing
import hashlib
import json
import math
import os
from pathlib import Path
import sqlite3

import osmium
from pyproj import Transformer
import shapely as sh

from .tags import ENTRANCE_RANK, PAIR_FILTER, classify, entrance, fields

BNG = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
EXTENT = (-160000., -10000., 755000., 1260000.)
SCHEMA = """
PRAGMA temp_store=MEMORY;
CREATE TABLE raw(
    uid TEXT PRIMARY KEY, version INTEGER NOT NULL, kind TEXT NOT NULL, subtype TEXT NOT NULL,
    role TEXT NOT NULL, attributes TEXT NOT NULL, geometry BLOB NOT NULL
) WITHOUT ROWID;
CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
"""
UPSERT = """
INSERT INTO raw VALUES (?,?,?,?,?,?,?)
ON CONFLICT(uid) DO UPDATE SET version=excluded.version, kind=excluded.kind,
    subtype=excluded.subtype, role=excluded.role, attributes=excluded.attributes, geometry=excluded.geometry
WHERE (excluded.version, length(excluded.geometry)) > (raw.version, length(raw.geometry))
"""


def compact(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"))


def descriptor(source):
    stat = source.stat()
    digest = hashlib.sha256()
    root = Path(__file__).resolve().parents[2]
    for path in (Path(__file__), Path(__file__).with_name("tags.py"),
                 root / "houses" / "annotations" / "tags.py",
                 root / "monuments" / "greens" / "tags.py"):
        digest.update(path.read_bytes())
    return {"file": source.name, "bytes": stat.st_size, "mtime_ns": stat.st_mtime_ns,
            "extractor_sha256": digest.hexdigest()}


def point(location):
    e, n = BNG.transform(location.lon, location.lat)
    return round(e, 1), round(n, 1)


def geometry(obj, role):
    if role == "point":
        shape = sh.Point(point(obj.location))
    else:
        shape = sh.transform(sh.from_wkb(FACTORY.create_multipolygon(obj)), BNG.transform, interleaved=False)
        if not shape.is_valid:
            shape = sh.make_valid(shape, method="structure", keep_collapsed=False)
        if shape.geom_type == "GeometryCollection":
            shape = sh.union_all([p for p in shape.geoms if p.geom_type in {"Polygon", "MultiPolygon"}])
        if (shape.geom_type not in {"Polygon", "MultiPolygon"} or not .8 <= shape.area <= 150000
                or max(shape.bounds[2] - shape.bounds[0], shape.bounds[3] - shape.bounds[1]) > 1000):
            return None
        if shape.geom_type == "MultiPolygon" and len(shape.geoms) == 1:
            shape = shape.geoms[0]
    if shape.is_empty or not all(map(math.isfinite, shape.bounds)):
        return None
    w, s, e, n = shape.bounds
    if not (EXTENT[0] <= w <= e <= EXTENT[2] and EXTENT[1] <= s <= n <= EXTENT[3]):
        return None
    shape = sh.set_precision(shape, .1)
    return None if shape.is_empty else sh.normalize(shape)


def preferred_entry(obj, role, known):
    if role == "point":
        tag = known.get(obj.id)
        return (*point(obj.location), tag[1]) if tag else None
    if role != "footprint":
        return None
    refs = {
        node.ref: (node.location, *known[node.ref])
        for ring in obj.outer_rings() for node in ring if node.ref in known
    }
    if refs:
        highest = max(candidate[1] for candidate in refs.values())
        selected = [(location, direction) for location, rank, direction in refs.values() if rank == highest]
        if len(selected) == 1:
            location, direction = selected[0]
            return (*point(location), direction)
    return None


def extract(source, raw, force):
    target = raw / f"{source.name.split('.')[0]}.sqlite3"
    expected = descriptor(source)
    if target.is_file() and not force:
        with closing(sqlite3.connect(target.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            values = dict(db.execute("SELECT key, value FROM metadata"))
        if values.get("descriptor") == compact(expected):
            return source.name, "reused", json.loads(values["counts"])

    counts = Counter()
    work = target.with_suffix(f".{os.getpid()}.partial")
    try:
        pool = osmium.io.ThreadPool(1)
        processor = (
            osmium.FileProcessor(source, thread_pool=pool)
            .with_locations("flex_mem")
            .with_areas(osmium.filter.TagFilter(*PAIR_FILTER))
            .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.AREA))
            .with_filter(osmium.filter.TagFilter(*PAIR_FILTER, *(("entrance", k) for k in ENTRANCE_RANK)))
        )
        timestamp = processor.header.get("osmosis_replication_timestamp")
        with closing(sqlite3.connect(work)) as db:
            db.executescript(SCHEMA)
            batch = []
            entries = {}
            for obj in processor:
                tags = obj.tags
                role = "point"
                if obj.is_area():
                    if tags.get("area") == "no":
                        continue
                    role = ("footprint" if tags.get("building") not in {None, "no"}
                            or tags.get("building:part") not in {None, "no"} else "site")
                elif entry := entrance(tags):
                    if obj.location.valid():
                        entries[obj.id] = entry
                typed = classify(tags)
                if typed is None:
                    continue
                kind, subtype = typed
                try:
                    shape = geometry(obj, role)
                    door = preferred_entry(obj, role, entries) if shape is not None else None
                except (ValueError, RuntimeError, osmium.InvalidLocationError, sh.errors.GEOSException):
                    shape = None
                if shape is None:
                    counts["unusable_geometry"] += 1
                    continue
                attributes = fields(tags)
                if door is not None and shape.distance(sh.Point(door[:2])) <= .2:
                    attributes["entrance_e"], attributes["entrance_n"], direction = door
                    if direction is not None and "entrance_true_deg" not in attributes:
                        attributes["entrance_true_deg"] = direction
                uid = f"n{obj.id}" if role == "point" else f"{'w' if obj.from_way() else 'r'}{obj.orig_id()}"
                batch.append((uid, obj.version, kind, subtype, role, compact(attributes),
                              sh.to_wkb(shape, output_dimension=2, byte_order=1)))
                counts[kind] += 1
                if len(batch) >= 4000:
                    db.executemany(UPSERT, batch)
                    batch.clear()
            db.executemany(UPSERT, batch)
            counts["raw_features"] = db.execute("SELECT count(*) FROM raw").fetchone()[0]
            db.executemany("INSERT INTO metadata VALUES (?,?)", (
                ("descriptor", compact(expected)), ("snapshot", compact(timestamp)), ("counts", compact(counts)),
            ))
            db.commit()
        work.replace(target)
    finally:
        work.unlink(missing_ok=True)
    return source.name, "built", dict(counts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()
    paths = sorted((args.cache / "vector").glob("*.osm.pbf"), key=lambda p: (-p.stat().st_size, p.name))
    if len(paths) != 49:
        parser.error(f"Expected 49 regional PBFs, found {len(paths)}")
    raw = args.out.resolve() / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(args.jobs) as pool:
        futures = [pool.submit(extract, source, raw, args.force) for source in paths]
        for future in as_completed(futures):
            filename, status, counts = future.result()
            print(filename, status, compact(counts), flush=True)


if __name__ == "__main__":
    main()
