"""Audit the shopfront catalogue and representative local BNG windows."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
import math
import os
from pathlib import Path
import re
import tempfile

import shapely as sh

from ..annotations.tags import DESCRIPTIVE, MATERIAL
from . import KINDS, connect, read
from .tags import SUBTYPES

SAMPLES = {
    "Alton": (471400, 139300, 450),
    "Corfe Castle": (396040, 82050, 450),
    "Stow-on-the-Wold": (419180, 225750, 500),
    "Talgarth, Wales": (315800, 234000, 1500),
    "Aboyne, Scotland": (352650, 798650, 1500),
}
ATTRIBUTES = {
    "facade_material", "facade_colour", "facade_colour_name", "height_m", "storeys",
    "entrance_e", "entrance_n", "entrance_true_deg", "entrance_grid_deg",
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def physical(data, geometry):
    require(set(data) <= ATTRIBUTES, "Unexpected shopfront attribute")
    if "facade_material" in data:
        require(data["facade_material"] in MATERIAL, "Unknown facade material")
    if "facade_colour" in data:
        rgb = data["facade_colour"]
        require(len(rgb) == 3 and all(type(x) is int and 0 <= x <= 255 for x in rgb), "Invalid facade RGB")
    if "facade_colour_name" in data:
        require(data["facade_colour_name"] in DESCRIPTIVE, "Unknown descriptive facade colour")
    if "height_m" in data:
        require(1 <= data["height_m"] <= 250, "Out-of-range tagged height")
    if "storeys" in data:
        require(type(data["storeys"]) is int and 1 <= data["storeys"] <= 99, "Invalid tagged storey count")
    if "entrance_e" in data or "entrance_n" in data:
        entry = sh.Point(data["entrance_e"], data["entrance_n"])
        require(geometry.distance(entry) <= .2, "Entrance lies beyond mapped front geometry")
    if "entrance_true_deg" in data or "entrance_grid_deg" in data:
        require(0 <= data["entrance_true_deg"] < 360 and 0 <= data["entrance_grid_deg"] < 360,
                "Invalid entrance bearing")


def local_audit(path):
    audit = {}
    for label, (e, n, radius) in SAMPLES.items():
        window = (e - radius, n - radius, e + radius, n + radius)
        features = read(*window, path=path)
        kinds = Counter(f["kind"] for f in features)
        roles = Counter(f["role"] for f in features)
        require(features, f"{label}: no candidate fronts in the sample")
        require(roles["footprint"], f"{label}: no mapped building footprints")
        pubs = read(*window, kinds="pub", path=path)
        require(len(pubs) == kinds["pub"], f"{label}: incorrect kind filter")
        audit[label] = {
            "bounds": window, "count": len(features), "kinds": dict(kinds), "roles": dict(roles),
            "nearest": [{
                k: f[k] for k in ("kind", "role", "anchor_e", "anchor_n", "attributes")
            } for f in sorted(features, key=lambda f: (f["anchor_e"] - e) ** 2 + (f["anchor_n"] - n) ** 2)[:5]],
        }
    return audit


def audit(path):
    with closing(connect(path)) as db:
        require(db.execute("PRAGMA integrity_check").fetchone()[0] == "ok", "SQLite integrity check failed")
        require(db.execute("SELECT rtreecheck('front_bbox')").fetchone()[0] == "ok", "Invalid shopfront R-tree")
        require(db.execute("PRAGMA foreign_key_check").fetchone() is None, "Unresolved source references")
        source_count, = db.execute("SELECT count(*) FROM source").fetchone()
        require(source_count == 49, "Incomplete UK source set")
        total, = db.execute("SELECT count(*) FROM front").fetchone()
        indexed, = db.execute("SELECT count(*) FROM front_bbox").fetchone()
        require(total == indexed, "R-tree feature count mismatch")
        require(db.execute("""SELECT 1 FROM front GROUP BY subtype,geometry HAVING count(*)>1 LIMIT 1"""
                           ).fetchone() is None, "Duplicated subtype and geometry")
        meta = {key: json.loads(value) for key, value in db.execute("SELECT * FROM metadata")}
        counts = meta["counts"]
        require(meta["crs"] == "EPSG:27700" and counts["published_records"] == total, "Invalid build metadata")
        skipped = sum(counts.get(key, 0) for key in (
            "same_osm_object", "same_type_geometry", "sites_represented_by_point", "points_represented_by_footprint",
        ))
        require(counts["raw_records"] == total + skipped, "Build and deduplication totals disagree")

        roles, kinds, attr_counts = Counter(), Counter(), Counter()
        query = "SELECT f.*, b.min_e, b.max_e, b.min_n, b.max_n FROM front f JOIN front_bbox b USING(id)"
        for row in db.execute(query):
            attrs = json.loads(row["attributes"])
            shape = sh.from_wkb(row["geometry"])
            role, kind = row["role"], row["kind"]
            require(re.fullmatch(r"[nwr][1-9]\d*", row["uid"]) is not None, "Invalid internal OSM object key")
            require(kind in KINDS and (row["subtype"], kind) in SUBTYPES, "Invalid shopfront category")
            require(not shape.is_empty and shape.is_valid and all(map(math.isfinite, shape.bounds)),
                    "Invalid mapped geometry")
            require((shape.geom_type == "Point") if role == "point"
                    else (shape.geom_type in {"Polygon", "MultiPolygon"}), "Geometry role mismatch")
            require(shape.covers(sh.Point(row["anchor_e"], row["anchor_n"])), "Anchor outside mapped geometry")
            w, s, e, n = shape.bounds
            require(row["min_e"] <= w <= e <= row["max_e"] and row["min_n"] <= s <= n <= row["max_n"],
                    "R-tree bounds exclude some geometry")
            roles[role] += 1
            kinds[kind] += 1
            attr_counts.update(attrs.keys())
            physical(attrs, shape)
        coverage = [dict(row) for row in db.execute("""
            SELECT source_region AS region, kind, role, count(*) AS count
            FROM front GROUP BY source_region, kind, role ORDER BY source_region, kind, role
        """)]
    require(sum(x["count"] for x in coverage) == total == sum(roles.values()), "Feature audit count mismatch")
    require(len({x["region"] for x in coverage}) == 49, "Incomplete regional coverage")
    return {"sources": source_count, "counts": counts, "roles": dict(roles), "kinds": dict(kinds),
            "attributes": dict(attr_counts), "coverage": coverage, "local": local_audit(path)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalogue", type=Path)
    parser.add_argument("--audit", required=True, type=Path)
    args = parser.parse_args()
    report = audit(args.catalogue)
    with tempfile.TemporaryDirectory(dir=args.audit.parent, prefix=".audit-") as folder:
        partial = Path(folder) / "audit.json"
        partial.write_text(json.dumps(report, indent=2, sort_keys=True, ensure_ascii=False) + "\n", encoding="utf-8")
        os.replace(partial, args.audit)
    print(json.dumps({k: v for k, v in report.items() if k != "coverage"}, ensure_ascii=False), flush=True)


if __name__ == "__main__":
    main()
