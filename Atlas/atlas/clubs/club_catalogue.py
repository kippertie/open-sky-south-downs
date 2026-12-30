"""Read local gliding-field scenery plans and their sampled heights."""

import json
from pathlib import Path
import sqlite3
import zlib

import numpy as np
from shapely import from_wkb


CLUB_APP_ID = 1330858840
HEIGHT_APP_ID = 1330858841
VERSION = 1


def open_database(path, application_id):
    db = sqlite3.connect(Path(path).resolve().as_uri() + "?mode=ro", uri=True)
    db.row_factory = sqlite3.Row
    if (db.execute("PRAGMA application_id").fetchone()[0] != application_id or
            db.execute("PRAGMA user_version").fetchone()[0] != VERSION):
        db.close()
        raise ValueError("Unexpected gliding-field evidence file")
    return db


def connect(path):
    return open_database(path, CLUB_APP_ID)


def connect_heights(path):
    return open_database(path, HEIGHT_APP_ID)


def site_list(db):
    return (dict(row) for row in db.execute("SELECT * FROM site ORDER BY label COLLATE NOCASE"))


def site(db, code_or_name):
    if isinstance(code_or_name, int):
        row = db.execute("SELECT * FROM site WHERE code=?", (code_or_name,)).fetchone()
    else:
        row = db.execute("SELECT * FROM site WHERE label=? COLLATE NOCASE", (code_or_name,)).fetchone()
    return dict(row) if row else None


def locations(db, code_or_name):
    entry = site(db, code_or_name)
    if entry is None:
        return
    for data in db.execute("SELECT * FROM location WHERE site_code=? ORDER BY id", (entry["code"],)):
        yield location_record(data)


def location_record(row):
    item = dict(row)
    item["geometry"] = from_wkb(item.pop("geom"))
    item["search_extent"] = from_wkb(item.pop("search"))
    return item


def iter_bbox(db, bounds):
    """Yield location records whose evidence extents intersect the BNG window."""
    west, south, east, north = bounds
    return (location_record(row) for row in db.execute("""
        SELECT l.* FROM location_bounds b JOIN location l ON l.id=b.id
        WHERE b.max_e>=? AND b.min_e<=? AND b.max_n>=? AND b.min_n<=?
        ORDER BY l.id
    """, (west, east, south, north)))


def source(db, uid):
    row = db.execute("SELECT * FROM source WHERE uid=?", (uid,)).fetchone()
    if row is None:
        return None
    entry = dict(row)
    entry["provenance"] = json.loads(entry["provenance"])
    return entry


def site_documentation(db, code):
    row = db.execute("SELECT source_uid FROM site_documentation WHERE site_code=?", (code,)).fetchone()
    return source(db, row[0]) if row else None


def feature_record(row):
    item = dict(row)
    item["geometry"] = from_wkb(item.pop("geom"))
    item["tags"] = json.loads(item["tags"])
    item["dimension_evidence"] = json.loads(item["dimension_evidence"])
    return item


def features(db, location_id):
    """Yield field features with separate source and local association roles."""
    return (feature_record(row) for row in db.execute("""
        SELECT f.*, l.role AS site_role,l.evidence,l.confidence
        FROM location_feature l JOIN feature f ON f.id=l.feature_id
        WHERE l.location_id=? ORDER BY l.role,f.uid
    """, (location_id,)))


def strips(db, location_id):
    """Yield a mapped or derived centreline and any associated strip footprint."""
    for row in db.execute("""
        SELECT a.location_id, f.uid, f.geom, f.surface, f.state, f.tags,
               s.uid AS strip_uid,s.geom AS strip_geometry,
               a.evidence,a.coverage,a.width_m,a.width_source
        FROM runway_axis a JOIN feature f ON f.id=a.centreline_id
        LEFT JOIN feature s ON s.id=a.strip_outline_id WHERE a.location_id=?
        ORDER BY f.uid
    """, (location_id,)):
        entry = dict(row)
        entry["geometry"] = from_wkb(entry.pop("geom"))
        entry["strip_geometry"] = from_wkb(entry["strip_geometry"])
        entry["tags"] = json.loads(entry["tags"])
        yield entry


def os_alternatives(db, feature_uid):
    """Return separately surveyed OS outlines that match the OSM footprint."""
    return (feature_record(row) for row in db.execute("""
        SELECT b.*, m.overlap_of_osm,m.overlap_of_os
        FROM os_match m JOIN feature a ON a.id=m.feature_id JOIN feature b ON b.id=m.os_feature_id
        WHERE a.uid=? ORDER BY m.overlap_of_osm DESC,b.uid
    """, (feature_uid,)))


def roof(db, feature_uid):
    entry = db.execute("SELECT * FROM roof WHERE uid=?", (feature_uid,)).fetchone()
    if entry is None:
        return None
    row = dict(entry)
    if row["transect"]:
        row["transect"] = json.loads(row["transect"])
    return row


def roof_field(db, feature_uid):
    """Decode the local roof height raster in metres AGL. Cells with no data are NaN."""
    row = db.execute("SELECT * FROM roof_field WHERE uid=?", (feature_uid,)).fetchone()
    if row is None:
        return None
    entry = dict(row)
    raw = zlib.decompress(entry.pop("z_dm_u16le_zlib"))
    grid = np.frombuffer(raw, dtype="<u2").reshape(entry["rows"], entry["cols"])
    entry["height_m"] = np.where(grid != 65535, grid.astype(np.float32) * .1, np.nan)
    return entry


def runway_ground(db, centreline_uid):
    """Yield centreline terrain samples in station order."""
    return (dict(row) for row in db.execute("""
        SELECT * FROM runway_ground WHERE uid=? ORDER BY idx
    """, (centreline_uid,)))


def height_source(db, ident):
    row = db.execute("SELECT * FROM layer WHERE id=?", (ident,)).fetchone()
    if row is None:
        return None
    data = dict(row)
    data["provenance"] = json.loads(data["provenance"])
    return data
