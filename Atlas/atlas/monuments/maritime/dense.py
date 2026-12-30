"""Opt-in supplementary recreational marina occupancy in the candidate API format."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
from functools import lru_cache
import hashlib
import json
from math import ceil, floor
from pathlib import Path
import sqlite3

import shapely as sh

from . import SCALE, _bounds, _candidate, _default, candidates, connect
from .dense_plan import CANDIDATE_FIELDS, MAX_EXTRAS, DensePlanner
from .domain import Feature
from .validate import WINDOWS
from .water import Water

FILENAME = "maritime.dense.sqlite3"
AUDIT = "maritime.dense.audit.json"
APPLICATION_ID = 1330858853
VERSION = 1
DOMAIN = (-145000., -45000., 805000., 1310000.)
SCHEMA = """
PRAGMA application_id=1330858853;
PRAGMA user_version=1;
PRAGMA temp_store=MEMORY;
CREATE TABLE metadata(key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE candidate(
    id INTEGER PRIMARY KEY,
    uid TEXT UNIQUE NOT NULL,
    feature_id INTEGER NOT NULL,
    context_id INTEGER NOT NULL,
    water_source_id INTEGER NOT NULL,
    method TEXT NOT NULL,
    craft_class TEXT NOT NULL,
    mooring_class TEXT NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    heading_rad REAL NOT NULL,
    heading_evidence TEXT NOT NULL,
    length_m REAL NOT NULL,
    beam_m REAL NOT NULL,
    water_kind TEXT NOT NULL,
    water_clearance_m REAL NOT NULL,
    foreshore_clearance_m REAL,
    confidence REAL NOT NULL,
    priority INTEGER NOT NULL,
    geometry BLOB NOT NULL
);
CREATE VIRTUAL TABLE candidate_bbox USING rtree_i32(id,min_e,max_e,min_n,max_n);
CREATE TABLE approach(
    candidate_id INTEGER PRIMARY KEY REFERENCES candidate(id),
    geometry BLOB NOT NULL
);
CREATE TABLE operational_approach(
    operational_id INTEGER PRIMARY KEY,
    geometry BLOB NOT NULL
);
CREATE INDEX candidate_context ON candidate(context_id);
"""


@lru_cache(maxsize=8)
def _hash(path, size, mtime_ns, inode):
    with path.open("rb") as file:
        return hashlib.file_digest(file, "sha256").hexdigest()


def base_hash(path):
    target = Path(path).resolve(strict=True)
    stat = target.stat()
    return _hash(target, stat.st_size, stat.st_mtime_ns, stat.st_ino)


def dense_path(path=None):
    return Path(path) if path is not None else _default().with_name(FILENAME)


def open_dense(path=None, *, base_path=None):
    file = dense_path(path).resolve(strict=True)
    db = sqlite3.connect(file.as_uri() + "?mode=ro&immutable=1", uri=True)
    db.row_factory = sqlite3.Row
    try:
        application = db.execute("PRAGMA application_id").fetchone()[0]
        version = db.execute("PRAGMA user_version").fetchone()[0]
        if (application, version) != (APPLICATION_ID, VERSION):
            raise ValueError(f"Unexpected supplementary marina catalogue format: {file}")
        expected = json.loads(db.execute("SELECT value FROM metadata WHERE key='base_sha256'").fetchone()[0])
        original = _default() if base_path is None else Path(base_path)
        if base_hash(original) != expected:
            raise ValueError("Supplementary marina references differ from the current operational catalogue")
    except BaseException:
        db.close()
        raise
    return db


def extras(bounds=DOMAIN, *, path=None, base_path=None, minimum_priority=1):
    """Yield extra-boat dictionaries matching maritime.candidates() exactly.

    All IDs and UIDs are disjoint from the operational candidates in the
    recorded snapshot. Bounds are west, south, east and north in BNG metres.
    """
    bbox, keys = _bounds(bounds)
    if minimum_priority not in (1, 2, 3, 4):
        raise ValueError("Expected minimum priority from 1 through 4")
    query = """
        SELECT c.* FROM candidate_bbox AS b CROSS JOIN candidate AS c ON c.id=b.id
        WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=? AND c.priority>=?
        ORDER BY c.priority DESC,c.id
    """
    with closing(open_dense(path, base_path=base_path)) as db:
        for row in db.execute(query, (*keys, minimum_priority)):
            record = _candidate(row)
            if bbox.intersects(record["geometry"]):
                yield record


def load_base(db):
    rows = db.execute("SELECT * FROM feature ORDER BY id").fetchall()
    result = [
        Feature(
            uid=r["uid"], source=str(r["source_id"]), geometry=sh.from_wkb(r["geometry"]),
            kind=r["kind"], geometry_role=r["geometry_role"], status=r["status"],
            mooring_class=r["mooring_class"], craft_class=r["craft_class"], surface=r["surface"],
            material=r["material"], floating=bool(r["floating"]) if r["floating"] is not None else None,
            mapped_length_m=r["mapped_length_m"], mapped_width_m=r["mapped_width_m"],
            vessel_limit_m=r["vessel_limit_m"], easting=r["easting"], northing=r["northing"],
            axis_rad=r["axis_rad"], geometry_length_m=r["geometry_length_m"],
            geometry_width_m=r["geometry_width_m"], water_kind=r["water_kind"],
            wet_fraction=r["wet_fraction"], foreshore_fraction=r["foreshore_fraction"],
            near_water_m=r["near_water_m"], legacy_scene=r["legacy_scene"],
            priority=r["priority"], id=r["id"],
        ) for r in rows
    ]
    by_id = {f.id: f for f in result}
    for r, f in zip(rows, result, strict=True):
        f.context = by_id.get(r["context_id"])
        f.alias = by_id.get(r["alias_of"])
    return result


def to_wkb(shape):
    return sh.to_wkb(shape, output_dimension=2, byte_order=1)


def create(base, vector, target, audit_path, cap, window_names):
    digest = base_hash(base)
    windows = tuple(sh.box(*WINDOWS[name]) for name in window_names)
    with closing(connect(base)) as db:
        feature_data = load_base(db)
        primary = list(candidates(db, DOMAIN))
        max_id = db.execute("SELECT coalesce(max(id),0) FROM candidate").fetchone()[0]
        sources = dict(db.execute("SELECT identifier,id FROM source WHERE family='Ordnance Survey OpenMap Local'"))
    planner = DensePlanner(feature_data, primary, Water(vector))
    boats = planner.plan(cap, windows)
    report = {
        "base_sha256": digest, "base_candidate_count": len(primary), "base_max_id": max_id,
        "supplementary_count": len(boats), "national_limit": cap, "windows_restricted_to": list(window_names),
        "methods": dict(Counter(q.slot.method for q in boats)),
        "craft": dict(Counter(q.request.craft for q in boats)),
        "water_class": dict(Counter(q.support.kind for q in boats)),
        "screening": dict(planner.stats), "sites": planner.site_audit,
    }
    report["views"] = {}
    for label, bounds in WINDOWS.items():
        extent = sh.box(*bounds)
        local = [q for q in boats if extent.intersects(q.request.hull)]
        report["views"][label] = {
            "base": sum(extent.intersects(q["geometry"]) for q in primary),
            "extra": len(local), "methods": dict(Counter(q.slot.method for q in local)),
        }

    with closing(sqlite3.connect(target)) as output:
        output.executescript(SCHEMA)
        output.executemany("INSERT INTO operational_approach VALUES (?,?)",
                           ((ident, to_wkb(route)) for ident, route in sorted(planner.prior_access.items())))
        for ident, boat in enumerate(boats, max_id + 1):
            data = boat.row(ident, sources)
            output.execute(f"INSERT INTO candidate VALUES ({','.join('?' for _ in CANDIDATE_FIELDS)})",
                           (*data[:-1], to_wkb(data[-1])))
            output.execute("INSERT INTO approach VALUES (?,?)", (ident, to_wkb(boat.approach)))
            w, s, e, n = data[-1].bounds
            output.execute("INSERT INTO candidate_bbox VALUES (?,?,?,?,?)",
                           (ident, floor(w * SCALE), ceil(e * SCALE), floor(s * SCALE), ceil(n * SCALE)))
        metadata = {
            "base_sha256": digest, "base_max_id": max_id, "format": "atlas-maritime-dense-v1",
            "geometry": "BNG EPSG:27700. Heading radians anticlockwise from grid east.",
            "base_candidate_count": len(primary), "supplementary_count": len(boats),
            "windows_restricted_to": list(window_names),
            "source_credit": "© OpenStreetMap contributors; Contains OS data © Crown copyright and database right 2026.",
        }
        output.executemany("INSERT INTO metadata VALUES (?,?)",
                           ((k, json.dumps(v, sort_keys=True)) for k, v in metadata.items()))
        output.commit()
    if base_hash(base) != digest:
        raise RuntimeError("The operational catalogue changed while supplementary positions were evaluated")
    audit_path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return report


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--base", type=Path, default=_default())
    cli.add_argument("--vector", type=Path, required=True)
    cli.add_argument("--out", type=Path, default=dense_path())
    cli.add_argument("--cap", type=int, default=MAX_EXTRAS)
    cli.add_argument("--window", action="append", choices=WINDOWS, default=[])
    args = cli.parse_args()
    if not 1 <= args.cap <= MAX_EXTRAS:
        cli.error(f"--cap must be between 1 and {MAX_EXTRAS}")
    out = args.out.resolve()
    base = args.base.resolve(strict=True)
    if base == out:
        cli.error("Use a separate output for supplementary marina occupancy")
    temp = out.with_name(out.name + ".partial")
    audit = out.with_suffix(".audit.json")
    temp_audit = audit.with_suffix(".json.partial")
    try:
        report = create(base, args.vector, temp, temp_audit, args.cap, args.window)
        temp.replace(out)
        temp_audit.replace(audit)
        print(json.dumps({k: v for k, v in report.items() if k not in {"sites"}}, indent=2, sort_keys=True))
    finally:
        temp.unlink(missing_ok=True)
        temp_audit.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
