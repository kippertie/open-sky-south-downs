"""Assemble cleaned regional OSM extracts into the national land-use index."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import ExitStack, closing
import hashlib
import heapq
from itertools import groupby
import json
from pathlib import Path
import sqlite3
from tempfile import TemporaryDirectory
import time
import zlib

import shapely as sh

from . import APPLICATION_ID, COORD_SCALE, FILENAME, VERSION
from .categories import ALL_BITS, CATEGORIES
from .extract import BOUNDS, PRECISION_M, descriptor, inputs, polygon_parts, raw_path, reusable, survey


ATTRIBUTION = {
    "credit": "© OpenStreetMap contributors. Regional extracts by Geofabrik.",
    "mapping": "https://www.openstreetmap.org/copyright",
    "source": "https://download.geofabrik.de/europe/great-britain.html",
    "license": "https://opendatacommons.org/licenses/odbl/1-0/",
}
STAGING = """
PRAGMA page_size=16384;
PRAGMA journal_mode=OFF;
PRAGMA synchronous=OFF;
PRAGMA temp_store=MEMORY;
PRAGMA cache_size=-48000;
CREATE TABLE unique_polygon (
    digest BLOB PRIMARY KEY,
    categories INTEGER NOT NULL,
    square INTEGER NOT NULL,
    min_e INTEGER NOT NULL, max_e INTEGER NOT NULL,
    min_n INTEGER NOT NULL, max_n INTEGER NOT NULL,
    shape_area REAL NOT NULL,
    geometry BLOB NOT NULL
) WITHOUT ROWID;
"""
SCHEMA = f"""
PRAGMA application_id={APPLICATION_ID};
PRAGMA user_version={VERSION};
PRAGMA page_size=16384;
PRAGMA journal_mode=OFF;
PRAGMA synchronous=OFF;
PRAGMA cache_size=-48000;
CREATE TABLE polygon (
    id INTEGER PRIMARY KEY,
    categories INTEGER NOT NULL,
    geometry BLOB NOT NULL
);
CREATE VIRTUAL TABLE polygon_bbox USING rtree_i32(id, min_e, max_e, min_n, max_n);
CREATE TABLE metadata (key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;
"""
ADD_STAGE = """
    INSERT INTO unique_polygon VALUES (?,?,?,?,?,?,?,?,?)
    ON CONFLICT(digest) DO UPDATE SET categories=unique_polygon.categories|excluded.categories
    WHERE (unique_polygon.categories & excluded.categories) != excluded.categories
"""


def read_raw(path):
    db = sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)
    db.execute("PRAGMA cache_size=-1200")
    return db


def source_info(connection):
    meta = {k: json.loads(val) for k, val in connection.execute("SELECT key,value FROM metadata")}
    return meta["descriptor"] | {"timestamp": meta["timestamp"], "extraction": meta["results"]}


def raw_records(db, region):
    for k, v, mask, area, geom in db.execute("SELECT osm_key,version,categories,area,geometry FROM feature ORDER BY osm_key"):
        yield k, v, region, mask, area, geom


def polygon_wkb(shape):
    return sh.to_wkb(sh.normalize(shape), output_dimension=2, byte_order=1, include_srid=False)


def merge_relation(representations):
    # Two regional copies can contain different complete outer rings. Match
    # identical shells first to retain mapped holes even where a regional
    # extract includes only part of a relation's member list.
    by_shell = {}
    for wkb in representations:
        for part in polygon_parts(sh.from_wkb(wkb)):
            key = polygon_wkb(sh.Polygon(part.exterior))
            outer = by_shell.get(key)
            if outer is None:
                by_shell[key] = part
            elif not sh.equals_exact(outer, part, tolerance=0.0):
                by_shell[key] = outer.intersection(part)
    if len(by_shell) == 1:
        return next(iter(by_shell.values()))
    return sh.union_all(list(by_shell.values()), grid_size=PRECISION_M)


def resolve(rows, provenance, stats):
    if len(rows) == 1:
        key, _version, _region, bits, _area, raw = rows[0]
        return bits, sh.from_wkb(raw), raw
    stats["repeated_source_objects"] += len(rows) - 1
    current_version = max(r[1] for r in rows)
    latest = [r for r in rows if r[1] == current_version]
    stats["older_source_versions"] += len(rows) - len(latest)
    bits = 0
    for row in latest:
        bits |= row[3]
    geometries = {r[-1] for r in latest}
    if len(geometries) == 1:
        wkb = geometries.pop()
        return bits, sh.from_wkb(wkb), wkb
    if not rows[0][0] & 1:
        # Node movements can change a way's outline while retaining its way
        # version. Prefer the most recently replicated regional geometry.
        latest.sort(key=lambda r: (provenance[r[2]]["timestamp"] or "", r[4], -r[2]), reverse=True)
        wkb = latest[0][-1]
        stats["way_geometry_conflicts"] += 1
        return bits, sh.from_wkb(wkb), wkb
    stats["relation_geometry_conflicts"] += 1
    try:
        shape = merge_relation(sorted(geometries))
    except sh.errors.GEOSException:
        shape = None
    if shape is not None and not shape.is_empty and sh.is_valid(shape) and shape.area > .2:
        stats["relation_member_merges"] += 1
        return bits, shape, None
    wkb = max(latest, key=lambda r: (r[4], -r[2]))[-1]
    stats["relation_largest_copy_fallback"] += 1
    return bits, sh.from_wkb(wkb), wkb


def morton(east, north):
    result = 0
    for bit in range(10):
        result |= ((east >> bit) & 1) << (2 * bit)
        result |= ((north >> bit) & 1) << (2 * bit + 1)
    return result


def staged_row(shape, bits, raw):
    if raw is None:
        raw = polygon_wkb(shape)
    digest = hashlib.blake2b(raw, digest_size=16).digest()
    bounds = shape.bounds
    w, s, e, n = (round(value * COORD_SCALE) for value in bounds)
    east, north = int((.5 * (bounds[0] + bounds[2]) - BOUNDS[0]) // 3000), int((.5 * (bounds[1] + bounds[3]) - BOUNDS[1]) // 3000)
    return digest, bits, morton(max(0, east), max(0, north)), w, e, s, n, shape.area, raw


def stage_objects(raw_paths, work):
    stats = Counter()
    rows = []
    with ExitStack() as stack:
        stage = stack.enter_context(closing(sqlite3.connect(work)))
        stage.executescript(STAGING)
        raw = [stack.enter_context(closing(read_raw(path))) for path in raw_paths]
        provenance = [source_info(db) for db in raw]
        all_rows = heapq.merge(*(raw_records(db, i) for i, db in enumerate(raw)), key=lambda row: row[0])
        for _key, group in groupby(all_rows, key=lambda row: row[0]):
            records = list(group)
            categories, shape, canonical = resolve(records, provenance, stats)
            if not 0 < categories <= ALL_BITS:
                raise ValueError("Regional land-use extract contains an unrecognized category")
            stats["unique_source_objects"] += 1
            if shape.geom_type == "Polygon":
                rows.append(staged_row(shape, categories, canonical))
                stats["source_polygon_parts"] += 1
            else:
                for part in polygon_parts(shape):
                    if part.area < .22:
                        continue
                    rows.append(staged_row(part, categories, None))
                    stats["source_polygon_parts"] += 1
            if len(rows) >= 6000:
                stage.executemany(ADD_STAGE, rows)
                rows.clear()
        if rows:
            stage.executemany(ADD_STAGE, rows)
        stage.commit()
        stage.execute("CREATE INDEX spatial_order ON unique_polygon(square,digest)")
        stage.commit()
    return provenance, stats


def next_id_records(connection):
    cursor = connection.execute("""
        SELECT categories,min_e,max_e,min_n,max_n,shape_area,geometry
        FROM unique_polygon INDEXED BY spatial_order
        ORDER BY square,digest
    """)
    for i, row in enumerate(cursor, 1):
        mask, w, e, s, n, area, data = row
        yield (i, mask, data), (i, w, e, s, n), area


def pack_geometry(data):
    if len(data) < 180:
        return data
    candidate = zlib.compress(data, level=1)
    return candidate if len(candidate) + 36 < len(data) else data


def as_index(staging, destination, provenance, stats):
    polygons, boxes = [], []
    count, all_area = 0, 0.
    counts = Counter()
    raw_bytes = payload_bytes = 0
    with closing(read_raw(staging)) as stage, closing(sqlite3.connect(destination)) as final:
        final.executescript(SCHEMA)
        for polygon, bounds, area in next_id_records(stage):
            mask = polygon[1]
            while mask:
                selected = mask & (-mask)
                counts[CATEGORIES[selected.bit_length() - 1]] += 1
                mask ^= selected
            count += 1
            all_area += area
            packed = pack_geometry(polygon[2])
            raw_bytes += len(polygon[2])
            payload_bytes += len(packed)
            polygons.append((polygon[0], polygon[1], packed))
            boxes.append(bounds)
            if len(polygons) >= 8192:
                final.executemany("INSERT INTO polygon VALUES (?,?,?)", polygons)
                final.executemany("INSERT INTO polygon_bbox VALUES (?,?,?,?,?)", boxes)
                polygons.clear()
                boxes.clear()
        if polygons:
            final.executemany("INSERT INTO polygon VALUES (?,?,?)", polygons)
            final.executemany("INSERT INTO polygon_bbox VALUES (?,?,?,?,?)", boxes)
        if count == 0:
            raise ValueError("Empty land-use index")
        stats["exact_duplicate_polygon_parts"] = stats["source_polygon_parts"] - count
        result = {"polygons": count, "category_counts": dict(counts), "overlap_counted_area_km2": round(all_area / 1e6, 2),
                  "raw_geometry_bytes": raw_bytes, "packed_geometry_bytes": payload_bytes,
                  "extraction_and_deduplication": dict(stats)}
        meta = {"format": "atlas-landuse-v1", "crs": "EPSG:27700", "precision_m": PRECISION_M,
                "bbox_scale": COORD_SCALE, "categories": CATEGORIES, "attribution": ATTRIBUTION,
                "geometry": "Little-endian 2D WKB, zlib-deflated when its first byte is 0x78",
                "regions": provenance, "summary": result}
        final.executemany("INSERT INTO metadata VALUES (?,?)", (
            (k, json.dumps(val, sort_keys=True, separators=(",", ":"))) for k, val in meta.items()))
        final.commit()
        checked = final.execute("PRAGMA quick_check").fetchone()[0]
        rtree = final.execute("SELECT rtreecheck('polygon_bbox')").fetchone()[0]
        if checked != "ok" or rtree != "ok" or final.execute("SELECT count(*) FROM polygon_bbox").fetchone()[0] != count:
            raise ValueError(f"Invalid land-use index {checked} / {rtree}")
    return meta


def run(regions, root, output):
    raw = root / "raw"
    paths = [raw_path(raw, f) for f in regions]
    for f, path in zip(regions, paths, strict=True):
        if reusable(path, descriptor(f)) is None:
            raise ValueError(f"Missing or stale regional extract for {f.name}")
    root.mkdir(parents=True, exist_ok=True)
    begin = time.monotonic()
    with TemporaryDirectory(dir=root, prefix=".landuse-build-") as temporary:
        work = Path(temporary)
        db = work / FILENAME
        provenance, stats = stage_objects(paths, work / "geometry.sqlite3")
        print("Merged regional sources", len(provenance), dict(stats), flush=True)
        report = as_index(work / "geometry.sqlite3", db, provenance, stats)
        report["bytes"] = db.stat().st_size
        with db.open("rb") as file:
            report["sha256"] = hashlib.file_digest(file, "sha256").hexdigest()
        report["seconds"] = round(time.monotonic() - begin, 2)
        audit = work / "audit.json"
        audit.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
        db.replace(output)
        audit.replace(output.with_suffix(".audit.json"))
    print(output.name, json.dumps(report["summary"], sort_keys=True), report["bytes"], "bytes", report["seconds"], "s", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vector", nargs="?", type=Path, default=Path("cache/vector"))
    parser.add_argument("cache", nargs="?", type=Path, default=Path("cache/landuse"))
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--merge-only", action="store_true", help="Use matching previously extracted regional raw files")
    parser.add_argument("--region", action="append", help="Exact regional stem for a partial trial")
    opts = parser.parse_args()
    regions = inputs(opts.vector)
    output = opts.cache / FILENAME
    if opts.region:
        chosen = set(opts.region)
        regions = [f for f in regions if f.name.removesuffix(".osm.pbf") in chosen]
        if len(regions) != len(chosen):
            parser.error("Unknown region; use source names without the .osm.pbf extension")
        output = output.with_stem(output.stem + "-trial")
    if not opts.merge_only:
        survey(regions, opts.cache / "raw", opts.jobs)
    run(regions, opts.cache, output)


if __name__ == "__main__":
    main()
