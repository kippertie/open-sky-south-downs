"""Build the maritime evidence and illustrative craft candidate catalogue."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import hashlib
import json
import os
from pathlib import Path
import sqlite3
from tempfile import TemporaryDirectory
import time

import numpy as np
import shapely as sh

from . import FILENAME, SCALE
from .domain import Interest, LEGACY, read_raw, relate
from .extract import inputs, survey
from .placement import Planner
from .water import FRESH, FORESHORE, TIDAL, WATER_CREDIT, WATER_URL, Water


SCHEMA = Path(__file__).with_name("schema.sql")
ODBL = "https://opendatacommons.org/licenses/odbl/1-0/"
OGL = "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/"
OSM = "https://www.openstreetmap.org/copyright"
GEOFABRIK = "https://download.geofabrik.de/europe/great-britain.html"


def wkb(geometry):
    return sh.to_wkb(geometry, output_dimension=2, byte_order=1)


def bbox(ident, geometry):
    w, s, e, n = (round(i * SCALE) for i in geometry.bounds)
    return ident, w, e, s, n


def source_table(db, sources):
    rows = []
    for ident, raw in enumerate(sources, 1):
        rows.append((ident, raw["source"], "OpenStreetMap via Geofabrik", ODBL,
                     json.dumps(raw | {"attribution": "© OpenStreetMap contributors", "source": GEOFABRIK,
                                       "copyright": OSM}, separators=(",", ":"))))
    for family in (TIDAL, FRESH, FORESHORE):
        detail = {"product": "OS OpenMap Local", "layer": family, "source": WATER_URL, "attribution": WATER_CREDIT}
        rows.append((len(rows) + 1, family, "Ordnance Survey OpenMap Local", OGL,
                     json.dumps(detail, separators=(",", ":"))))
    db.executemany("INSERT INTO source VALUES (?,?,?,?,?)", rows)
    return {name: ident for ident, name, *_rest in rows}


def feature_rows(features, sources):
    for f in features:
        yield (
            f.id, f.uid, f.kind, f.geometry_role, f.status, sources[f.source], wkb(f.geometry),
            round(f.easting, 3), round(f.northing, 3), f.axis_rad, f.geometry_length_m, f.geometry_width_m,
            f.mapped_length_m, f.mapped_width_m, f.vessel_limit_m, f.mooring_class, f.craft_class,
            f.surface, f.material, f.floating, f.water_kind, f.wet_fraction, f.foreshore_fraction,
            f.near_water_m, f.context.id if f.context else None, f.alias.id if f.alias else None,
            f.legacy_scene, f.priority,
        )


def candidate_rows(positions, sources):
    for i, p in enumerate(positions, 1):
        yield (
            i, p.uid, p.feature.id, p.context.id if p.context else None, sources[p.water_source], p.method,
            p.craft_class, p.mooring_class, round(p.easting, 3), round(p.northing, 3), p.heading,
            p.heading_evidence, p.length, p.beam, p.water_kind, p.clearance, p.foreshore_clearance,
            p.confidence, p.priority, wkb(p.geometry),
        )


def write(path, sources, features, positions, summary):
    with closing(sqlite3.connect(path)) as db:
        db.executescript(SCHEMA.read_text())
        db.execute("PRAGMA defer_foreign_keys=ON")
        by_source = source_table(db, sources)
        db.executemany(f"INSERT INTO feature VALUES ({','.join('?' for _ in range(28))})", feature_rows(features, by_source))
        db.executemany("INSERT INTO feature_bbox VALUES (?,?,?,?,?)", (bbox(f.id, f.geometry) for f in features))
        db.executemany(f"INSERT INTO candidate VALUES ({','.join('?' for _ in range(20))})", candidate_rows(positions, by_source))
        db.executemany("INSERT INTO candidate_bbox VALUES (?,?,?,?,?)", (bbox(i, p.geometry) for i, p in enumerate(positions, 1)))
        metadata = {
            "format": "atlas-maritime-v1", "crs": "EPSG:27700", "bbox_scale": SCALE,
            "angles": "radians counterclockwise from grid east; feature axes are bidirectional",
            "status": "Observed mapped geometry is separate from illustrative, unoccupied-as-data craft positions.",
            "attribution": {"openstreetmap": "© OpenStreetMap contributors via Geofabrik under ODbL 1.0",
                            "ordnance_survey": WATER_CREDIT},
            "legacy_scene_guards": {k: list(g.bounds) for k, g in LEGACY.items()},
            "summary": summary,
        }
        db.executemany("INSERT INTO metadata VALUES (?,?)", (
            (k, json.dumps(v, separators=(",", ":"))) for k, v in metadata.items()))
        db.commit()
        quick = db.execute("PRAGMA quick_check").fetchone()[0]
        flags = [db.execute("SELECT rtreecheck(?)", (k,)).fetchone()[0] for k in ("feature_bbox", "candidate_bbox")]
        if quick != "ok" or flags != ["ok", "ok"] or db.execute("PRAGMA foreign_key_check").fetchone():
            raise ValueError(f"Maritime catalogue integrity failure: {quick}, {flags}")
    return metadata


def build(opts, paths, output):
    start = time.monotonic()
    features, sources, duplicates = read_raw(paths, opts.cache / "raw")
    water = Water(opts.vector)
    interest = Interest(opts.vector.parent, Path(__file__).resolve().parents[2] / "bake.json")
    print(f"Annotating {len(features):,} unique OSM features from {len(sources)} extracts", flush=True)
    bounds = sh.bounds(np.asarray([f.geometry for f in features], dtype=object))
    centres = .5 * (bounds[:, :2] + bounds[:, 2:])
    bands = np.floor(centres / 3000.).astype(np.int32)
    for step, i in enumerate(np.lexsort((bands[:, 0], bands[:, 1])), 1):
        features[i].annotate(water, interest)
        if step % 10000 == 0:
            print(f"Geo-referenced {step:,} source geometries", flush=True)
    aliases, linked = relate(features)
    features.sort(key=lambda f: (int(f.northing // 900.), int(f.easting // 900.), f.uid))
    for id_, feature in enumerate(features, 1):
        feature.id = id_
    print(f"Linked {linked:,} features to mapped dock, harbour or marina context", flush=True)
    planner = Planner(features, water)
    positions = planner.run()
    if not positions:
        raise ValueError("No conservative small-craft placements passed the available water evidence")
    summary = {
        "regional_inputs": len(sources), "direct_osm_features": len(features), "repeated_source_objects": duplicates,
        "exact_or_context_aliases": aliases, "context_links": linked, "feature_kinds": dict(Counter(f.kind for f in features)),
        "status": dict(Counter(f.status for f in features)), "existing_scenery_flags": dict(Counter(
            f.legacy_scene for f in features if f.legacy_scene)),
        "candidate_positions": len(positions), "candidate_priorities": dict(Counter(p.priority for p in positions)),
        "candidate_water": dict(Counter(p.water_kind for p in positions)),
        "candidate_methods": dict(Counter(p.method for p in positions)),
        "candidate_craft_class": dict(Counter(p.craft_class for p in positions)),
        "placement_attempts": dict(planner.counters),
    }
    with TemporaryDirectory(dir=opts.cache, prefix=".maritime-stage-") as temp:
        stage = Path(temp)
        path = stage / FILENAME
        meta = write(path, sources, features, positions, summary)
        meta["regions"] = sources
        meta["bytes"] = path.stat().st_size
        meta["seconds"] = round(time.monotonic() - start, 2)
        with path.open("rb") as f:
            meta["sha256"] = hashlib.file_digest(f, "sha256").hexdigest()
        audit = stage / "coverage.json"
        audit.write_text(json.dumps(meta, indent=2, sort_keys=True) + "\n")
        path.replace(output)
        audit.replace(output.with_suffix(".audit.json"))
    print(output.name, json.dumps(summary, sort_keys=True), meta["bytes"], "bytes", meta["seconds"], "s", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    default_cache = Path(os.environ.get("XC_CACHE", "cache"))
    parser.add_argument("vector", type=Path, nargs="?", default=default_cache / "vector")
    parser.add_argument("cache", type=Path, nargs="?", default=default_cache / "monuments" / "maritime")
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--merge-only", action="store_true")
    parser.add_argument("--region", action="append", metavar="STEM")
    opts = parser.parse_args()
    sources = inputs(opts.vector)
    output = opts.cache / FILENAME
    if opts.region:
        names = set(opts.region)
        sources = [p for p in sources if p.name.removesuffix(".osm.pbf") in names]
        if len(sources) != len(names):
            parser.error("Use regional .osm.pbf filename stems")
        output = output.with_stem(output.stem + "-trial")
    if not opts.merge_only:
        survey(sources, opts.cache / "raw", opts.jobs)
    build(opts, sources, output)


if __name__ == "__main__":
    main()
