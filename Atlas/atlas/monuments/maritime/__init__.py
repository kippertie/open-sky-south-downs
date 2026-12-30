"""Read observed maritime features and illustrative craft placements in BNG."""

from __future__ import annotations

import json
import math
import os
from pathlib import Path
import sqlite3

import shapely as sh


APPLICATION_ID = 1330858843
VERSION = 1
FILENAME = "maritime.sqlite3"
SCALE = 10
__all__ = ("connect", "features", "candidates", "get_feature", "source")


def _default():
    cache = Path(os.environ.get("XC_CACHE", Path(__file__).resolve().parents[3] / "cache"))
    return cache / "monuments" / "maritime" / FILENAME


def connect(path=None):
    """Open an immutable SQLite snapshot with ordinary column access."""
    file = (_default() if path is None else Path(path)).resolve(strict=True)
    db = sqlite3.connect(file.as_uri() + "?mode=ro&immutable=1", uri=True)
    db.row_factory = sqlite3.Row
    version = db.execute("PRAGMA user_version").fetchone()[0]
    app = db.execute("PRAGMA application_id").fetchone()[0]
    if (app, version) != (APPLICATION_ID, VERSION):
        db.close()
        raise ValueError(f"Unexpected maritime catalogue format at {file}")
    db.execute("PRAGMA query_only=ON")
    return db


def _feature(row):
    if row is None:
        return None
    data = dict(row)
    data["geometry"] = sh.from_wkb(data["geometry"])
    if data["floating"] is not None:
        data["floating"] = bool(data["floating"])
    return data


def _candidate(row):
    data = dict(row)
    data["geometry"] = sh.from_wkb(data["geometry"])
    return data


def get_feature(db, identifier):
    """Resolve an observed OSM UID or an integer catalogue reference."""
    if isinstance(identifier, int):
        query = "SELECT * FROM feature WHERE id=?"
    else:
        query = "SELECT * FROM feature WHERE uid=?"
    return _feature(db.execute(query, (identifier,)).fetchone())


def source(db, source_id):
    """Resolve the licence and source snapshot used by a record."""
    row = db.execute("SELECT * FROM source WHERE id=?", (source_id,)).fetchone()
    if row is None:
        return None
    data = dict(row)
    data["provenance"] = json.loads(data["provenance"])
    return data


def _bounds(bbox):
    x0, y0, x1, y1 = map(float, bbox)
    if not all(math.isfinite(v) for v in (x0, y0, x1, y1)) or not (x0 < x1 and y0 < y1):
        raise ValueError("Expected a finite BNG rectangle in west, south, east, north order")
    keys = (math.ceil(x1 * SCALE), math.floor(x0 * SCALE), math.ceil(y1 * SCALE), math.floor(y0 * SCALE))
    if any(abs(v) > 2**31 - 1 for v in keys):
        raise ValueError("Maritime bounds exceed the supported coordinate range")
    return sh.box(x0, y0, x1, y1), keys


def features(db, bounds, *, kinds=None, include_aliases=False, include_guards=False):
    """Yield mapped, uncut feature geometry intersecting the BNG window."""
    region, keys = _bounds(bounds)
    query = """
        SELECT p.* FROM feature_bbox b CROSS JOIN feature p ON p.id=b.id
        WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=?
    """
    if not include_aliases:
        query += " AND p.alias_of IS NULL"
    if not include_guards:
        query += " AND p.kind!='waterway_guard'"
    if kinds is not None:
        kinds = tuple(kinds)
        if not kinds:
            return
        query += " AND p.kind IN (" + ",".join("?" for _ in kinds) + ")"
        keys += kinds
    for row in db.execute(query + " ORDER BY p.priority DESC,p.id", keys):
        item = _feature(row)
        if region.intersects(item["geometry"]):
            yield item


def candidates(db, bounds, *, minimum_priority=1):
    """Yield water-screened *illustrative* boat positions and their footprints."""
    region, keys = _bounds(bounds)
    if minimum_priority not in (1, 2, 3, 4):
        raise ValueError("Expected minimum priority from 1 through 4")
    query = """
        SELECT p.* FROM candidate_bbox b CROSS JOIN candidate p ON p.id=b.id
        WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=? AND p.priority>=?
        ORDER BY p.priority DESC,p.id
    """
    for row in db.execute(query, (*keys, minimum_priority)):
        item = _candidate(row)
        if region.intersects(item["geometry"]):
            yield item
