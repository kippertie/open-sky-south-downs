"""Read the town landmark catalogue with SQLite and Shapely."""

from dataclasses import dataclass
import json
import math
from pathlib import Path
import sqlite3
import zlib

from shapely import from_wkb


APPLICATION_ID = 1330858835
VERSION = 1
SURVEY_ID = 1330858836
SURVEY_VERSION = 1
HEIGHT_COLUMNS = ("height_m", "min_height_m", "roof_height_m", "eaves_m", "levels",
                  "min_level", "roof_levels", "width_m", "diameter_m")


@dataclass(frozen=True)
class Landmark:
    uid: str
    name: str | None
    kind: str
    role: str
    priority: int
    country: str | None
    source_id: str
    tags: dict
    geometry: object
    geometry_role: str
    easting: float
    northing: float
    angle_rad: float | None
    major_m: float | None
    minor_m: float | None
    area_m2: float | None
    rectangle_fill: float | None
    circularity: float | None
    condition: str | None
    mapped_dimensions: dict
    roof_direction_grid: float | None
    alias_of: str | None
    attached: bool
    prior_placements: int
    # True footprint from the same evidence feature or a separately derived
    # and identified fit for a point cue. Boundary and alignment geometries
    # are available only in geometry; they are never assigned as footprints.
    footprint: object | None
    footprint_source: str | None
    footprint_uid: str | None


SELECT = """
SELECT f.*, alias.uid AS alias_of,
    (SELECT count(*) FROM previous_architecture p WHERE p.feature_id=f.id) AS prior_placements,
    osmfit.uid AS osm_fit_uid, osmfit.geom AS osm_fit_geom,
    osfit.uid AS os_fit_uid, osfit.geom AS os_fit_geom
FROM feature f
LEFT JOIN feature alias ON alias.id=f.duplicate_of
LEFT JOIN feature osmfit ON osmfit.id=(
    SELECT child FROM link WHERE parent=f.id AND reason='osm_footprint' LIMIT 1
)
LEFT JOIN os_footprint osfit ON osfit.uid=(
    SELECT footprint_uid FROM os_match WHERE feature_id=f.id AND usable_fallback=1 LIMIT 1
)
"""


def connect(path):
    """Open an immutable catalogue snapshot, safe to share with renderer jobs."""
    uri = Path(path).resolve().as_uri() + "?mode=ro"
    db = sqlite3.connect(uri, uri=True)
    db.row_factory = sqlite3.Row
    schema = db.execute("PRAGMA user_version").fetchone()[0]
    application = db.execute("PRAGMA application_id").fetchone()[0]
    if schema != VERSION or application != APPLICATION_ID:
        db.close()
        raise ValueError("Unsupported town landmark catalogue")
    return db


def landmark(row):
    geom = from_wkb(row["geom"])
    footprint = None
    footprint_source, footprint_uid = None, None
    if row["geometry_role"] == "footprint":
        footprint = geom
        footprint_source = "osm"
        footprint_uid = row["uid"]
    elif row["osm_fit_uid"]:
        footprint = from_wkb(row["osm_fit_geom"])
        footprint_source, footprint_uid = "osm_point_fit", row["osm_fit_uid"]
    elif row["os_fit_uid"]:
        footprint = from_wkb(row["os_fit_geom"])
        footprint_source, footprint_uid = "os_point_fit", row["os_fit_uid"]
    return Landmark(
        row["uid"], row["name"], row["kind"], row["role"], row["priority"],
        row["country"], row["source_id"], json.loads(row["tags"]), geom, row["geometry_role"],
        row["easting"], row["northing"], row["angle_rad"], row["major_m"], row["minor_m"],
        row["area_m2"], row["rectangle_fill"], row["circularity"], row["condition"],
        {key: row[key] for key in HEIGHT_COLUMNS if row[key] is not None}, row["roof_direction_grid"],
        row["alias_of"], bool(row["attached"]), row["prior_placements"],
        footprint, footprint_source, footprint_uid,
    )


def get(db, uid):
    row = db.execute(SELECT + " WHERE f.uid=?", (uid,)).fetchone()
    return landmark(row) if row else None


def iter_bbox(db, bounds, *, min_priority=1, include_aliases=False, include_settlements=True,
              include_unattached_parts=False):
    """Yield features whose recorded bounds intersect a BNG rectangle."""
    west, south, east, north = map(float, bounds)
    if (not all(math.isfinite(v) for v in (west, south, east, north)) or
            east < west or north < south or min_priority not in (1, 2, 3, 4)):
        raise ValueError("Expected finite BNG (west, south, east, north) and priority 1–4")
    sql = SELECT + """
    JOIN feature_bbox b ON b.id=f.id
    WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=? AND f.priority>=?
    """
    if not include_aliases:
        sql += " AND f.duplicate_of IS NULL"
    if not include_settlements:
        sql += " AND f.role!='settlement'"
    if not include_unattached_parts:
        sql += """ AND (f.role!='component' OR f.attached=1 OR f.kind NOT IN ('building','wall','building_part')
                       OR f.priority>=2)"""
    sql += " ORDER BY f.priority DESC, f.uid"
    for row in db.execute(sql, (east, west, north, south, min_priority)):
        yield landmark(row)


def components(db, uid):
    """Yield (reason, score, Landmark) for direct evidence relationships."""
    sql = SELECT + """
    JOIN link l ON l.child=f.id
    JOIN feature parent ON parent.id=l.parent
    WHERE parent.uid=?
    ORDER BY l.reason, f.priority DESC, f.uid
    """
    for row in db.execute(sql.replace("SELECT f.*,", "SELECT l.reason, l.score, f.*,", 1), (uid,)):
        yield row["reason"], row["score"], landmark(row)


def descendants(db, uid):
    """Yield each nested structure or roof part below a landmark once."""
    graph = """
    WITH RECURSIVE descendants(id) AS (
        SELECT l.child FROM feature site JOIN link l ON l.parent=site.id
        WHERE site.uid=? AND l.reason NOT LIKE 'ring:%'
        UNION
        SELECT l.child FROM descendants d JOIN link l ON l.parent=d.id
        WHERE l.reason NOT LIKE 'ring:%'
    )
    """
    for row in db.execute(graph + SELECT + """
        JOIN descendants d ON d.id=f.id WHERE f.uid!=? ORDER BY f.uid
    """, (uid, uid)):
        yield landmark(row)


def os_matches(db, uid):
    """Yield independently mapped OS footprints for comparison or point fits."""
    for row in db.execute("""
        SELECT m.*, o.source_id, o.geom, o.area_m2 FROM os_match m
        JOIN feature f ON f.id=m.feature_id JOIN os_footprint o ON o.uid=m.footprint_uid
        WHERE f.uid=? ORDER BY m.rank
        """, (uid,)):
        record = dict(row)
        record["geometry"] = from_wkb(record.pop("geom"))
        yield record


def previous_placements(db, uid):
    """Yield exact records for an existing XC architecture ID."""
    return [dict(row) for row in db.execute("""
        SELECT p.* FROM previous_architecture p JOIN feature f ON f.id=p.feature_id
        WHERE f.uid=? ORDER BY p.placement
        """, (uid,))]


def previous_parents(db, uid):
    """Return linked previous architecture IDs for a mapped building part."""
    return tuple(row[0] for row in db.execute("""
        WITH RECURSIVE owners(id) AS (
            SELECT l.parent FROM feature f JOIN link l ON l.child=f.id
            WHERE f.uid=? AND l.reason NOT LIKE 'ring:%'
            UNION
            SELECT l.parent FROM owners o JOIN link l ON l.child=o.id
            WHERE l.reason NOT LIKE 'ring:%'
        )
        SELECT DISTINCT parent.uid FROM owners o
        JOIN feature parent ON parent.id=o.id
        JOIN previous_architecture p ON p.feature_id=parent.id
        ORDER BY parent.uid
    """, (uid,)))


def connect_surveys(path):
    """Open the optional LiDAR height evidence sidecar."""
    db = sqlite3.connect(Path(path).resolve().as_uri() + "?mode=ro", uri=True)
    db.row_factory = sqlite3.Row
    if (db.execute("PRAGMA user_version").fetchone()[0] != SURVEY_VERSION or
            db.execute("PRAGMA application_id").fetchone()[0] != SURVEY_ID):
        db.close()
        raise ValueError("Unsupported town landmark height catalogue")
    return db


def observation(db, uid):
    """Return what the paired rasters sampled over the mapped footprint."""
    item = db.execute("""
        SELECT o.*, s.family, s.cell_m, s.attribution
        FROM observation o JOIN survey_pair s ON s.id=o.survey_id WHERE o.uid=?
    """, (uid,)).fetchone()
    if item is None:
        return None
    return dict(item) | {
        "peaks": [dict(p) for p in db.execute(
            "SELECT * FROM peak WHERE uid=? ORDER BY rank", (uid,)
        )]
    }


def height_field(db, uid):
    """Return (grid transform dict, NumPy masked array of heights in metres)."""
    import numpy as np
    row = db.execute("SELECT * FROM field WHERE uid=?", (uid,)).fetchone()
    if row is None:
        return None
    info = {key: row[key] for key in ("west", "north", "cell_m", "rows", "cols")}
    raw = zlib.decompress(row["z_dm_u16le_zlib"])
    dm = np.frombuffer(raw, dtype="<u2").reshape(info["rows"], info["cols"])
    return info, np.ma.array(dm.astype("f4") / 10, mask=dm == 65535)
