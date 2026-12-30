"""Compile and publish the civic-scene evidence catalogue."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
import math
import os
from pathlib import Path
import sqlite3

import numpy as np
from pyproj import Geod, Transformer
import shapely as sh

from . import FILENAME, KINDS
from .extract import compact, descriptor

TO_WGS = Transformer.from_crs(27700, 4326, always_xy=True)
TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
GEOD = Geod(ellps="WGS84")
STAGE = """
PRAGMA temp_store=MEMORY;
CREATE TABLE survey(
    uid TEXT PRIMARY KEY, version INTEGER, rank INTEGER, region TEXT,
    kind TEXT, role TEXT, attributes TEXT, geometry BLOB
) WITHOUT ROWID;
"""
UNION = """
INSERT INTO survey VALUES (?,?,?,?,?,?,?,?)
ON CONFLICT(uid) DO UPDATE SET
    version=excluded.version, rank=excluded.rank, region=excluded.region,
    kind=excluded.kind, role=excluded.role,
    attributes=excluded.attributes, geometry=excluded.geometry
WHERE (excluded.version, excluded.rank, length(excluded.geometry))>
      (survey.version, survey.rank, length(survey.geometry))
"""
PEER_KINDS = frozenset((
    "village_green", "public_square", "churchyard", "cemetery", "lychgate", "market_cross",
    "wayside_cross", "war_memorial", "monument", "clock_tower", "bandstand", "telephone_kiosk",
    "public_well", "stocks", "wayside_shrine",
))


def load(cache, out, stage, final):
    sources = sorted((cache / "vector").glob("*.osm.pbf"))
    if len(sources) != 49:
        raise ValueError(f"Expected 49 PBF files, found {len(sources)}")
    stage.executescript(STAGE)
    count = 0
    for source in sources:
        region = source.name.split(".")[0]
        path = out / "raw" / f"{region}.sqlite3"
        with closing(sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            recorded = {k: json.loads(v) for k, v in db.execute("SELECT key,value FROM metadata")}
            source_info = recorded["descriptor"]
            if source_info != descriptor(source):
                raise ValueError(f"Refresh the raw district file for {region} before compiling")
            final.execute("INSERT INTO source VALUES (?,?,?,?,?,?)", (
                region, source.name, recorded["snapshot"], source_info["bytes"],
                source_info["extractor_sha256"], compact(recorded["counts"]),
            ))
            count += recorded["counts"]["raw_features"]
            stage.executemany(UNION, (
                (uid, version, rank, region, selection, role, attrs, shape)
                for uid, version, rank, selection, role, attrs, shape in db.execute("SELECT * FROM raw")
            ))
    stage.commit()
    return count


def measure(geometry, role):
    if role == "point":
        return (None,) * 5
    if role == "line":
        coords = np.asarray(geometry.coords)
        vector = coords[-1] - coords[0]
        direct = np.linalg.norm(vector)
        axis = math.degrees(math.atan2(vector[1], vector[0])) % 180 if direct >= .95 * geometry.length else None
        return None, round(geometry.length, 2), None, None if axis is None else round(axis, 2) % 180, None
    area = geometry.area
    if geometry.geom_type == "MultiPolygon":
        return round(area, 2), None, None, None, "multipart"
    rect = geometry.minimum_rotated_rectangle
    corners = np.asarray(rect.exterior.coords)[:4]
    vectors = np.roll(corners, -1, axis=0) - corners
    sizes = np.hypot(vectors[:, 0], vectors[:, 1])
    major = int(np.argmax(sizes))
    width, length = float(sizes.min()), float(sizes[major])
    axis = None
    if width > 0 and length / width >= 1.14:
        x, y = vectors[major]
        axis = round(math.degrees(math.atan2(y, x)) % 180, 2) % 180
    rectangularity = area / rect.area
    circularity = 4. * math.pi * area / (geometry.length ** 2)
    if circularity >= .84 and length < 1.24 * width:
        form = "roundish"
    elif rectangularity >= .88:
        form = "rectilinear"
    else:
        form = "irregular"
    return round(area, 2), round(length, 2), round(width, 2), axis, form


def town_models(cache, observed):
    path = cache / "towns" / "towns.sqlite3"
    if not path.is_file():
        raise FileNotFoundError(f"Expected the existing Atlas towns catalogue at {path}")
    with closing(sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        cursor = db.execute("SELECT uid,kind,geometry_role FROM feature")
        return {uid: (kind, role) for uid, kind, role in cursor if uid in observed}


def contained_peer(point_ids, area_ids, geometries, rows):
    if not len(point_ids) or not len(area_ids):
        return {}
    pairs = sh.STRtree(geometries[area_ids]).query(geometries[point_ids], predicate="covered_by")
    counts = np.bincount(pairs[0], minlength=len(point_ids))
    return {
        int(point_ids[left]): rows[area_ids[right]][0]
        for left, right in zip(*pairs, strict=True)
        if counts[left] == 1
    }


def peers(rows, geometries):
    selected = np.asarray([row[4] for row in rows], dtype=object)
    role = np.asarray([row[5] for row in rows], dtype=object)
    result = {}
    for item in sorted(PEER_KINDS):
        points = np.flatnonzero((selected == item) & (role == "point"))
        areas = np.flatnonzero((selected == item) & (role == "area"))
        result.update({i: (uid, "same_kind_contains")
                       for i, uid in contained_peer(points, areas, geometries, rows).items()})
    points = np.array([
        i for i in np.flatnonzero((selected == "public_square") & (role == "point")) if i not in result
    ], dtype=int)
    areas = np.flatnonzero((selected == "pedestrian_area") & (role == "area"))
    result.update({i: (uid, "square_in_pedestrian_area")
                   for i, uid in contained_peer(points, areas, geometries, rows).items()})
    return result


def remove_burial_monuments(rows, counts):
    """An unspecialised monument inside a burial ground can be an individual grave."""
    grounds = [row[7] for row in rows if row[4] in {"cemetery", "churchyard"} and row[5] == "area"]
    potential = [i for i, row in enumerate(rows) if row[4] == "monument"]
    if not grounds or not potential:
        return rows
    boundaries = sh.from_wkb(grounds)
    anchors = sh.point_on_surface(sh.from_wkb([rows[i][7] for i in potential]))
    pairs = sh.STRtree(boundaries).query(anchors, predicate="covered_by")
    suppressed = {potential[i] for i in pairs[0]}
    counts["unclassified_monuments_in_burial_grounds_excluded"] = len(suppressed)
    return [row for i, row in enumerate(rows) if i not in suppressed]


def grid_bearing(anchor, angle):
    lon, lat = TO_WGS.transform(*anchor)
    destination_lon, destination_lat, _ = GEOD.fwd(lon, lat, angle, 20.)
    e, n = TO_BNG.transform(destination_lon, destination_lat)
    return round(math.degrees(math.atan2(e - anchor[0], n - anchor[1])) % 360, 2) % 360


def fill(final, cache, rows, counters):
    geoms = sh.from_wkb([row[7] for row in rows])
    coords = sh.get_coordinates(sh.centroid(geoms))
    anchors = sh.get_coordinates(sh.point_on_surface(geoms))
    matches = peers(rows, geoms)
    towns = town_models(cache, {row[0] for row in rows})
    output, rtree = [], []
    for i, (row, g, center, anchor) in enumerate(zip(rows, geoms, coords, anchors, strict=True), 1):
        uid, _, _, region, selected, role, attributes, blob = row
        shape = measure(g, role)
        town = towns.get(uid, (None, None))
        peer = matches.get(i - 1, (None, None))
        info = json.loads(attributes)
        if "direction_true_deg" in info:
            info["direction_grid_deg"] = grid_bearing(anchor, info["direction_true_deg"])
            attributes = compact(info)
        output.append((i, uid, region, selected, role, *map(float, center), *map(float, anchor),
                       *shape, *town, *peer, attributes, blob))
        a, b, c, d = g.bounds
        rtree.append((i, a, c, b, d))
        counters["kind/" + selected] += 1
        counters["role/" + role] += 1
        if town[0]:
            counters["town_exact_uid_overlap"] += 1
        if peer[1]:
            counters["area_peer/" + peer[1]] += 1
        for attribute in info:
            counters["attribute/" + attribute] += 1
    final.executemany(f"INSERT INTO feature VALUES ({','.join('?' for _ in range(20))})", output)
    final.executemany("INSERT INTO feature_bbox VALUES (?,?,?,?,?)", rtree)


def build(cache, out, stage_path, temp):
    with closing(sqlite3.connect(stage_path)) as stage, closing(sqlite3.connect(temp)) as db:
        db.executescript(Path(__file__).with_name("schema.sql").read_text())
        totals = Counter()
        totals["raw_rows_before_regional_deduplication"] = load(cache, out, stage, db)
        rows = stage.execute("SELECT * FROM survey ORDER BY uid").fetchall()
        totals["deduplicated_features_before_burial_screen"] = len(rows)
        rows = remove_burial_monuments(rows, totals)
        totals["deduplicated_features"] = len(rows)
        fill(db, cache, rows, totals)
        db.executescript("""
            INSERT INTO region_coverage
            SELECT region,kind,role,count(*),count(town_kind),count(area_peer_uid),
                   sum(CASE WHEN json_type(attributes,'$.landuse_classes_expected')='array' THEN 1 ELSE 0 END)
            FROM feature GROUP BY region,kind,role;
        """)
        db.executemany("INSERT INTO metadata VALUES (?,?)", (
            ("crs", compact("EPSG:27700")),
            ("precision_m", compact(.1)),
            ("kinds", compact(KINDS)),
            ("axis_convention", compact("Measured long axis is degrees anticlockwise from grid east modulo 180.")),
            ("direction_convention", compact("Tagged direction is a bearing clockwise from true north, with a derived BNG grid bearing.")),
            ("region_basis", compact("Source extract after OSM object-ID deduplication, independent of administrative boundaries.")),
            ("source_credit", compact("© OpenStreetMap contributors, ODbL 1.0. Geofabrik regional PBFs.")),
            ("licence_url", compact("https://www.openstreetmap.org/copyright")),
            ("counts", compact(totals)),
        ))
        db.commit()
        print(compact(totals), flush=True)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--cache", required=True, type=Path)
    cli.add_argument("--out", required=True, type=Path)
    args = cli.parse_args()
    out = args.out.resolve(strict=True)
    token = f".{os.getpid()}.partial"
    target = out / FILENAME
    temp = out / (FILENAME + token)
    spool = out / ("build-stage" + token)
    try:
        build(args.cache.resolve(strict=True), out, spool, temp)
        temp.replace(target)
    finally:
        temp.unlink(missing_ok=True)
        spool.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
