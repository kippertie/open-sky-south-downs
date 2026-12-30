"""Read spatially indexed OpenStreetMap land-use and surface polygons in BNG."""

from __future__ import annotations

import json
import math
import os
from pathlib import Path
import sqlite3
from threading import local
import zlib

import numpy as np
import shapely as sh

from .categories import CATEGORIES


__all__ = ("CATEGORIES", "read")
APPLICATION_ID = 1330858842
VERSION = 1
FILENAME = "landuse.sqlite3"
COORD_SCALE = 10
_DEFAULT_CACHE = Path(__file__).resolve().parents[2] / "cache"
_THREAD = local()
_QUERY = """
    SELECT p.categories,p.geometry
    FROM polygon_bbox b CROSS JOIN polygon p ON p.id=b.id
    WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=?
"""


def _path():
    configured = os.environ.get("ATLAS_LANDUSE_DB")
    if configured:
        return Path(configured).expanduser()
    return Path(os.environ.get("XC_CACHE", _DEFAULT_CACHE)) / "landuse" / FILENAME


def _open(path):
    path = path.resolve(strict=True)
    stat = path.stat()
    stamp = (os.getpid(), path, stat.st_ino, stat.st_size, stat.st_mtime_ns)
    opened = getattr(_THREAD, "connection", None)
    if opened is not None:
        key, connection = opened
        if stamp == key:
            return connection
        connection.close()
        _THREAD.connection = None
    db = sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)
    try:
        application = db.execute("PRAGMA application_id").fetchone()[0]
        version = db.execute("PRAGMA user_version").fetchone()[0]
        if (application, version) != (APPLICATION_ID, VERSION):
            raise ValueError(f"Unsupported Atlas land-use index: {path}")
        metadata = {k: json.loads(v) for k, v in db.execute(
            "SELECT key,value FROM metadata WHERE key IN ('categories','crs','bbox_scale')")}
        if (tuple(metadata.get("categories", ())) != CATEGORIES or
                metadata.get("crs") != "EPSG:27700" or metadata.get("bbox_scale") != COORD_SCALE):
            raise ValueError(f"Incompatible land-use categories or coordinates: {path}")
        db.execute("PRAGMA query_only=ON")
        db.execute("PRAGMA cache_size=-4096")
        db.execute("PRAGMA mmap_size=67108864")
    except BaseException:
        db.close()
        raise
    _THREAD.connection = stamp, db
    return db


def _read(path, xmin, ymin, xmax, ymax):
    west, south, east, north = map(float, (xmin, ymin, xmax, ymax))
    if not all(math.isfinite(c) for c in (west, south, east, north)) or west >= east or south >= north:
        raise ValueError("Expected a nonempty finite BNG rectangle in west, south, east, north order")
    scaled = (math.ceil(east * COORD_SCALE), math.floor(west * COORD_SCALE),
              math.ceil(north * COORD_SCALE), math.floor(south * COORD_SCALE))
    if any(abs(v) > 2**31 - 1 for v in scaled):
        raise ValueError("BNG bounds exceed the supported coordinate range")
    packed = _open(path).execute(_QUERY, scaled).fetchall()
    if not packed:
        return {}
    categories, geometries = zip(*packed, strict=True)
    flags = np.asarray(categories, dtype=np.int64)
    wkb = [zlib.decompress(data) if data[0] == 0x78 else data for data in geometries]
    polygons = sh.from_wkb(np.asarray(wkb, dtype=object))
    hit = sh.intersects(polygons, sh.box(west, south, east, north))
    flags, polygons = flags[hit], polygons[hit]
    present = int(np.bitwise_or.reduce(flags, initial=0))
    return {key: polygons[(flags & (1 << i)) != 0] for i, key in enumerate(CATEGORIES) if present & (1 << i)}


def read(xmin, ymin, xmax, ymax):
    """Return intersecting uncut BNG polygons, grouped by mapped category.

    The values are one-dimensional NumPy object arrays of Shapely polygons.
    An area can appear in more than one category. Empty classes are omitted.
    """
    return _read(_path(), xmin, ymin, xmax, ymax)
