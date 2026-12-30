"""Read measured rail geometry from the local SQLite scenery cache."""

from __future__ import annotations

from dataclasses import dataclass
import json
import math
import os
from pathlib import Path
import sqlite3

import shapely as sh
from shapely.geometry.base import BaseGeometry


SCHEMA_VERSION = 1
DATABASE_NAME = "britain.sqlite3"


@dataclass(frozen=True, slots=True)
class RailFeature:
    uid: str
    kind: str
    mode: str | None
    state: str
    heritage: bool
    start_node: int | None
    end_node: int | None
    geometry: BaseGeometry
    attributes: dict

    @property
    def tags(self):
        return self.attributes["tags"]

    @property
    def dimensions(self):
        return self.attributes["dimensions"]

    @property
    def surface(self):
        return not (self.attributes["underground"] or self.attributes["tunnel"])


def database_path(cache=None):
    root = Path(cache) if cache is not None else Path(os.environ.get("XC_CACHE", "cache"))
    return root / "monuments" / "rail" / DATABASE_NAME


class RailIndex:
    """Read-only EPSG:27700 index. Open one instance per worker or thread."""

    def __init__(self, db_path=None):
        self.path = Path(db_path) if db_path is not None else database_path()
        self._db = sqlite3.connect(self.path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)
        try:
            version = self._db.execute("PRAGMA user_version").fetchone()[0]
            if version != SCHEMA_VERSION:
                raise ValueError(f"Unsupported railway evidence database version {version}")
        except BaseException:
            self.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, traceback):
        self.close()

    def close(self):
        self._db.close()

    def metadata(self):
        return {key: json.loads(value) for key, value in
                self._db.execute("SELECT key, value FROM metadata")}

    def query(self, bounds, *, kinds=None, states=None, surface_only=False, exact=True):
        """Yield matching RailFeatures for a BNG (west, south, east, north) bbox.

        If exact is false, permit R-tree bounding-box intersections. Use
        states='active' and surface_only=True for a starting rendering set.
        """
        west, south, east, north = bounds
        if not all(map(math.isfinite, (west, south, east, north))) or west >= east or south >= north:
            raise ValueError("Expected finite BNG bounds with positive width and height")
        conditions = ["i.min_x <= ?", "i.max_x >= ?", "i.min_y <= ?", "i.max_y >= ?"]
        values = [east, west, north, south]
        for field, selection in (("kind", kinds), ("state", states)):
            if selection is not None:
                selection = (selection,) if isinstance(selection, str) else tuple(selection)
                if not selection:
                    return
                conditions.append(f"f.{field} IN ({','.join('?' for _ in selection)})")
                values.extend(selection)
        if surface_only:
            conditions.append("f.surface = 1")
        bbox = sh.box(west, south, east, north) if exact else None
        if bbox is not None:
            sh.prepare(bbox)
        rows = self._db.execute(
            """SELECT f.uid, f.kind, f.mode, f.state, f.heritage, f.start_node, f.end_node,
                      f.geometry, f.attributes
               FROM spatial_index AS i CROSS JOIN features AS f ON f.id = i.id
               WHERE """ + " AND ".join(conditions) + " ORDER BY f.uid", values,
        )
        for uid, kind, mode, state, heritage, start, end, geometry, attributes in rows:
            shape = sh.from_wkb(geometry)
            if bbox is None or bbox.intersects(shape):
                yield RailFeature(uid, kind, mode, state, bool(heritage), start, end, shape,
                                  json.loads(attributes))
