"""Extract annotated footprints and solar mapping from cached Geofabrik files."""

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

from .tags import KEYS, classify

TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
PRECISION_M = .1
EXTENT = (-160000., -10000., 755000., 1260000.)
SCHEMA = """
PRAGMA temp_store=MEMORY;
CREATE TABLE raw(
    uid TEXT PRIMARY KEY, version INTEGER NOT NULL, role TEXT NOT NULL,
    attributes TEXT NOT NULL, geometry BLOB NOT NULL
) WITHOUT ROWID;
CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
"""
UPSERT = """
INSERT INTO raw VALUES (?,?,?,?,?)
ON CONFLICT(uid) DO UPDATE SET
    version=excluded.version, role=excluded.role,
    attributes=excluded.attributes, geometry=excluded.geometry
WHERE excluded.version>raw.version
"""


def json_value(data):
    return json.dumps(data, sort_keys=True, separators=(",", ":"))


def proj_geometry(obj, area):
    if area:
        geometry = sh.from_wkb(FACTORY.create_multipolygon(obj))
        geometry = sh.transform(geometry, TO_BNG.transform, interleaved=False)
        if not sh.is_valid(geometry):
            geometry = sh.make_valid(geometry, method="structure", keep_collapsed=False)
        if geometry.geom_type == "GeometryCollection":
            geometry = sh.union_all([
                shape for shape in geometry.geoms if shape.geom_type in {"Polygon", "MultiPolygon"}
            ])
    else:
        geometry = sh.Point(*TO_BNG.transform(obj.location.lon, obj.location.lat))
    if sh.is_empty(geometry) or not all(math.isfinite(term) for term in geometry.bounds):
        return None
    xmin, ymin, xmax, ymax = geometry.bounds
    if not (EXTENT[0] <= xmin <= xmax <= EXTENT[2] and EXTENT[1] <= ymin <= ymax <= EXTENT[3]):
        return None
    if area and (geometry.area < .25 or geometry.area > 1e6
                 or max(xmax - xmin, ymax - ymin) > 1800):
        return None
    geometry = sh.set_precision(geometry, PRECISION_M)
    return None if sh.is_empty(geometry) else geometry


def descriptor(source):
    probe = source.stat()
    digest = hashlib.sha256()
    for path in (Path(__file__), Path(__file__).with_name("tags.py")):
        digest.update(path.read_bytes())
    return {"file": source.name, "mtime_ns": probe.st_mtime_ns, "bytes": probe.st_size,
            "extractor_sha256": digest.hexdigest()}


def extract(source, folder):
    dest = folder / f"{source.name.split('.')[0]}.sqlite3"
    expected = descriptor(source)
    if dest.is_file():
        with closing(sqlite3.connect(dest.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            recorded = dict(db.execute("SELECT key,value FROM metadata"))
            if recorded["descriptor"] == json_value(expected):
                return source.name, json.loads(recorded["counters"]), "reused"
    temp = dest.with_suffix(".partial")
    temp.unlink(missing_ok=True)
    counts = Counter()
    chunk = []
    try:
        thread_pool = osmium.io.ThreadPool(1)
        survey = (osmium.FileProcessor(source, thread_pool=thread_pool)
                  .with_locations("flex_mem")
                  .with_areas(osmium.filter.KeyFilter(*KEYS))
                  .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.AREA))
                  .with_filter(osmium.filter.KeyFilter(*KEYS)))
        timestamp = survey.header.get("osmosis_replication_timestamp")
        with closing(sqlite3.connect(temp)) as db:
            db.executescript(SCHEMA)
            for obj in survey:
                data, uncertain = classify(obj.tags)
                counts["ignored_colour_values"] += uncertain
                if not data:
                    continue
                area = obj.is_area()
                prefix = ("w" if obj.from_way() else "r") if area else "n"
                uid = prefix + str(obj.orig_id() if area else obj.id)
                try:
                    geometry = proj_geometry(obj, area)
                except (ValueError, RuntimeError, osmium.InvalidLocationError, sh.errors.GEOSException):
                    geometry = None
                if geometry is None:
                    counts["unusable_geometry"] += 1
                    continue
                blob = sh.to_wkb(sh.normalize(geometry), output_dimension=2, byte_order=1)
                chunk.append((uid, obj.version, "area" if area else "point", json_value(data), blob))
                counts["coloured_features"] += "colours" in data
                counts["solar_features"] += "solar" in data
                if len(chunk) == 4000:
                    db.executemany(UPSERT, chunk)
                    chunk.clear()
            if chunk:
                db.executemany(UPSERT, chunk)
            counts["raw_features"] = db.execute("SELECT count(*) FROM raw").fetchone()[0]
            db.executemany("INSERT INTO metadata VALUES (?,?)", [
                ("descriptor", json_value(expected)), ("replication_timestamp", json_value(timestamp)),
                ("counters", json_value(counts)),
            ])
            db.commit()
        temp.replace(dest)
    except BaseException:
        temp.unlink(missing_ok=True)
        raise
    return source.name, dict(counts), "built"


def survey(paths, folder, jobs):
    folder.mkdir(parents=True, exist_ok=True)
    queue = sorted(paths, key=lambda source: (-source.stat().st_size, source.name))
    with ProcessPoolExecutor(max_workers=jobs) as workers:
        tasks = [workers.submit(extract, path, folder) for path in queue]
        for task in as_completed(tasks):
            source, counters, status = task.result()
            print(source, status, json_value(counters), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--jobs", default=2, type=int, choices=(1, 2))
    opt = parser.parse_args()
    paths = sorted((opt.cache / "vector").glob("*.osm.pbf"))
    if len(paths) != 49:
        parser.error(f"Expected 49 regional sources, found {len(paths)} under {opt.cache / 'vector'}")
    survey(paths, opt.out.resolve() / "raw", opt.jobs)


if __name__ == "__main__":
    main()
