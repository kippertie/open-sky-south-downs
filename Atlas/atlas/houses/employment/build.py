"""Compile local OSM and OS non-domestic evidence into a compact BNG index."""
from __future__ import annotations

import argparse
import json
import math
import sqlite3
from collections import Counter
from pathlib import Path
from zipfile import ZipFile

import shapely as sh
from pyogrio import read_info
from pyogrio.raw import read

SCHEMA = """
PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; PRAGMA temp_store=MEMORY;
CREATE TABLE feature(id INTEGER PRIMARY KEY, category TEXT NOT NULL, evidence TEXT NOT NULL,
 reason TEXT NOT NULL, geometry BLOB NOT NULL, min_e REAL NOT NULL, min_n REAL NOT NULL,
 max_e REAL NOT NULL, max_n REAL NOT NULL);
CREATE VIRTUAL TABLE bounds USING rtree(id,min_e,max_e,min_n,max_n);
CREATE TABLE metadata(key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;
"""

OS_EDUCATION = {
    "Primary Education": ("school", "education_site"),
    "Non State Primary Education": ("school", "education_site"),
    "Secondary Education": ("school", "education_site"),
    "Non State Secondary Education": ("school", "education_site"),
    "Special Needs Education": ("school", "education_site"),
    "Further Education": ("college", "education_site"),
    "Higher or University Education": ("university", "education_site"),
}
OS_HEALTH = {
    "Hospital": ("hospital", "health_site"),
    "Medical Care Accommodation": ("care_home", "care_site"),
    "Hospice": ("healthcare", "health_site"),
}


def compact(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"))


def os_sources(vector):
    """Yield extracted files plus missing layers read in place from local zips."""
    vector = Path(vector)
    layers = (
        ("_FunctionalSite.shp", "SITETHEME", "CLASSIFICA", {**OS_EDUCATION, **OS_HEALTH}),
        ("_ImportantBuilding.shp", "BUILDGTHEM", "CLASSIFICA", {**OS_EDUCATION, **OS_HEALTH}),
    )
    found = []
    present = {suffix: set() for suffix, *_ in layers}
    for suffix, *_ in layers:
        for path in sorted(vector.glob("*" + suffix)):
            present[suffix].add(path.stem.split("_", 1)[0])
            found.append((path, path.stem.split("_", 1)[0], suffix))
    for archive in sorted(vector.glob("opmplc_essh_*.zip")):
        with ZipFile(archive) as zipped:
            for member in sorted(zipped.namelist()):
                suffix = next((s for s, *_ in layers if member.endswith(s)), None)
                if suffix is None:
                    continue
                tile = Path(member).name.split("_", 1)[0]
                if tile in present[suffix]:
                    continue
                # GDAL's /vsizip reader uses the shapefile sidecars directly in
                # the archive, avoiding writes or extraction into shared cache/vector.
                path = f"/vsizip/{archive.resolve()}/{member}"
                found.append((path, tile, suffix))
                present[suffix].add(tile)
    for path, tile, suffix in sorted(found, key=lambda item: (item[1], item[2])):
        descriptor = next(layer for layer in layers if layer[0] == suffix)
        yield path, tile, descriptor


def os_features(vector, counters):
    tile_counts = counters.setdefault("os_tile_counts", {})
    tile_inputs = counters.setdefault("os_tile_input_features", {})
    for path, tile, (suffix, theme_col, class_col, mapping) in os_sources(vector):
        info = read_info(path)
        if info["crs"] != "EPSG:27700":
            raise ValueError(f"Unexpected CRS {info['crs']} in {path}")
        layer = "functional_site" if suffix == "_FunctionalSite.shp" else "important_building"
        tile_inputs[f"{tile}:{layer}"] = int(info["features"])
        result = read(path, columns=[theme_col, class_col])
        geometries, values = result[2], result[3]
        for wkb, theme, classification in zip(geometries, *values):
            if theme not in ("Education", "Medical Care"):
                continue
            picked = None
            # OS classification lists can contain combined entries; retain each
            # relevant category once, with generic evidence and no source IDs.
            for label, (category, reason) in mapping.items():
                if label in classification.split(","):
                    picked = category, ("os_functional_site" if "FunctionalSite" in suffix else "os_important_building"), reason
                    break
            if picked is None:
                continue
            tile_counts[f"{tile}:{layer}"] = tile_counts.get(f"{tile}:{layer}", 0) + 1
            geom = sh.from_wkb(wkb, on_invalid="ignore")
            if geom is None or geom.is_empty or not all(math.isfinite(v) for v in geom.bounds):
                counters["bad_os_geometry"] += 1
                continue
            yield tile, layer, picked, geom


def build(raw, vector, dest):
    dest = Path(dest)
    dest.parent.mkdir(parents=True, exist_ok=True)
    partial = dest.with_suffix(".partial")
    partial.unlink(missing_ok=True)
    db = sqlite3.connect(partial)
    db.executescript(SCHEMA)
    counts = Counter()
    seen_osm = set()
    # Reconcile OSM object versions over regional overlaps, then exact geometry
    # duplicates by semantic label. The published table intentionally has no IDs.
    stage = sqlite3.connect(":memory:")
    stage.execute("CREATE TABLE s(uid TEXT PRIMARY KEY,version INTEGER,category TEXT,evidence TEXT,reason TEXT,geom BLOB) WITHOUT ROWID")
    paths = sorted(Path(raw).glob("*.sqlite3"))
    if len(paths) != 49:
        raise ValueError(f"Expected 49 extracted OSM shards, found {len(paths)}")
    for path in paths:
        src = sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)
        stage.executemany("INSERT INTO s VALUES (?,?,?,?,?,?) ON CONFLICT(uid) DO UPDATE SET version=excluded.version,category=excluded.category,evidence=excluded.evidence,reason=excluded.reason,geom=excluded.geom WHERE excluded.version>s.version", src.execute("SELECT * FROM f"))
        src.close()
    osm_count = stage.execute("SELECT count(*) FROM s").fetchone()[0]
    counts["osm_unique_objects"] = osm_count
    emitted = set()

    def add(category, evidence, reason, geom):
        if evidence == "building_type":
            reason = f"{category}_building"
        elif evidence == "business_point" and reason == "explicit_site":
            # A mapped school, hospital, or civic facility node remains a point,
            # but its explicit facility tag is stronger than a generic business pin.
            evidence = "explicit_site"
        if geom.is_empty or not all(math.isfinite(v) for v in geom.bounds):
            counts["bad_geometry"] += 1
            return
        try:
            if not geom.is_valid:
                geom = sh.make_valid(geom, method="structure", keep_collapsed=False)
                if geom.geom_type == "GeometryCollection":
                    polygonal = [part for part in sh.get_parts(geom)
                                 if part.geom_type in ("Polygon", "MultiPolygon")]
                    geom = sh.union_all(polygonal) if polygonal else sh.GeometryCollection()
            geom = sh.normalize(sh.set_precision(geom, .1))
        except sh.errors.GEOSException:
            counts["bad_geometry_repair"] += 1
            return
        bounds = geom.bounds
        if geom.is_empty or len(bounds) != 4 or not all(math.isfinite(v) for v in bounds):
            counts["bad_geometry_after_precision"] += 1
            return
        key = (category, evidence, reason, sh.to_wkb(geom, byte_order=1))
        if key in emitted:
            counts["exact_duplicates"] += 1
            return
        emitted.add(key)
        min_e, min_n, max_e, max_n = bounds
        cursor = db.execute("INSERT INTO feature(category,evidence,reason,geometry,min_e,min_n,max_e,max_n) VALUES (?,?,?,?,?,?,?,?)", (*key[:3], key[3], min_e, min_n, max_e, max_n))
        db.execute("INSERT INTO bounds VALUES (?,?,?,?,?)", (cursor.lastrowid, min_e, max_e, min_n, max_n))
        counts["published"] += 1
        counts[f"category:{category}"] += 1
        counts[f"evidence:{evidence}"] += 1
        counts[f"reason:{reason}"] += 1

    for category, evidence, reason, blob in stage.execute("SELECT category,evidence,reason,geom FROM s ORDER BY uid"):
        add(category, evidence, reason, sh.from_wkb(blob))
    for _tile, _layer, (category, evidence, reason), geom in os_features(vector, counts):
        add(category, evidence, reason, geom)
    stage.close()
    db.execute("CREATE INDEX feature_category ON feature(category,evidence,reason)")
    metadata = {
        "crs": "EPSG:27700",
        "counts": dict(counts),
        "sources": "49 cached local Geofabrik OSM PBF extracts and OS OpenMap Local FunctionalSite and ImportantBuilding layers from extracted files plus missing local opmplc_essh_*.zip members",
        "attribution": "OSM: © OpenStreetMap contributors, ODbL 1.0. OS: Contains OS data © Crown copyright and database right 2026.",
        "os_licence": "Open Government Licence v3.0",
        "schema": "category, evidence, reason, geometry; no source identifiers, names, addresses or raw tags",
    }
    db.executemany("INSERT INTO metadata VALUES (?,?)", ((k, compact(v)) for k, v in metadata.items()))
    db.commit()
    db.close()
    partial.replace(dest)
    return dict(counts)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--raw", type=Path, default=Path("cache/roofs/employment/raw"))
    ap.add_argument("--vector", type=Path, default=Path("cache/vector"))
    ap.add_argument("--out", type=Path, default=Path("cache/roofs/employment/employment.sqlite3"))
    args = ap.parse_args()
    print(json.dumps(build(args.raw, args.vector, args.out), sort_keys=True))


if __name__ == "__main__":
    main()
