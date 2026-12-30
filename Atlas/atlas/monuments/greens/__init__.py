"""Read spatially indexed mapped village and civic scenery in BNG."""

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
FILENAME = "greens.sqlite3"
APPLICATION_ID = 1196574030
VERSION = 1
QUERY = """
    SELECT f.* FROM feature_bbox AS b CROSS JOIN feature AS f ON f.id=b.id
    WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=?
"""


def db_path(path=None):
    if path is not None:
        return Path(path).expanduser()
    return Path(os.environ.get("XC_CACHE", DEFAULT_CACHE)) / "monuments" / "greens" / FILENAME


def connect(path=None):
    target = db_path(path).resolve(strict=True)
    db = sqlite3.connect(target.as_uri() + "?mode=ro&immutable=1", uri=True)
    db.row_factory = sqlite3.Row
    application = db.execute("PRAGMA application_id").fetchone()[0]
    version = db.execute("PRAGMA user_version").fetchone()[0]
    if (application, version) != (APPLICATION_ID, VERSION):
        db.close()
        raise ValueError(f"Unsupported Atlas civic catalogue {target}")
    return db


def read(west, south, east, north, kinds=None, *, path=None, include_overlaps=True):
    """Return intersecting features as dictionaries with uncut Shapely geometry.

    Bounds use British National Grid metres. Exact towns-catalogue overlaps and
    same-kind points within a mapped area can be omitted with include_overlaps=False.
    By default all source records are available and overlaps are explicitly flagged.
    """
    west, south, east, north = map(float, (west, south, east, north))
    if not all(map(math.isfinite, (west, south, east, north))) or west >= east or south >= north:
        raise ValueError("Expected a nonempty finite BNG rectangle")
    clause = ""
    args = [east, west, north, south]
    if isinstance(kinds, str):
        kinds = (kinds,)
    if kinds is not None:
        kinds = tuple(kinds)
        if not kinds:
            return []
        if set(kinds).difference(KINDS):
            raise ValueError("Unknown civic feature kind")
        clause += f" AND f.kind IN ({','.join('?' for _ in kinds)})"
        args.extend(kinds)
    if not include_overlaps:
        clause += " AND f.town_kind IS NULL AND coalesce(f.area_peer_basis,'')!='same_kind_contains'"
    bounds = sh.box(west, south, east, north)
    with closing(connect(path)) as db:
        result = []
        for row in db.execute(QUERY + clause + " ORDER BY f.id", args):
            geometry = sh.from_wkb(row["geometry"])
            if geometry.intersects(bounds):
                values = dict(row)
                values["geometry"] = geometry
                values["attributes"] = json.loads(row["attributes"])
                result.append(values)
        return result


def coverage(path=None):
    """Return counts by deduplicated source extract, kind and geometry role."""
    with closing(connect(path)) as db:
        return [dict(row) for row in db.execute("SELECT * FROM region_coverage ORDER BY region,kind,role")]


def provenance(path=None):
    """Return metadata and the source-extract descriptors for the catalogue."""
    with closing(connect(path)) as db:
        meta = {row["key"]: json.loads(row["value"]) for row in db.execute("SELECT * FROM metadata")}
        meta["sources"] = [dict(row) for row in db.execute("SELECT * FROM source ORDER BY region")]
        for row in meta["sources"]:
            row["raw_counts"] = json.loads(row["raw_counts"])
        return meta
