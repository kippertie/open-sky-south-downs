"""Build the railway evidence index from the existing regional PBF cache."""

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
import time

import osmium
from pyproj import Transformer
import shapely as sh

from .reader import DATABASE_NAME, SCHEMA_VERSION
from .tags import AREA_PAIRS, SCAN_PAIRS, attributes, classify


BASE = Path(__file__).resolve().parent
FINGERPRINT = hashlib.sha256(b"".join((BASE / name).read_bytes() for name in
                                     ("build.py", "tags.py", "reader.py"))).hexdigest()
TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
PRECISION_M = 0.1
EXTENT = (-160000.0, -45000.0, 805000.0, 1310000.0)
RANK = {"point": 1, "line": 2, "area": 3}
ATTRIBUTION = "© OpenStreetMap contributors (ODbL). Regional extracts provided by Geofabrik."
TABLE = """
CREATE TABLE features (
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL UNIQUE,
    version INTEGER NOT NULL,
    rank INTEGER NOT NULL,
    kind TEXT NOT NULL,
    mode TEXT,
    state TEXT NOT NULL,
    heritage INTEGER NOT NULL,
    surface INTEGER NOT NULL,
    start_node INTEGER,
    end_node INTEGER,
    min_x REAL NOT NULL,
    min_y REAL NOT NULL,
    max_x REAL NOT NULL,
    max_y REAL NOT NULL,
    geometry BLOB NOT NULL,
    attributes TEXT NOT NULL
);
CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
"""
COLUMNS = ("uid", "version", "rank", "kind", "mode", "state", "heritage", "surface",
           "start_node", "end_node", "min_x", "min_y", "max_x", "max_y", "geometry", "attributes")
UPSERT = """
ON CONFLICT(uid) DO UPDATE SET """ + ", ".join(f"{key}=excluded.{key}" for key in COLUMNS[1:]) + """
WHERE (excluded.version, excluded.rank, length(excluded.geometry)) >
      (features.version, features.rank, length(features.geometry))
"""
INSERT = f"INSERT INTO features ({','.join(COLUMNS)}) VALUES ({','.join('?' * len(COLUMNS))}) {UPSERT}"


def compact(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=False, separators=(",", ":"))


def descriptor(source):
    stat = source.stat()
    return {"filename": source.name, "bytes": stat.st_size, "mtime_ns": stat.st_mtime_ns}


def read_metadata(path):
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        return {k: json.loads(v) for k, v in db.execute("SELECT key, value FROM metadata")}


def save_metadata(db, values):
    db.executemany("INSERT INTO metadata VALUES (?, ?)",
                   [(key, compact(value)) for key, value in values.items()])


def polygon_parts(geometry):
    if geometry.geom_type == "Polygon":
        yield geometry
    elif geometry.geom_type in ("MultiPolygon", "GeometryCollection"):
        for component in geometry.geoms:
            yield from polygon_parts(component)


def measured_geometry(obj, role):
    if role == "point":
        if not obj.location.valid():
            return None
        result = sh.Point(*TO_BNG.transform(obj.location.lon, obj.location.lat))
    else:
        maker = FACTORY.create_linestring if role == "line" else FACTORY.create_multipolygon
        result = sh.transform(sh.from_wkb(maker(obj)), TO_BNG.transform, interleaved=False)
    if result.is_empty or not all(map(math.isfinite, result.bounds)):
        return None
    west, south, east, north = result.bounds
    if west > EXTENT[2] or east < EXTENT[0] or south > EXTENT[3] or north < EXTENT[1]:
        return None
    if role == "area" and not result.is_valid:
        repaired = sh.make_valid(result, method="structure", keep_collapsed=False)
        result = sh.union_all(list(polygon_parts(repaired)))
    result = sh.set_precision(result, PRECISION_M)
    if result.is_empty or (role == "line" and result.length < PRECISION_M):
        return None
    if role == "area":
        if result.geom_type == "MultiPolygon" and len(result.geoms) == 1:
            result = result.geoms[0]
        # Polygon normalisation makes equivalent closed-way and relation
        # footprints comparable. Lines retain the mapped way direction.
        result = sh.normalize(result)
    return result


def region(source, raw_dir):
    started = time.monotonic()
    dest = raw_dir / (source.name.removesuffix(".osm.pbf") + ".sqlite3")
    source_data = descriptor(source)
    if dest.is_file():
        try:
            cached = read_metadata(dest)
        except (sqlite3.Error, ValueError):
            cached = {}
        if (cached.get("source") == source_data and cached.get("fingerprint") == FINGERPRINT
                and "counts" in cached):
            return dest, "reused", cached["counts"]

    temporary = dest.with_suffix(f".{os.getpid()}.partial")
    counts = Counter()
    batch = []
    processor = (osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(1))
                 .with_locations("flex_mem")
                 .with_areas(osmium.filter.TagFilter(*AREA_PAIRS))
                 .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.WAY | osmium.osm.AREA))
                 .with_filter(osmium.filter.TagFilter(*SCAN_PAIRS)))
    snapshot = processor.header.get("osmosis_replication_timestamp")
    try:
        with closing(sqlite3.connect(temporary)) as db:
            db.executescript("PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; " + TABLE)
            for obj in processor:
                role = "area" if obj.is_area() else "line" if obj.is_way() else "point"
                selected = classify(obj.tags, role, closed=role == "line" and obj.is_closed())
                if not selected:
                    continue
                try:
                    geometry = measured_geometry(obj, role)
                except (ValueError, RuntimeError, osmium.InvalidLocationError, sh.errors.GEOSException):
                    geometry = None
                if geometry is None:
                    counts["unusable_geometry"] += 1
                    continue
                if role == "area":
                    uid = ("w" if obj.from_way() else "r") + str(obj.orig_id())
                else:
                    uid = ("w" if role == "line" else "n") + str(obj.id)
                data = attributes(obj.tags, selected, role)
                surface = not (data["underground"] or data["tunnel"])
                has_endpoints = role == "line" and selected.kind == "track"
                start = obj.nodes[0].ref if has_endpoints else None
                end = obj.nodes[-1].ref if has_endpoints else None
                batch.append((uid, obj.version, RANK[role], selected.kind, selected.mode,
                              selected.state, int(selected.heritage), int(surface), start, end,
                              *geometry.bounds, sh.to_wkb(geometry, output_dimension=2, byte_order=1),
                              compact(data)))
                counts[selected.kind] += 1
                if len(batch) >= 3000:
                    db.executemany(INSERT, batch)
                    batch.clear()
            db.executemany(INSERT, batch)
            counts["retained"] = db.execute("SELECT count(*) FROM features").fetchone()[0]
            counts["seconds"] = round(time.monotonic() - started, 2)
            save_metadata(db, {"source": source_data, "snapshot": snapshot, "counts": counts,
                               "fingerprint": FINGERPRINT})
            db.commit()
        temporary.replace(dest)
    finally:
        temporary.unlink(missing_ok=True)
    return dest, "built", dict(counts)


def platform_match(candidate, candidate_data, platform, platform_data):
    """Return an overlap score for a plausibly co-level platform footprint."""
    layer = candidate_data["dimensions"].get("layer")
    platform_layer = platform_data["dimensions"].get("layer")
    if layer is not None and platform_layer is not None and layer != platform_layer:
        return 0
    if candidate.geom_type == "Point":
        # A shelter node must be inside a measured platform outline. A point
        # near an isolated platform line could describe a neighbouring bus stop.
        return 1 if platform.geom_type in ("Polygon", "MultiPolygon") and platform.covers(candidate) else 0
    if candidate.area <= 0:
        return 0
    if platform.geom_type == "LineString":
        # A mapped platform axis is less specific evidence than an outline.
        # Require an axis passing through the candidate footprint.
        overlap = platform.intersection(candidate).length
        return overlap if overlap >= 2.0 else 0
    overlap = platform.intersection(candidate).area
    if overlap < min(2.0, .5 * candidate.area) or overlap < .12 * candidate.area:
        return 0
    return overlap / candidate.area


def associate_platform_structures(db):
    """Classify generic measured roofs and shelters using platform overlap."""
    platform_rows = db.execute("""
        SELECT uid, mode, state, heritage, geometry, attributes FROM features
        WHERE kind = 'platform' AND rank >= 2 AND surface = 1
          AND state IN ('active', 'disused', 'abandoned') ORDER BY uid
    """).fetchall()
    platforms = [sh.from_wkb(record[4]) for record in platform_rows]
    details = [json.loads(record[5]) for record in platform_rows]
    tree = sh.STRtree(platforms)
    updates = []
    candidates = db.execute("""
        SELECT id, kind, state, geometry, attributes FROM features
        WHERE kind IN ('canopy_candidate', 'shelter_candidate') AND surface = 1
    """)
    for ident, kind, state, geometry, raw in candidates:
        shape = sh.from_wkb(geometry)
        data = json.loads(raw)
        ranked = []
        for i in tree.query(shape, predicate="intersects"):
            row = platform_rows[i]
            score = platform_match(shape, data, platforms[i], details[i])
            if score > 0:
                ranked.append((row[2] == state, platforms[i].geom_type != "LineString", score, row[0], i))
        if ranked:
            _, _, _, _, winner = max(ranked)
            platform_uid, mode, platform_state, heritage, _, _ = platform_rows[winner]
            data["source"] = "platform_overlap"
            data["related_platform"] = platform_uid
            updates.append((kind.removesuffix("_candidate"), mode,
                            platform_state if state == "active" else state, heritage, compact(data), ident))
    db.executemany("UPDATE features SET kind=?, mode=?, state=?, heritage=?, attributes=? WHERE id=?", updates)
    removed = db.execute("DELETE FROM features WHERE kind IN ('canopy_candidate','shelter_candidate')").rowcount
    return {"platform_associations": len(updates), "unassociated_candidates": removed}


def remove_equivalent_areas(db):
    """Coalesce an identical relation outline and standalone way."""
    return db.execute("""
        DELETE FROM features WHERE id IN (
            SELECT a.id FROM features AS a JOIN features AS b
            ON b.uid LIKE 'r%' AND a.uid LIKE 'w%' AND a.rank = 3 AND b.rank = 3
               AND a.min_x = b.min_x AND a.min_y = b.min_y AND a.max_x = b.max_x AND a.max_y = b.max_y
               AND a.kind = b.kind AND a.state = b.state AND a.mode IS b.mode AND a.heritage = b.heritage
               AND a.geometry = b.geometry AND a.attributes = b.attributes
        )
    """).rowcount


def assemble(paths, database):
    partial = database.with_suffix(f".{os.getpid()}.partial")
    sources = []
    counts = Counter()
    try:
        with closing(sqlite3.connect(partial)) as db:
            db.executescript("PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; " + TABLE)
            for path in sorted(paths):
                source = read_metadata(path)
                sources.append({"source": source["source"], "snapshot": source["snapshot"],
                                "counts": source["counts"]})
                counts["regional_rows"] += source["counts"]["retained"]
                counts["unusable_geometries"] += source["counts"].get("unusable_geometry", 0)
                db.execute("ATTACH DATABASE ? AS region", (path.resolve().as_uri() + "?mode=ro",))
                fields = ",".join(COLUMNS)
                db.execute(f"INSERT INTO features ({fields}) SELECT {fields} FROM region.features WHERE TRUE {UPSERT}")
                db.commit()
                db.execute("DETACH DATABASE region")
            counts["overlapping_osm_ids"] = counts["regional_rows"] - db.execute(
                "SELECT count(*) FROM features"
            ).fetchone()[0]
            db.execute("CREATE INDEX feature_bounds ON features (rank, min_x, min_y)")
            counts["equivalent_outlines"] = remove_equivalent_areas(db)
            counts.update(associate_platform_structures(db))
            db.executescript("""
                DROP INDEX feature_bounds;
                CREATE INDEX kind_state ON features(kind, state);
                CREATE VIRTUAL TABLE spatial_index USING rtree(id, min_x, max_x, min_y, max_y);
                INSERT INTO spatial_index SELECT id, min_x, max_x, min_y, max_y FROM features;
            """)
            db.execute(f"PRAGMA user_version={SCHEMA_VERSION}")
            by_kind = dict(db.execute("SELECT kind, count(*) FROM features GROUP BY kind"))
            by_state = dict(db.execute("SELECT state, count(*) FROM features GROUP BY state"))
            by_mode = dict(db.execute("SELECT COALESCE(mode, 'unspecified'), count(*) FROM features GROUP BY mode"))
            counts["features"] = sum(by_kind.values())
            save_metadata(db, {"attribution": ATTRIBUTION, "crs": "EPSG:27700", "precision_m": PRECISION_M,
                               "fingerprint": FINGERPRINT, "sources": sources, "counts": counts,
                               "by_kind": by_kind, "by_state": by_state, "by_mode": by_mode})
            db.commit()
            assert db.execute("PRAGMA quick_check").fetchone() == ("ok",)
            assert db.execute("SELECT rtreecheck('spatial_index')").fetchone() == ("ok",)
            db.execute("VACUUM")
        partial.replace(database)
    finally:
        partial.unlink(missing_ok=True)
    print(database, compact({"counts": counts, "by_kind": by_kind, "by_state": by_state}), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=Path(os.environ.get("XC_CACHE", "cache")))
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--region", action="append", help="Extract an named region to trial.sqlite3")
    parser.add_argument("--prune-raw", action="store_true", help="Remove intermediate regional databases after success")
    opts = parser.parse_args()
    sources = sorted((opts.cache / "vector").glob("*.osm.pbf"), key=lambda p: (-p.stat().st_size, p.name))
    if len(sources) != 49 or any(not path.is_file() or path.stat().st_size == 0 for path in sources):
        parser.error("Expected 49 nonempty cached regional OSM PBFs")
    if opts.region:
        stems = set(opts.region)
        sources = [p for p in sources if p.name.removesuffix(".osm.pbf") in stems]
        if len(sources) != len(stems):
            parser.error("One or more regional PBF stems are unknown")
    output = opts.cache.resolve() / "monuments" / "rail"
    raw = output / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    paths = []
    with ProcessPoolExecutor(max_workers=opts.jobs) as pool:
        tasks = [pool.submit(region, source, raw) for source in sources]
        for task in as_completed(tasks):
            path, state, result = task.result()
            paths.append(path)
            print(path.stem, state, result["retained"], "records", result.get("seconds", 0), "seconds", flush=True)
    assemble(paths, output / ("trial.sqlite3" if opts.region else DATABASE_NAME))
    if opts.prune_raw:
        for path in paths:
            path.unlink()


if __name__ == "__main__":
    main()
