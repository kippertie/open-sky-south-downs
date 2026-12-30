"""Small offline reader for curated castle and fort fabric in BNG."""
from pathlib import Path
import os
import sqlite3
from shapely import from_wkb

DEFAULT_DB = Path(os.environ.get("XC_CACHE", Path(__file__).resolve().parents[3] / "cache")) / "defences" / "defences.sqlite3"

def connect(path=None):
    p = Path(path or DEFAULT_DB).resolve()
    db = sqlite3.connect(p.as_uri() + "?mode=ro", uri=True)
    db.row_factory = sqlite3.Row
    if db.execute("PRAGMA user_version").fetchone()[0] != 1:
        db.close()
        raise ValueError("Unsupported defences cache version")
    return db

def site(db, uid):
    row = db.execute("SELECT * FROM sites WHERE uid=?", (uid,)).fetchone()
    return dict(row) if row else None

def bbox(db, bounds, *, site_uid=None, include_alternates=False):
    """Yield individual structures intersecting (west,south,east,north) BNG."""
    w,s,e,n = map(float, bounds)
    sql = """SELECT e.* FROM element e JOIN element_index i ON i.id=e.id
             WHERE i.min_e<=? AND i.max_e>=? AND i.min_n<=? AND i.max_n>=?"""
    args = [e,w,n,s]
    if site_uid is not None:
        sql += " AND e.site_uid=?"; args.append(site_uid)
    if not include_alternates:
        sql += " AND e.alternate=0"
    sql += " ORDER BY e.site_uid,e.uid"
    for row in db.execute(sql, args):
        d = dict(row); d["geometry"] = from_wkb(d.pop("geom")); yield d

__all__ = ["connect", "site", "bbox", "DEFAULT_DB"]
