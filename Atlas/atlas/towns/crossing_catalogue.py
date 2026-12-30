"""Read bridge geometry, OS centreline evidence, and local deck height profiles."""

from dataclasses import dataclass
import json
import math
from pathlib import Path
import sqlite3

from shapely import from_wkb


CROSSINGS_APP_ID = 1330858837
PROFILES_APP_ID = 1330858838
VERSION = 1


@dataclass(frozen=True)
class Bridge:
    uid: str
    name: str | None
    priority: int
    design: str
    design_source: str
    material: str | None
    modes: tuple
    length_m: float
    width_m: float
    width_source: str
    easting: float
    northing: float
    main_axis: object
    outline: object | None
    os_water: dict
    tags: dict

    @property
    def reviewed_reference(self):
        return self.tags.get("reviewed_reference")


def open_db(path, application):
    db = sqlite3.connect(Path(path).resolve().as_uri() + "?mode=ro", uri=True)
    db.row_factory = sqlite3.Row
    if (db.execute("PRAGMA application_id").fetchone()[0] != application or
            db.execute("PRAGMA user_version").fetchone()[0] != VERSION):
        db.close()
        raise ValueError("Unexpected bridge evidence database")
    return db


def connect(path):
    return open_db(path, CROSSINGS_APP_ID)


def connect_profiles(path):
    return open_db(path, PROFILES_APP_ID)


def make_bridge(row):
    if row is None:
        return None
    return Bridge(
        row["uid"], row["name"], row["priority"], row["design"], row["design_source"], row["material"],
        tuple(row["modes"].split(",")), row["length_m"], row["width_m"], row["width_source"],
        row["easting"], row["northing"], from_wkb(row["main_axis"]),
        from_wkb(row["outline"]) if row["outline"] else None,
        json.loads(row["os_water"]), json.loads(row["tags"])
    )


def get(db, uid):
    return make_bridge(db.execute("SELECT * FROM bridge WHERE uid=?", (uid,)).fetchone())


def named(db, name):
    """Yield exact-name matches, longest named structure first."""
    for row in db.execute(
            "SELECT * FROM bridge WHERE name=? COLLATE NOCASE ORDER BY priority DESC,length_m DESC,uid", (name,)):
        yield make_bridge(row)


def iter_bbox(db, bounds, *, min_priority=3):
    west, south, east, north = map(float, bounds)
    if (not all(math.isfinite(v) for v in (west, south, east, north)) or
            west > east or south > north or min_priority not in (2, 3, 4)):
        raise ValueError("Expected BNG (west, south, east, north) and priority 2–4")
    for row in db.execute("""
        SELECT bridge.* FROM bounds b JOIN bridge ON bridge.id=b.id
        WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=? AND bridge.priority>=?
        ORDER BY bridge.priority DESC,bridge.length_m DESC,bridge.uid
    """, (east, west, north, south, min_priority)):
        yield make_bridge(row)


def shape_rows(db, sql, args, json_columns=()):
    for raw in db.execute(sql, args):
        row = dict(raw)
        row["geometry"] = from_wkb(row.pop("geom"))
        for key in json_columns:
            row[key] = json.loads(row[key])
        yield row


def axes(db, uid):
    """Yield actual transport axes or a labelled derived axis for outline-only features."""
    return shape_rows(db, """
        SELECT a.* FROM axis a JOIN bridge b ON b.id=a.bridge_id
        WHERE b.uid=? ORDER BY a.axis
    """, (uid,), ("way_ids",))


def way_parts(db, uid):
    """Yield unchanged mapped lines, deck outlines, and source metadata."""
    return shape_rows(db, """
        SELECT p.* FROM part p JOIN bridge b ON b.id=p.bridge_id
        WHERE b.uid=? ORDER BY p.role,p.uid
    """, (uid,), ("tags", "endpoint_nodes"))


def os_alignment(db, uid):
    return shape_rows(db, """
        SELECT a.* FROM os_axis_part a JOIN bridge b ON b.id=a.bridge_id
        WHERE b.uid=? ORDER BY a.axis,a.os_uid
    """, (uid,), ("tags",))


def mapped_supports(db, uid):
    return shape_rows(db, """
        SELECT s.* FROM support s JOIN bridge b ON b.id=s.bridge_id
        WHERE b.uid=? ORDER BY s.station_m,s.uid
    """, (uid,), ("tags",))


def documentary_stations(db, uid):
    """Yield source-dimension placement cues with their positional uncertainty."""
    return (dict(row) for row in db.execute("""
        SELECT l.* FROM layout_hint l JOIN bridge b ON b.id=l.bridge_id
        WHERE b.uid=? ORDER BY l.ordinal
    """, (uid,)))


def profile_summary(db, uid, axis=0):
    row = db.execute("SELECT * FROM profile WHERE uid=? AND axis=?", (uid, axis)).fetchone()
    return dict(row) if row else None


def deck_profile(db, uid, axis=0):
    """Yield ground and deck evidence stations from start to end of one axis."""
    return (dict(row) for row in db.execute("""
        SELECT * FROM sample WHERE uid=? AND axis=? ORDER BY idx
    """, (uid, axis)))


def support_observations(db, uid):
    return (dict(row) for row in db.execute("""
        SELECT * FROM support_profile WHERE uid=? ORDER BY station_m,support_uid
    """, (uid,)))


def layer(db, ident):
    row = db.execute("SELECT * FROM layer WHERE id=?", (ident,)).fetchone()
    if row is None:
        return None
    result = dict(row)
    result["source_meta"] = json.loads(result["source_meta"])
    return result
