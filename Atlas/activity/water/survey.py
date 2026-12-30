"""Collect only water traffic evidence from the project's cached Geofabrik PBFs."""
from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from contextlib import closing
import json
from pathlib import Path
import sqlite3
import time

import osmium
from pyproj import Transformer
import shapely as sh


ROOT = Path(__file__).resolve().parents[2]
CHECK = ROOT.parent / "check" / "water"
REVISION = 1
FACTORY = osmium.geom.WKBFactory()
TO_BNG = Transformer.from_crs(4326, 27700, always_xy=True)
KEYS = ("waterway", "water", "natural", "landuse", "leisure", "sport", "route", "seamark:type",
        "seamark:restricted_area:restriction", "club", "whitewater", "ford", "man_made")
AREA_KEYS = ("water", "natural", "landuse", "leisure", "sport", "seamark:type", "club")
STORED_TAGS = ("name", "name:en", "operator", "access", "boat", "motorboat", "sailboat", "canoe",
               "waterway", "water", "tidal", "navigation", "navigable", "width", "leisure", "sport",
               "seamark:type", "seamark:restricted_area:restriction", "motor_vehicle", "bicycle",
               "duration", "location", "maxheight", "maxlength", "maxwidth", "maxspeed", "landuse",
               "boundary", "protected_area", "opening_hours", "drinking_water")
DENIED = {"no", "private", "closed"}
BLOCKERS = {"lock_gate", "weir", "dam", "waterfall", "sluice_gate", "sluice", "rapids", "fish_pass"}
BOATING = {"sailing", "yachting"}


def inactive(tags):
    return (tags.get("abandoned") == "yes" or tags.get("disused") == "yes" or
            tags.get("construction") not in (None, "no") or tags.get("intermittent") == "yes" or
            tags.get("seasonal") == "yes" or tags.get("proposed") not in (None, "no"))


def category(tags, mode):
    waterway = tags.get("waterway")
    restricted = tags.get("seamark:type") == "restricted_area"
    if mode == "relation":
        return "ferry_relation" if tags.get("route") == "ferry" else None
    if mode == "area":
        if restricted:
            return "restricted_area"
        water = tags.get("water")
        if tags.get("natural") == "water" or water in ("river", "canal", "lake", "loch", "pond", "reservoir") or (
            tags.get("landuse") == "reservoir"
        ):
            return "water" if tags.get("area") != "no" else None
    if mode == "line":
        if restricted:
            return "restricted_axis"
        if waterway in ("canal", "river", "fairway"):
            closed = (inactive(tags) or tags.get("tunnel") not in (None, "no") or
                      tags.get("covered") not in (None, "no") or
                      tags.get("location") in ("underground", "underwater") or
                      tags.get("lock") == "yes" or tags.get("ford") == "yes" or
                      tags.get("boat") in DENIED or tags.get("access") in DENIED or
                      tags.get("navigation") in DENIED or tags.get("navigable") in DENIED)
            return "blocked_water" if closed else waterway
        if tags.get("route") == "ferry" and not inactive(tags):
            return "ferry"
        if tags.get("seamark:type") in ("fairway", "navigation_line", "recommended_track"):
            return "fairway"
    if mode in ("line", "point"):
        if waterway in BLOCKERS or tags.get("lock") == "yes" or tags.get("ford") == "yes":
            return "barrier"
    if inactive(tags) or tags.get("access") in DENIED:
        return None
    sport = set(tags.get("sport", "").replace(",", ";").split(";"))
    name = (tags.get("name") or "").casefold()
    if sport & BOATING or tags.get("club") in BOATING or (
        tags.get("leisure") in ("sports_centre", "club", "marina", "pitch", "water_park") and
        ("sailing club" in name or "yacht club" in name or "sailing centre" in name)
    ):
        return "sailing_site"
    if mode != "line" and tags.get("leisure") == "marina":
        return "marina"
    return None


def geometry(obj, mode, kind):
    if mode == "point":
        if obj.location.valid():
            return sh.Point(*TO_BNG.transform(obj.location.lon, obj.location.lat))
        return None
    if mode == "line":
        raw = FACTORY.create_linestring(obj)
    else:
        raw = FACTORY.create_multipolygon(obj)
    bng = sh.transform(sh.from_wkb(raw), TO_BNG.transform, interleaved=False)
    if bng.is_empty:
        return None
    if mode == "area":
        if kind == "water" and bng.area < 11000.:
            return None
        if not bng.is_valid:
            bng = sh.make_valid(bng, method="structure", keep_collapsed=False)
    elif bng.length < .3:
        return None
    return sh.set_precision(bng, .1)


def insert(db, rows):
    db.executemany("""INSERT INTO feature VALUES (?,?,?,?,?,?)
        ON CONFLICT(uid,kind) DO UPDATE SET version=excluded.version,rank=excluded.rank,
        tags=excluded.tags,shape=excluded.shape WHERE
        (excluded.version,excluded.rank) > (feature.version,feature.rank)""", rows)


def scan(job):
    source, folder = job
    stamp = (REVISION, source.name, source.stat().st_size, source.stat().st_mtime_ns)
    dest = folder / (source.name.removesuffix(".osm.pbf") + ".sqlite3")
    if dest.is_file():
        with closing(sqlite3.connect(dest.resolve().as_uri() + "?mode=ro", uri=True)) as db:
            old = db.execute("SELECT value FROM metadata WHERE key='source'").fetchone()
            if old and json.loads(old[0]) == list(stamp):
                return source.name, json.loads(db.execute("SELECT value FROM metadata WHERE key='counts'").fetchone()[0])
    start = time.monotonic()
    temp = dest.with_suffix(".partial")
    temp.unlink(missing_ok=True)
    decoder = osmium.io.ThreadPool(1)
    base = (osmium.FileProcessor(source, thread_pool=decoder)
            .with_locations("flex_mem")
            .with_areas(osmium.filter.KeyFilter(*AREA_KEYS))
            .with_filter(osmium.filter.KeyFilter(*KEYS)))
    ferry_members = {}
    found_ferries = set()
    counts = Counter()
    rows = []
    try:
        with closing(sqlite3.connect(temp)) as db:
            db.executescript("""
                PRAGMA journal_mode=OFF;
                PRAGMA synchronous=OFF;
                CREATE TABLE feature (uid TEXT, kind TEXT, version INTEGER, rank INTEGER,
                    tags TEXT, shape BLOB, PRIMARY KEY(uid,kind)) WITHOUT ROWID;
                CREATE TABLE metadata (key TEXT PRIMARY KEY, value TEXT) WITHOUT ROWID;
                """)
            for obj in base:
                if obj.is_relation():
                    if category(obj.tags, "relation"):
                        meta = {key: obj.tags[key] for key in STORED_TAGS if key in obj.tags}
                        meta["route_relation"] = obj.id
                        for m in obj.members:
                            if m.type == "w" and m.role not in ("station", "stop", "platform"):
                                ferry_members.setdefault(m.ref, meta)
                    continue
                if obj.is_area():
                    mode, rank = "area", 3
                    uid = ("w" if obj.from_way() else "r") + str(obj.orig_id())
                elif obj.is_way():
                    mode, rank, uid = "line", 2, f"w{obj.id}"
                else:
                    mode, rank, uid = "point", 1, f"n{obj.id}"
                if not (kind := category(obj.tags, mode)):
                    continue
                try:
                    g = geometry(obj, mode, kind)
                except (ValueError, RuntimeError, sh.errors.GEOSException):
                    counts["invalid"] += 1
                    continue
                if g is None or g.is_empty:
                    continue
                tags = {key: obj.tags[key] for key in STORED_TAGS if key in obj.tags}
                if kind == "ferry":
                    found_ferries.add(obj.id)
                rows.append((uid, kind, obj.version, rank, json.dumps(tags, separators=(",", ":")), sh.to_wkb(g)))
                counts[kind] += 1
                if len(rows) >= 3000:
                    insert(db, rows)
                    rows.clear()
            missing = set(ferry_members) - found_ferries
            if missing:
                members = (osmium.FileProcessor(source, osmium.osm.NODE | osmium.osm.WAY, thread_pool=decoder)
                           .with_locations("flex_mem")
                           .with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
                           .with_filter(osmium.filter.IdFilter(missing)))
                for way in members:
                    if any(k in way.tags for k in ("highway", "railway", "building", "man_made")):
                        continue
                    try:
                        g = geometry(way, "line", "ferry")
                    except (ValueError, RuntimeError, sh.errors.GEOSException):
                        continue
                    if g is None or g.is_empty:
                        continue
                    meta = ferry_members[way.id]
                    rows.append((f"w{way.id}", "ferry", way.version, 2, json.dumps(meta, separators=(",", ":")), sh.to_wkb(g)))
                    counts["ferry_members"] += 1
            insert(db, rows)
            db.executemany("INSERT INTO metadata VALUES (?,?)",
                           [("source", json.dumps(stamp)), ("counts", json.dumps(dict(counts)))])
            db.commit()
        temp.replace(dest)
    finally:
        temp.unlink(missing_ok=True)
    counts["seconds"] = round(time.monotonic()-start, 2)
    return source.name, dict(counts)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("vector", nargs="?", type=Path, default=ROOT / "cache" / "vector")
    p.add_argument("scratch", nargs="?", type=Path, default=CHECK / "raw")
    p.add_argument("--jobs", choices=(1, 2, 3), type=int, default=2)
    p.add_argument("--region", action="append", default=[])
    a = p.parse_args()
    paths = sorted(a.vector.glob("*.osm.pbf"), key=lambda path: (-path.stat().st_size, path.name))
    if a.region:
        paths = [x for x in paths if x.name.removesuffix(".osm.pbf") in a.region]
    if not paths:
        p.error("No local extracts found")
    a.scratch.mkdir(exist_ok=True, parents=True)
    with ProcessPoolExecutor(max_workers=a.jobs) as pool:
        for name, stats in pool.map(scan, ((path, a.scratch) for path in paths)):
            print(name, json.dumps(stats, sort_keys=True), flush=True)


if __name__ == "__main__":
    main()
