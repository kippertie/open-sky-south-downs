"""Read mapped occupied commercial fronts in British National Grid metres."""

from __future__ import annotations

from contextlib import closing
import json
import math
import os
from pathlib import Path
import sqlite3

import shapely as sh

from .tags import KINDS

DEFAULT_CACHE = Path(__file__).resolve().parents[3] / "cache"
FILENAME = "shopfronts.sqlite3"
APPLICATION_ID = 0x58435346  # XCSF
VERSION = 1
QUERY = """
    SELECT f.kind, f.role, f.anchor_e, f.anchor_n, f.attributes, f.geometry
    FROM front_bbox AS b CROSS JOIN front AS f ON f.id=b.id
    WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=?
"""


def connect(path=None):
    if path is None:
        path = Path(os.environ.get("XC_CACHE", DEFAULT_CACHE)) / "roofs" / "shopindex" / FILENAME
    target = Path(path).expanduser().resolve(strict=True)
    db = sqlite3.connect(target.as_uri() + "?mode=ro&immutable=1", uri=True)
    db.row_factory = sqlite3.Row
    application = db.execute("PRAGMA application_id").fetchone()[0]
    version = db.execute("PRAGMA user_version").fetchone()[0]
    if (application, version) != (APPLICATION_ID, VERSION):
        db.close()
        raise ValueError(f"Unsupported Atlas shopfront catalogue {target}")
    return db


def read(west, south, east, north, kinds=None, *, path=None):
    """Return intersecting fronts with uncut Shapely geometries and surveyed attributes."""
    west, south, east, north = map(float, (west, south, east, north))
    if not all(map(math.isfinite, (west, south, east, north))) or west >= east or south >= north:
        raise ValueError("Expected a nonempty finite BNG rectangle")
    clause = ""
    args = [east, west, north, south]
    if isinstance(kinds, str):
        kinds = (kinds,)
    if kinds is not None:
        kinds = tuple(dict.fromkeys(kinds))
        if not kinds:
            return []
        if set(kinds).difference(KINDS):
            raise ValueError("Unknown commercial frontage kind")
        clause = f" AND f.kind IN ({','.join('?' for _ in kinds)})"
        args.extend(kinds)
    bounds = sh.box(west, south, east, north)
    result = []
    with closing(connect(path)) as db:
        for row in db.execute(QUERY + clause + " ORDER BY f.id", args):
            geometry = sh.from_wkb(row["geometry"])
            if geometry.intersects(bounds):
                values = dict(row)
                values["geometry"] = geometry
                values["attributes"] = json.loads(row["attributes"])
                result.append(values)
    return result
