"""Deduplicate the regional commercial frontage surveys and publish a spatial index."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
import os
from pathlib import Path
import sqlite3
import tempfile

import shapely as sh

from ...monuments.greens.build import grid_bearing
from . import APPLICATION_ID, FILENAME, VERSION
from .extract import compact, descriptor

STAGE = """
PRAGMA temp_store=MEMORY;
CREATE TABLE survey(
    uid TEXT PRIMARY KEY, version INTEGER, region TEXT, kind TEXT, subtype TEXT,
    role TEXT, attributes TEXT, geometry BLOB
) WITHOUT ROWID;
"""
UNION = """
INSERT INTO survey VALUES (?,?,?,?,?,?,?,?)
ON CONFLICT(uid) DO UPDATE SET version=excluded.version, region=excluded.region,
    kind=excluded.kind, subtype=excluded.subtype, role=excluded.role,
    attributes=excluded.attributes, geometry=excluded.geometry
WHERE (excluded.version, length(excluded.geometry)) > (survey.version, length(survey.geometry))
"""
EXACT_DUPLICATES = """
WITH ranked AS (
    SELECT uid, row_number() OVER (PARTITION BY subtype, geometry ORDER BY
        CASE role WHEN 'footprint' THEN 0 WHEN 'site' THEN 1 ELSE 2 END,
        version DESC, region, uid) AS occurrence
    FROM survey
)
DELETE FROM survey WHERE uid IN (SELECT uid FROM ranked WHERE occurrence > 1);
"""
SCHEMA = f"""
PRAGMA application_id={APPLICATION_ID};
PRAGMA user_version={VERSION};
PRAGMA temp_store=MEMORY;
PRAGMA foreign_keys=ON;
CREATE TABLE source(
    region TEXT PRIMARY KEY, filename TEXT NOT NULL, snapshot TEXT,
    source_bytes INTEGER NOT NULL, extractor_sha256 TEXT NOT NULL, raw_counts TEXT NOT NULL
) WITHOUT ROWID;
CREATE TABLE front(
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, source_region TEXT NOT NULL REFERENCES source,
    kind TEXT NOT NULL, subtype TEXT NOT NULL,
    role TEXT NOT NULL CHECK(role IN ('point', 'footprint', 'site')),
    anchor_e REAL NOT NULL, anchor_n REAL NOT NULL,
    attributes TEXT NOT NULL, geometry BLOB NOT NULL
);
CREATE VIRTUAL TABLE front_bbox USING rtree(id, min_e, max_e, min_n, max_n);
CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
"""
ENTRANCE_KEYS = {"entrance_e", "entrance_n", "entrance_true_deg"}


def load(cache, out, stage, final):
    sources = sorted((cache / "vector").glob("*.osm.pbf"))
    if len(sources) != 49:
        raise ValueError(f"Expected 49 regional PBFs, found {len(sources)}")
    count = 0
    for source in sources:
        region = source.name.split(".")[0]
        path = out / "raw" / f"{region}.sqlite3"
        with closing(sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            info = {key: json.loads(value) for key, value in db.execute("SELECT * FROM metadata")}
            stamp = info["descriptor"]
            if stamp != descriptor(source):
                raise ValueError(f"Refresh the raw survey for {region} before compiling")
            final.execute("INSERT INTO source VALUES (?,?,?,?,?,?)", (
                region, source.name, info["snapshot"], stamp["bytes"], stamp["extractor_sha256"],
                compact(info["counts"]),
            ))
            count += info["counts"]["raw_features"]
            stage.executemany(UNION, (
                (uid, version, region, kind, subtype, role, attrs, shape)
                for uid, version, kind, subtype, role, attrs, shape in db.execute("SELECT * FROM raw")
            ))
    stage.commit()
    return count


def paired_records(stage, counts):
    """Pair a same-specific-type point and area if each has a single match."""
    areas = [(uid, subtype, role, sh.from_wkb(blob)) for uid, subtype, role, blob in stage.execute(
        "SELECT uid, subtype, role, geometry FROM survey WHERE role!='point' ORDER BY uid"
    )]
    tree = sh.STRtree([row[3] for row in areas])
    by_area = Counter()
    points = {}
    for uid, subtype, blob in stage.execute("SELECT uid, subtype, geometry FROM survey WHERE role='point'"):
        point = sh.from_wkb(blob)
        matches = [areas[i] for i in tree.query(point, predicate="covered_by") if areas[i][1] == subtype]
        for area in matches:
            by_area[area[0]] += 1
        if len(matches) == 1:
            points[uid] = (matches[0][0], matches[0][2], point)
        elif matches:
            counts["points_with_multiple_areas"] += 1

    omitted = set()
    featured = {}
    for uid, (area_uid, role, point) in points.items():
        if by_area[area_uid] != 1:
            counts["points_sharing_area"] += 1
        elif role == "site":
            omitted.add(area_uid)
            counts["sites_represented_by_point"] += 1
        else:
            omitted.add(uid)
            featured[area_uid] = (uid, point)
            counts["points_represented_by_footprint"] += 1
    return omitted, featured


def record_fields(row, stage, featured, geometry):
    attr = json.loads(row["attributes"])
    anchor = geometry.representative_point()
    if row["uid"] in featured:
        point_uid, anchor = featured[row["uid"]]
        attributes, = stage.execute("SELECT attributes FROM survey WHERE uid=?", (point_uid,)).fetchone()
        point_attributes = json.loads(attributes)
        keep_door = not ENTRANCE_KEYS.intersection(attr)
        for key, value in point_attributes.items():
            if key not in ENTRANCE_KEYS or keep_door:
                attr.setdefault(key, value)
    if "entrance_true_deg" in attr:
        origin = ((attr["entrance_e"], attr["entrance_n"])
                  if "entrance_e" in attr else (anchor.x, anchor.y))
        attr["entrance_grid_deg"] = grid_bearing(origin, attr["entrance_true_deg"])
    return anchor, compact(attr)


def publish(out, cache):
    target = out / FILENAME
    counts = Counter()
    with tempfile.TemporaryDirectory(dir=out, prefix=".build-") as workspace:
        partial = Path(workspace) / FILENAME
        staged = Path(workspace) / "stage.sqlite3"
        with closing(sqlite3.connect(staged)) as stage, closing(sqlite3.connect(partial)) as final:
            stage.executescript(STAGE)
            final.executescript(SCHEMA)
            stage.row_factory = sqlite3.Row
            counts["raw_records"] = load(cache, out, stage, final)
            distinct, = stage.execute("SELECT count(*) FROM survey").fetchone()
            counts["same_osm_object"] = counts["raw_records"] - distinct
            stage.executescript(EXACT_DUPLICATES)
            remaining, = stage.execute("SELECT count(*) FROM survey").fetchone()
            counts["same_type_geometry"] = distinct - remaining
            omitted, featured = paired_records(stage, counts)
            records, bounds = [], []
            for row in stage.execute("SELECT * FROM survey ORDER BY uid"):
                uid = row["uid"]
                if uid in omitted:
                    continue
                shape = sh.from_wkb(row["geometry"])
                anchor, attributes = record_fields(row, stage, featured, shape)
                counts["published_records"] += 1
                id_ = counts["published_records"]
                records.append((id_, uid, row["region"], row["kind"], row["subtype"], row["role"],
                                anchor.x, anchor.y, attributes, row["geometry"]))
                w, s, e, n = shape.bounds
                bounds.append((id_, w, e, s, n))
                if len(records) >= 4000:
                    final.executemany("INSERT INTO front VALUES (?,?,?,?,?,?,?,?,?,?)", records)
                    final.executemany("INSERT INTO front_bbox VALUES (?,?,?,?,?)", bounds)
                    records.clear()
                    bounds.clear()
            final.executemany("INSERT INTO front VALUES (?,?,?,?,?,?,?,?,?,?)", records)
            final.executemany("INSERT INTO front_bbox VALUES (?,?,?,?,?)", bounds)
            final.executemany("INSERT INTO metadata VALUES (?,?)", (
                ("crs", compact("EPSG:27700")),
                ("licence", compact("© OpenStreetMap contributors, ODbL 1.0")),
                ("counts", compact(counts)),
            ))
            final.commit()
        os.replace(partial, target)
    print(target, compact(counts), flush=True)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--cache", required=True, type=Path)
    cli.add_argument("--out", required=True, type=Path)
    args = cli.parse_args()
    publish(args.out.resolve(), args.cache)


if __name__ == "__main__":
    main()
