"""Sample local LiDAR over gliding-field roofs and runway axes."""

import argparse
from collections import defaultdict
from contextlib import ExitStack
import hashlib
import json
import math
from pathlib import Path
import sqlite3
import time
from types import SimpleNamespace
import zlib

import numpy as np
import shapely as sh

from club_catalogue import connect
from collect_clubs import TOWN_CODE  # Adds the shared topography helpers to the import path.
from crossing_profiles import HeightIndex, Terrain50, sources
from survey import (ea_pairs, measure, national_ceh, national_scotland, national_wales, open_pair,
                    pair_metadata, sparse_blocks)


SCHEMA = """
PRAGMA application_id=1330858841;
PRAGMA user_version=1;
PRAGMA foreign_keys=ON;
CREATE TABLE metadata (key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE layer (
    id INTEGER PRIMARY KEY,family TEXT NOT NULL,role TEXT NOT NULL,source_file TEXT NOT NULL,
    cell_m REAL NOT NULL,provenance TEXT NOT NULL,attribution TEXT NOT NULL
);
CREATE TABLE roof (
    uid TEXT PRIMARY KEY, source INTEGER NOT NULL REFERENCES layer(id), use_role TEXT NOT NULL,
    cell_m REAL NOT NULL, measured_cells INTEGER NOT NULL, core_cells INTEGER NOT NULL,
    covered_fraction REAL NOT NULL, terrain_m REAL NOT NULL, ground_span_m REAL NOT NULL,
    p25_m REAL NOT NULL, median_m REAL NOT NULL, p90_m REAL NOT NULL, p95_m REAL NOT NULL,
    raw_max_m REAL NOT NULL, supported_top_m REAL, max_e REAL NOT NULL, max_n REAL NOT NULL,
    confidence REAL NOT NULL, quality TEXT NOT NULL, transect TEXT
) WITHOUT ROWID;
CREATE TABLE roof_field (
    uid TEXT PRIMARY KEY REFERENCES roof(uid), west REAL NOT NULL, north REAL NOT NULL,
    cell_m REAL NOT NULL, rows INTEGER NOT NULL, cols INTEGER NOT NULL, z_dm_u16le_zlib BLOB NOT NULL
) WITHOUT ROWID;
CREATE TABLE runway_ground (
    uid TEXT NOT NULL, idx INTEGER NOT NULL, station_m REAL NOT NULL, east REAL NOT NULL,
    north REAL NOT NULL, ground_m REAL, source INTEGER REFERENCES layer(id), evidence TEXT NOT NULL,
    PRIMARY KEY(uid,idx)
) WITHOUT ROWID;
"""

ROOF_ROLES = ("hangar", "clubhouse", "terminal", "control_tower", "candidate_hangar",
              "candidate_clubhouse", "roof_part", "site_building")
COMPACT_ROLES = frozenset(ROOF_ROLES[:-1])


def file_hash(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def height_pairs(args):
    layers = []
    for root in args.ea:
        layers.extend(ea_pairs(root))
    if args.ceh:
        layers.extend(national_ceh(args.ceh))
    if args.wales:
        layers.extend(national_wales(args.wales))
    if args.scotland:
        layers.extend(national_scotland(args.scotland))
    return layers


def unique_roofs(db):
    query = db.execute("""
        SELECT f.uid,f.geom,f.family,f.role,f.tags,f.dimension_evidence,f.part_angle_rad,
               f.major_m,f.minor_m,group_concat(DISTINCT l.role) AS assigned
        FROM feature f JOIN location_feature l ON l.feature_id=f.id
        WHERE f.geometry_role='footprint' AND f.area_m2 BETWEEN 9 AND 40000
        GROUP BY f.id ORDER BY f.uid
    """)
    for row in query:
        roles = set(row["assigned"].split(","))
        use = next((kind for kind in ROOF_ROLES if kind in roles), row["role"])
        yield SimpleNamespace(
            uid=row["uid"], kind=use, footprint=sh.from_wkb(row["geom"]), footprint_uid=row["uid"],
            footprint_source=row["family"].lower(), mapped_dimensions=json.loads(row["dimension_evidence"]),
            theta=row["part_angle_rad"], length=row["major_m"], width=row["minor_m"],
            role=use, tags=json.loads(row["tags"])
        )


def roof_transect(obj, patch):
    if patch is None or obj.theta is None or not obj.length or not obj.width:
        return None
    _, west, north, cell, rows, columns, raw = patch
    if cell > 2 or obj.width < 7.0 or obj.length < 12.0:
        return None
    grid = np.frombuffer(zlib.decompress(raw), dtype="<u2").reshape(rows, columns)
    east, nov = np.meshgrid(west + cell * (np.arange(columns) + .5),
                            north - cell * (np.arange(rows) + .5))
    centre = obj.footprint.centroid
    cs, sn = math.cos(obj.theta), math.sin(obj.theta)
    dx, dy = east - centre.x, nov - centre.y
    along = cs * dx + sn * dy
    across = (-sn * dx + cs * dy) / obj.width
    used = (grid != 65535) & (np.abs(along) < .36 * obj.length)
    edges = np.array([-.50, -.37, -.24, -.11, .11, .24, .37, .50])
    bins = []
    for low, high in zip(edges[:-1], edges[1:]):
        valid = used & (across >= low) & (across < high)
        n = valid.sum()
        if n >= 3:
            bins.append({"from_width_fraction": float(low), "to_width_fraction": float(high),
                         "median_m": round(float(np.median(grid[valid])) * .1, 2),
                         "samples": int(n)})
    if len(bins) < 4:
        return None
    vals = {b["from_width_fraction"]: b["median_m"] for b in bins}
    left, right, ridge = (vals.get(x) for x in (-.37, .24, -.11))
    hint = None
    if left is not None and right is not None and ridge is not None:
        if ridge - max(left, right) >= .8 and abs(left - right) <= 1.1:
            hint = "central ridge or curved crest indicated by surveyed cross-section"
        elif max(left, right, ridge) - min(left, right, ridge) <= .48:
            hint = "even cross-section within survey spread"
    return {"bins": bins, "derived_hint": hint, "footprint_axis": obj.theta}


def candidate_pairs(pairs, objects):
    ranges = [sh.box(*pair.bounds) for pair in pairs]
    spatial = sh.STRtree(ranges)
    sparse = {}
    for i, pair in enumerate(pairs):
        if pair.family == "UKCEH 1 m LiDAR":
            sparse[i] = [m for p in (pair.ground, pair.surface) if (m := sparse_blocks(p)) is not None]
    jobs = defaultdict(list)
    for f in objects:
        extent = sh.box(*f.footprint.bounds)
        for i in spatial.query(extent, predicate="intersects"):
            if any(not m.intersects(extent.bounds) for m in sparse.get(i, ())):
                continue
            if ranges[i].covers(extent) or ranges[i].intersection(extent).area >= .48 * extent.area:
                jobs[int(i)].append(f)
    return jobs


def roofs(out, pairs, objects, start_source):
    jobs = candidate_pairs(pairs, objects)
    selected = {}
    measured = set()
    for i in sorted(jobs, key=lambda j: (pairs[j].cell, j)):
        p = pairs[i]
        remains = [obj for obj in jobs[i] if obj.uid not in measured]
        if not remains:
            continue
        with ExitStack() as stack:
            ground, surface = open_pair(p, stack)
            for obj in remains:
                patch = obj.role in COMPACT_ROLES and p.cell <= 2
                result = measure(obj, ground, surface, patch, p.scale)
                if not result:
                    continue
                stats, _, surface_field = result
                covered = stats[5]
                enough = stats[3] >= 6 and stats[4] >= 3
                solid = stats[9] >= 1.75
                score = (covered >= .90, enough, solid, p.cell <= 2., stats[-2], -p.cell)
                old = selected.get(obj.uid)
                if old is None or score > old[0]:
                    selected[obj.uid] = (score, i, obj, stats, surface_field)
                if covered >= .90 and enough and solid:
                    measured.add(obj.uid)
    for i in sorted({i for _, i, *_ in selected.values()}):
        p = pairs[i]
        out.execute("INSERT INTO layer VALUES (?,?,?,?,?,?,?)", (
            start_source + i, p.family, "paired_roof", p.ground.name + " / " + p.surface.name,
            p.cell, json.dumps(pair_metadata(p), ensure_ascii=False, sort_keys=True), p.credit
        ))
    field_n = 0
    for uid in sorted(selected):
        _, i, obj, source, field = selected[uid]
        _, _, _, n, core, coverage, ground, spread, low, mid, p90, p95, peak, supported, pe, pn, confidence, quality = source
        profile = roof_transect(obj, field)
        out.execute("INSERT INTO roof VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)", (
            uid, start_source+i, obj.role, pairs[i].cell, n, core, coverage, ground, spread, low,
            mid, p90, p95, peak, supported, pe, pn, confidence, quality,
            json.dumps(profile, ensure_ascii=False) if profile else None
        ))
        if field:
            out.execute("INSERT INTO roof_field VALUES (?,?,?,?,?,?,?)", field)
            field_n += 1
    return len(selected), field_n


def runway_profiles(db, out, index):
    n = 0
    for row in db.execute("""
        SELECT DISTINCT f.uid,f.geom FROM runway_axis r JOIN feature f ON f.id=r.centreline_id ORDER BY f.uid
    """):
        uid, data = row["uid"], row["geom"]
        shape = sh.from_wkb(data)
        if shape.geom_type != "LineString" or shape.length < 25:
            continue
        length = shape.length
        station = np.linspace(0., length, int(math.ceil(length / 20.)) + 1)
        points = sh.get_coordinates(sh.line_interpolate_point(shape, station))
        height, source = index.select("ground", points)
        out.executemany("INSERT INTO runway_ground VALUES (?,?,?,?,?,?,?,?)", (
            (uid, i, round(float(s), 2), round(float(p[0]), 3), round(float(p[1]), 3),
             round(float(z), 2) if np.isfinite(z) else None,
             int(j) if j >= 0 else None,
             "terrain raster" if j >= 0 and j < len(index.layers) else "coarse Terrain 50" if j >= 0 else "missing")
            for i, (s, p, z, j) in enumerate(zip(station, points, height, source))
        ))
        n += len(station)
    return n


def run(args):
    start = time.monotonic()
    pairs = height_pairs(args)
    terrain_sources = sources(args)
    far = Terrain50(args.terrain50) if args.terrain50 else None
    index = HeightIndex(terrain_sources, far)
    temp = args.output.with_suffix(args.output.suffix + ".part")
    if temp.exists():
        temp.unlink()
    try:
        with connect(args.clubs) as club, sqlite3.connect(temp) as output:
            output.executescript(SCHEMA)
            output.executemany("INSERT INTO metadata VALUES (?,?)", (
                ("club_catalogue_sha256", file_hash(args.clubs)), ("datum", "British National Grid, EPSG:27700"),
                ("elevation", "Ordnance Datum metres, roof heights relative to mapped footprint ground"),
                ("field", "Little-endian unsigned 16-bit decimetres north-first, zlib, no data 65535"),
            ))
            output.executemany("INSERT INTO layer VALUES (?,?,?,?,?,?,?)", (
                (s.ident, s.family, s.role, s.path.name, s.cell,
                 json.dumps(s.provenance, ensure_ascii=False), s.credit) for s in terrain_sources
            ))
            if far:
                output.execute("INSERT INTO layer VALUES (?,?,?,?,?,?,?)", (
                    len(terrain_sources), "OS Terrain 50", "ground", far.path.name, 50.,
                    json.dumps({"bytes": far.path.stat().st_size}),
                    "Contains OS data © Crown copyright and database right 2026. Open Government Licence v3.0."
                ))
            objects = list(unique_roofs(club))
            print(len(objects), "eligible mapped roofs", len(pairs), "paired local rasters", flush=True)
            measured, fields = roofs(output, pairs, objects, len(terrain_sources)+1)
            runway_n = runway_profiles(club, output, index)
            output.execute("""
                DELETE FROM layer WHERE id NOT IN
                    (SELECT source FROM roof UNION SELECT source FROM runway_ground WHERE source IS NOT NULL)
            """)
            output.commit()
            output.execute("VACUUM")
            if output.execute("PRAGMA quick_check").fetchone()[0] != "ok" or output.execute("PRAGMA foreign_key_check").fetchone():
                raise RuntimeError("Invalid club elevation evidence")
    finally:
        index.close()
    temp.replace(args.output)
    print(measured, "roofs measured;", fields, "height fields;", runway_n, "ground stations;",
          round(time.monotonic() - start, 1), "seconds", flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("clubs", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--ea", type=Path, nargs="*", default=[])
    p.add_argument("--ceh", type=Path)
    p.add_argument("--wales", type=Path)
    p.add_argument("--scotland", type=Path)
    p.add_argument("--terrain50", type=Path)
    run(p.parse_args())


if __name__ == "__main__":
    main()
