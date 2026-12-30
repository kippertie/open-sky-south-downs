"""Extract allowlisted OSM premise evidence from local regional PBFs."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import sqlite3
from pathlib import Path

import osmium
import shapely as sh
from pyproj import Transformer

from .tags import classify

PROJECT = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
SCHEMA = "CREATE TABLE f(uid TEXT PRIMARY KEY,version INTEGER,category TEXT,evidence TEXT,reason TEXT,geom BLOB) WITHOUT ROWID; CREATE TABLE meta(k TEXT PRIMARY KEY,v TEXT) WITHOUT ROWID;"
OFFICE_VALUES = "accountant advertising_agency architect association company consultant coworking diplomatic educational_institution employment_agency energy_supplier engineer estate_agent financial financial_advisor government insurance it lawyer logistics ngo newspaper political_party research security tax_advisor telecommunication travel_agent union visa yes home".split()
CRAFT_VALUES = "agricultural_eng mechanic electrician plumber carpenter metal_construction blacksmith brewery builder cabinet_maker chimney_sweeper confectionery dressmaker electrician gardener glaziery hvac painter photographer photographer printing_signs roofer saddler sawmill scaffold_builder shoemaker tailor tiler upholsterer watchmaker window_construction winery".split()


def compact(x):
    return json.dumps(x, sort_keys=True, separators=(",", ":"))


def run(source, out, force=False):
    source, out = Path(source), Path(out)
    out.mkdir(parents=True, exist_ok=True)
    dest = out / (source.stem + ".sqlite3")
    fingerprint = hashlib.sha256(Path(__file__).read_bytes() + Path(__file__).with_name("tags.py").read_bytes()).hexdigest()
    descriptor = compact((source.stat().st_size, source.stat().st_mtime_ns, fingerprint))
    if dest.exists() and not force:
        try:
            with sqlite3.connect(dest) as db:
                old = dict(db.execute("SELECT k,v FROM meta"))
            if old.get("descriptor") == descriptor:
                return source.name, "reused", json.loads(old["counts"])
        except (sqlite3.Error, ValueError):
            pass
    tmp = dest.with_suffix(".partial")
    tmp.unlink(missing_ok=True)
    db = sqlite3.connect(tmp)
    db.executescript(SCHEMA)
    batch, counts = [], {}

    def add(obj, area):
        tags = {t.k: t.v for t in obj.tags}
        typed = classify(tags, area)
        if not typed:
            return
        category, evidence, reason = typed
        try:
            if area:
                geom = sh.transform(sh.from_wkb(FACTORY.create_multipolygon(obj)), PROJECT.transform, interleaved=False)
                if not geom.is_valid:
                    geom = sh.make_valid(geom, method="structure", keep_collapsed=False)
                if geom.geom_type == "GeometryCollection":
                    geom = sh.union_all([g for g in sh.get_parts(geom) if g.geom_type in ("Polygon", "MultiPolygon")])
                if geom.geom_type not in ("Polygon", "MultiPolygon") or geom.area < .4 or geom.area > 8_000_000:
                    return
            else:
                if not obj.is_node() or not obj.location.valid():
                    return
                e, n = PROJECT.transform(obj.location.lon, obj.location.lat)
                geom = sh.Point(round(e, 1), round(n, 1))
            geom = sh.normalize(sh.set_precision(geom, .1))
            uid = f"n{obj.id}" if obj.is_node() else f"{'w' if obj.from_way() else 'r'}{obj.orig_id()}"
            batch.append((uid, obj.version, category, evidence, reason, sh.to_wkb(geom, byte_order=1)))
            counts[evidence] = counts.get(evidence, 0) + 1
            if len(batch) >= 3000:
                db.executemany("INSERT INTO f VALUES (?,?,?,?,?,?) ON CONFLICT(uid) DO UPDATE SET version=excluded.version,category=excluded.category,evidence=excluded.evidence,reason=excluded.reason,geom=excluded.geom WHERE excluded.version>f.version", batch)
                batch.clear()
        except (ValueError, RuntimeError, osmium.InvalidLocationError, sh.errors.GEOSException):
            counts["bad_geometry"] = counts.get("bad_geometry", 0) + 1

    allowed = [
            ("building", "office"), ("building", "industrial"), ("building", "warehouse"),
            ("building", "school"), ("building", "university"), ("building", "college"),
            ("building", "hospital"), ("building", "clinic"), ("building", "public"),
            ("amenity", "school"), ("amenity", "university"), ("amenity", "college"),
            ("amenity", "hospital"), ("amenity", "clinic"), ("amenity", "community_centre"),
            ("amenity", "townhall"), ("healthcare", "hospital"), ("healthcare", "clinic"),
            ("healthcare", "doctors"), ("healthcare", "dentist"), ("healthcare", "nursing_home"),
            ("healthcare", "care_home"), ("landuse", "education"),
            ("landuse", "institutional")
    ]
    allowed.extend(("office", value) for value in OFFICE_VALUES)
    allowed.extend(("craft", value) for value in CRAFT_VALUES)
    filt = osmium.filter.TagFilter(*allowed)
    processor = (osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(1))
                 .with_locations("flex_mem").with_areas(filt)
                 .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.AREA))
                 .with_filter(filt))
    for obj in processor:
        add(obj, obj.is_area())
    if batch:
        db.executemany("INSERT INTO f VALUES (?,?,?,?,?,?) ON CONFLICT(uid) DO UPDATE SET version=excluded.version,category=excluded.category,evidence=excluded.evidence,reason=excluded.reason,geom=excluded.geom WHERE excluded.version>f.version", batch)
    counts["raw_unique"] = db.execute("SELECT count(*) FROM f").fetchone()[0]
    db.executemany("INSERT INTO meta VALUES (?,?)", (("descriptor", descriptor), ("counts", compact(counts))))
    db.commit()
    db.close()
    tmp.replace(dest)
    return source.name, "built", counts


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--vector", type=Path, default=Path("cache/vector"))
    ap.add_argument("--out", type=Path, default=Path("cache/roofs/employment/raw"))
    ap.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()
    files = sorted(args.vector.glob("*.osm.pbf"))
    if len(files) != 49:
        raise ValueError(f"Expected 49 regional OSM PBFs; found {len(files)}")
    if args.jobs == 1:
        for path in files:
            print(run(path, args.out, args.force), flush=True)
    else:
        from concurrent.futures import ProcessPoolExecutor, as_completed
        with ProcessPoolExecutor(max_workers=args.jobs) as pool:
            for future in as_completed([pool.submit(run, p, args.out, args.force) for p in files]):
                print(future.result(), flush=True)


if __name__ == "__main__":
    main()
