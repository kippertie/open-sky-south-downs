"""Read surveyed OSM building colours and rooftop solar annotations in BNG."""

from __future__ import annotations

from contextlib import closing
import json
import math
import os
from pathlib import Path
import sqlite3

import shapely as sh

APPLICATION_ID = 1380929363
VERSION = 1
FILENAME = "annotations.sqlite3"
HOME_SCOPES = ("home", "residential_context")
SCOPES = (*HOME_SCOPES, "civic_commercial", "airport_industrial", "auxiliary", "unclassified")
DEFAULT_CACHE = Path(__file__).resolve().parents[3] / "cache"
QUERY = """
    SELECT f.* FROM feature_bbox b CROSS JOIN feature f ON f.id=b.id
    WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=?
"""


def db_path(path=None):
    if path is not None:
        return Path(path).expanduser()
    return Path(os.environ.get("XC_CACHE", DEFAULT_CACHE)) / "roofs" / "annotations" / FILENAME


def connect(path=None):
    target = db_path(path).resolve(strict=True)
    connection = sqlite3.connect(target.as_uri() + "?mode=ro&immutable=1", uri=True)
    connection.row_factory = sqlite3.Row
    version = connection.execute("PRAGMA application_id").fetchone()[0], connection.execute(
        "PRAGMA user_version").fetchone()[0]
    if version != (APPLICATION_ID, VERSION):
        connection.close()
        raise ValueError(f"Unsupported roof annotation catalogue {target}")
    return connection


def read(xmin, ymin, xmax, ymax, *, scopes=HOME_SCOPES, kinds=("colour", "solar"), path=None):
    """Return intersecting BNG observations as dictionaries with Shapely geometry.

    By default return mapped dwellings and plausible residential context. Pass
    scopes=None for all evidence, or restrict it to ('home',) for explicit
    dwellings only. Coordinates specify west, south, east and north in metres.
    """
    west, south, east, north = map(float, (xmin, ymin, xmax, ymax))
    if not all(map(math.isfinite, (west, south, east, north))) or not west < east or not south < north:
        raise ValueError("Expected a nonempty finite rectangle in BNG metres")
    filters, parameters = "", [east, west, north, south]
    for column, choices in (("scope", scopes), ("feature_type", kinds)):
        if choices is not None:
            choices = tuple(choices)
            if not choices:
                return []
            filters += f" AND f.{column} IN ({','.join('?' for _ in choices)})"
            parameters.extend(choices)
    target = sh.box(west, south, east, north)
    with closing(connect(path)) as db:
        found = []
        for row in db.execute(QUERY + filters + " ORDER BY f.id", parameters):
            geometry = sh.from_wkb(row["geometry"])
            if geometry.intersects(target):
                result = dict(row)
                result["geometry"] = geometry
                result["annotations"] = json.loads(row["annotations"])
                found.append(result)
    return found


def coverage(path=None):
    """Return unique observation counts by source extract and evidence class."""
    sql = """
        SELECT * FROM region_coverage
        ORDER BY region,feature_type,scope,role,evidence
    """
    with closing(connect(path)) as db:
        return [dict(row) for row in db.execute(sql)]


def provenance(path=None):
    """Return catalogue metadata and input extract descriptors."""
    with closing(connect(path)) as db:
        details = {row["key"]: json.loads(row["value"]) for row in db.execute("SELECT * FROM metadata")}
        details["sources"] = [dict(row) for row in db.execute("SELECT * FROM source ORDER BY region")]
        for row in details["sources"]:
            row["raw_counts"] = json.loads(row["raw_counts"])
        return details
