"""Compile a read-only BNG building annotation catalogue and evidence audit."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
from itertools import groupby
import json
import math
import os
from pathlib import Path
import sqlite3
from time import monotonic

import numpy as np
import shapely as sh

from ... import landuse
from . import FILENAME, HOME_SCOPES
from .attest import enrich
from .extract import descriptor, json_value
from .hosts import BLOCK, CODE_SCOPE, ORIGIN, match, roof_files, roof_outlines

RAW_COLS = "uid, version, region, role, attributes, geometry, tile_e, tile_n"
RAW_INSERT = f"""
    INSERT INTO dedup ({RAW_COLS}) VALUES (?,?,?,?,?,?,?,?)
    ON CONFLICT(uid) DO UPDATE SET
        version=excluded.version, region=excluded.region, role=excluded.role,
        attributes=excluded.attributes, geometry=excluded.geometry,
        tile_e=excluded.tile_e, tile_n=excluded.tile_n
    WHERE excluded.version>dedup.version OR (
        excluded.version=dedup.version AND length(excluded.geometry)>length(dedup.geometry)
    )
"""
INSERT_COLS = """
    uid, feature_type, scope, region, role, evidence, host_uid, host_region, roof_cover,
    easting, northing, area_m2, length_m, width_m, axis_deg, annotations, geometry
"""
INSERT = f"INSERT INTO feature ({INSERT_COLS}) VALUES ({','.join('?' for _ in range(17))})"
ZONE_TAGS = ("airfield", "military", "industrial", "power", "retail", "commercial", "residential")
HISTORIC_TOWN = frozenset((
    "abbey", "castle", "ruined_castle", "stately_home", "cathedral", "church", "chapel", "worship",
    "town_hall", "stadium", "grandstand", "mosque", "synagogue", "temple", "minster",
    "religious_tower", "observation_tower", "tower", "tower_house", "monument", "minsters",
    "historic_building", "clock_tower", "lighthouse", "windmill", "watermill", "fort", "gurdwara",
))
INDUSTRIAL_TOWN = frozenset(("industrial", "silo", "storage_tank", "water_tower",
                            "cooling_tower", "communications_tower", "chimney", "gasometer"))


def raw_inputs(out, cache):
    sources = sorted((cache / "vector").glob("*.osm.pbf"))
    raw = out / "raw"
    result = [(s.name.split(".")[0], raw / f"{s.name.split('.')[0]}.sqlite3") for s in sources]
    if len(result) != 49 or any(not path.is_file() for _, path in result):
        raise FileNotFoundError(f"Expected 49 completed survey extracts in {raw}")
    return result


def stage(inputs, cache, dedup, final):
    dedup.executescript("""
        PRAGMA temp_store=MEMORY;
        PRAGMA cache_size=-32768;
        CREATE TABLE dedup(
            uid TEXT PRIMARY KEY, version INTEGER, region TEXT, role TEXT,
            attributes TEXT, geometry BLOB, tile_e INTEGER, tile_n INTEGER
        ) WITHOUT ROWID;
    """)
    raw_total = 0
    for region, path in inputs:
        with closing(sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            meta = {k: json.loads(v) for k, v in db.execute("SELECT key,value FROM metadata")}
            index = meta["descriptor"]
            if index != descriptor(cache / "vector" / index["file"]):
                raise ValueError(f"Survey input {region} needs to be refreshed before compilation")
            final.execute("INSERT INTO source VALUES (?,?,?,?,?,?)", (
                region, index["file"], meta["replication_timestamp"], index["bytes"],
                index["extractor_sha256"], json_value(meta["counters"]),
            ))
            rows = db.execute("SELECT * FROM raw ORDER BY uid")
            while batch := rows.fetchmany(4000):
                geometries = sh.from_wkb([r[4] for r in batch])
                points = sh.get_coordinates(sh.centroid(geometries))
                tiles = np.floor((points - ORIGIN) / BLOCK).astype(np.int64) * BLOCK + ORIGIN
                dedup.executemany(RAW_INSERT, (
                    (uid, version, region, role, attributes, blob, int(tile_row[0]), int(tile_row[1]))
                    for (uid, version, role, attributes, blob), tile_row in zip(batch, tiles, strict=True)
                ))
                raw_total += len(batch)
    dedup.execute("CREATE INDEX tile_order ON dedup(tile_e,tile_n,uid)")
    dedup.commit()
    return raw_total


def models(cache):
    """Scope existing authored city footprints and distinctive town model targets."""
    result = {}
    city = cache / "monuments" / "city" / "audit.json"
    if city.is_file():
        catalogue = json.loads(city.read_text())
        result.update((row["uid"], "civic_commercial") for row in catalogue["elements"])
    towns = cache / "towns" / "towns.sqlite3"
    if towns.is_file():
        choices = sorted(HISTORIC_TOWN | INDUSTRIAL_TOWN)
        with closing(sqlite3.connect(towns.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            found = db.execute(
                "SELECT uid,kind FROM feature WHERE geometry_role='footprint' "
                f"AND kind IN ({','.join('?' for _ in choices)})", choices,
            )
            for uid, kind in found:
                result.setdefault(uid, "airport_industrial" if kind in INDUSTRIAL_TOWN else "civic_commercial")
    return result


def land_flags(path, x, y, points):
    flags = np.zeros(len(points), dtype=np.uint8)
    if not len(points):
        return flags
    surfaces = landuse._read(path, x - 200, y - 200, x + BLOCK + 200, y + BLOCK + 200)
    for i, kind in enumerate(ZONE_TAGS):
        if kind in surfaces:
            matches = sh.STRtree(surfaces[kind]).query(points, predicate="within")
            flags[matches[0]] |= 1 << i
    return flags


def plan_scope(base, base_basis, host_uid, context, landmark, building_area, own_anchored):
    if host_uid in landmark:
        return landmark[host_uid], "model_catalogue"
    if context & 3:
        return "airport_industrial", "mapped_airfield_or_military"
    if base != "unclassified":
        return base, base_basis
    if context & 12:
        return "airport_industrial", "mapped_industrial_or_power_land"
    if context & 48:
        return "civic_commercial", "mapped_commercial_land"
    if own_anchored and context & 64 and 18 <= building_area <= 600:
        return "residential_context", "mapped_residential_land"
    return "unclassified", None


def measuring(geometry):
    if geometry.geom_type not in {"Polygon", "MultiPolygon"}:
        return (None, None, None, None)
    area = round(geometry.area, 2)
    if geometry.geom_type == "MultiPolygon":
        if len(geometry.geoms) != 1:
            return (area, None, None, None)
        geometry = geometry.geoms[0]
    corners = np.asarray(geometry.minimum_rotated_rectangle.exterior.coords)[:4]
    sides = np.roll(corners, -1, axis=0) - corners
    sizes = np.hypot(sides[:, 0], sides[:, 1])
    longest = int(np.argmax(sizes))
    length, width = float(sizes[longest]), float(sizes.min())
    axis = None
    if width > 0 and length / width >= 1.18:
        dx, dy = sides[longest]
        axis = round(math.degrees(math.atan2(dy, dx)) % 180, 2) % 180
    return area, round(length, 2), round(width, 2), axis


def output_rows(batch, x, y, roof_paths, zones, landmark, counts):
    # The tile groups work only; the catalogue spatial index uses complete source bounds.
    blobs = [row[5] for row in batch]
    geometries = sh.from_wkb(blobs)
    centroid = sh.get_coordinates(sh.centroid(geometries))
    metadata = [json.loads(row[4]) for row in batch]
    need_host = [
        i for i, (row, meta) in enumerate(zip(batch, metadata, strict=True))
        if (row[3] == "point" and (meta["building"] or "solar" in meta))
        or meta["part"]
        or (meta.get("solar", {}).get("direct") and not meta["building"]
            and meta["solar"].get("mount") not in {"non_roof", "conflict"})
    ]
    roof_hosts = {}
    if need_host and roof_paths:
        roofs, records = roof_outlines(roof_paths)
        exclusions = [batch[i][0] if metadata[i]["part"] else None for i in need_host]
        options = match(geometries[need_host], exclusions, roofs, records)
        roof_hosts = {need_host[i]: fit for i, fit in options.items()}
    # Containment uses a point within each polygon, including concave footprints.
    contexts = land_flags(zones, x, y, sh.point_on_surface(geometries))
    for i, (row, g, meta, context, center) in enumerate(zip(
            batch, geometries, metadata, contexts, centroid, strict=True)):
        uid, _, region, shape, _, blob, _, _ = row
        solar = meta.get("solar")
        own_building = meta["building"] and shape == "area" and not meta["part"]
        host = roof_hosts.get(i)
        host_uid = uid if own_building else host[0] if host else None
        host_region = region if own_building else host[2] if host else None
        roof_fraction = min(1., host[4]) if host and not own_building else None
        base = meta["scope"]
        basis = "feature_tags"
        if host and base == "unclassified":
            base = CODE_SCOPE.get(host[1], "unclassified")
            basis = "host_outline_class"
        area = g.area if own_building else host[3] if host else 0.
        scope, basis = plan_scope(base, basis, host_uid or uid, int(context), landmark, area, bool(host_uid))
        point = float(center[0]), float(center[1])
        details = {"scope_basis": basis} if basis else {}
        if "materials" in meta:
            details["materials"] = meta["materials"]
        if "colours" in meta:
            role = "building_marker" if shape == "point" else "building_part" if meta["part"] else "building"
            yield (
                uid, "colour", scope, region, role, "mapped_building", host_uid, host_region,
                roof_fraction, *point, *measuring(g), json_value({**details, "colours": meta["colours"]}), blob,
            ), g.bounds
        if not solar:
            continue
        mount = solar["mount"]
        if mount in {"non_roof", "conflict"}:
            counts["solar_excluded_nonroof_or_conflicting_mount"] += 1
            continue
        if solar.get("facility") and mount != "roof" and not solar["presence"]:
            counts["solar_excluded_facility_without_roof_tag"] += 1
            continue
        attached = (solar["presence"] or
                    (solar["direct"] and mount == "roof" and (meta["building"] or solar.get("facility"))))
        if attached:
            role = "roof_presence"
            evidence = "mapped_building_presence" if meta["building"] else "mapped_rooftop"
        elif mount == "roof":
            role = "array_marker" if shape == "point" else "array_outline"
            evidence = "mapped_rooftop"
        elif host and solar["direct"] and not meta["building"] and not context & 8:
            role = "array_marker" if shape == "point" else "array_outline"
            if shape == "area" and g.area > .94 * host[3]:
                counts["solar_excluded_roof_sized_unlabelled_outline"] += 1
                continue
            evidence = "roof_geometry_match"
        else:
            counts["solar_excluded_no_rooftop_support"] += 1
            continue
        dimensions = measuring(g) if role == "array_outline" else (None,) * 4
        if solar["technology"]:
            details["solar_technology"] = solar["technology"]
        yield (
            uid, "solar", scope, region, role, evidence, host_uid, host_region, roof_fraction,
            *point, *dimensions, json_value(details), blob,
        ), g.bounds


def build(cache, out, work_path, destination, workers):
    cache, out = cache.resolve(strict=True), out.resolve(strict=True)
    inputs = raw_inputs(out, cache)
    roof_index = roof_files(cache / "roofs" / "osm")
    zone_path = cache / "landuse" / landuse.FILENAME
    if len(roof_index) < 100 or not zone_path.is_file():
        raise FileNotFoundError("The roof-outline and land-use caches are required")
    landmark = models(cache)
    with closing(sqlite3.connect(work_path)) as spool, closing(sqlite3.connect(destination)) as db:
        db.executescript(Path(__file__).with_name("schema.sql").read_text())
        totals = Counter()
        totals["raw_records_with_overlap"] = stage(inputs, cache, spool, db)
        totals["unique_raw_records"] = spool.execute("SELECT count(*) FROM dedup").fetchone()[0]
        db.commit()
        cursor = spool.execute(f"SELECT {RAW_COLS} FROM dedup ORDER BY tile_e,tile_n,uid")
        index = 0
        start = monotonic()
        groups = groupby(cursor, key=lambda row: row[-2:])
        for tile_number, ((x, y), group) in enumerate(groups, 1):
            pending = list(output_rows(list(group), x, y, roof_index.get((x, y), ()),
                                       zone_path, landmark, totals))
            db.executemany(INSERT, (row for row, _ in pending))
            bbox = []
            for row, (min_e, min_n, max_e, max_n) in pending:
                index += 1
                bbox.append((index, min_e, max_e, min_n, max_n))
                totals["observations_" + row[1]] += 1
            db.executemany("INSERT INTO feature_bbox VALUES (?,?,?,?,?)", bbox)
            if tile_number % 100 == 0:
                db.commit()
                print(f"{tile_number} tiles, {index} observations, {monotonic() - start:.0f}s", flush=True)
        print(f"Geometry matched for {index} observations. Checking host use and material tags.", flush=True)
        totals.update(enrich(cache, db, workers))
        totals.update({f"scope_{key}": count for key, count in db.execute(
            "SELECT scope,count(*) FROM feature GROUP BY scope"
        )})
        db.executescript("""
            INSERT INTO region_coverage
            SELECT region,feature_type,scope,role,evidence,count(*),count(DISTINCT host_uid)
            FROM feature GROUP BY region,feature_type,scope,role,evidence;
            CREATE INDEX feature_host ON feature(host_uid) WHERE host_uid IS NOT NULL;
        """)
        db.executemany("INSERT INTO metadata VALUES (?,?)", [
            ("crs", json_value("EPSG:27700")),
            ("precision_m", json_value(.1)),
            ("primary_source", json_value("© OpenStreetMap contributors, ODbL 1.0. Geofabrik regional PBF extracts.")),
            ("licence_url", json_value("https://www.openstreetmap.org/copyright")),
            ("region_basis", json_value("Deduplicated source extracts, with deterministic overlap selection, not administrative counts.")),
            ("axis", json_value("Degrees anticlockwise from grid east modulo 180. Minimum rotated rectangle long axis.")),
            ("default_scopes", json_value(HOME_SCOPES)),
            ("counts", json_value(totals)),
        ])
        db.commit()
        print(json_value(totals), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--jobs", default=2, type=int, choices=(1, 2))
    opt = parser.parse_args()
    destination = opt.out / FILENAME
    token = f".{os.getpid()}.partial"
    temporary = opt.out / (FILENAME + token)
    work = opt.out / ("compile-stage" + token)
    try:
        build(opt.cache, opt.out, work, temporary, opt.jobs)
        temporary.replace(destination)
    finally:
        work.unlink(missing_ok=True)
        temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
