"""Build and audit a local, anonymous agriculture scenery catalogue."""
from __future__ import annotations

import argparse
import json
import math
import os
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import shapely as sh
from shapely.strtree import STRtree

from atlas.houses.agriculture import read as read_agriculture
from atlas.houses.decorate import plans, rectangles
from atlas.towns.catalogue import connect as connect_towns, iter_bbox

GRID_E, GRID_N, STEP = 64000, -4200, 12000
REGIONS = {
    "Lasham": (472000, 141000), "South Downs": (560000, 102000),
    "Wight": (451000, 85000), "Corfe": (379000, 78000),
    "Cotswolds": (410000, 224000), "Talgarth": (300000, 230000),
    "Denbigh": (305000, 362000), "Scotland": (355000, 790000),
}
BBOX = (64000, -4200, 711500, 1015300)


def _centre(g):
    return g.centroid


def _dimensions(g):
    if g.geom_type not in ("Polygon", "MultiPolygon") or g.is_empty:
        return None
    r = g.minimum_rotated_rectangle
    cs = list(r.exterior.coords)[:4]
    lengths = [math.hypot(cs[(i + 1) % 4][0] - cs[i][0], cs[(i + 1) % 4][1] - cs[i][1]) for i in range(4)]
    positive = sorted((v for v in lengths if v > 0), reverse=True)
    if len(positive) < 2:
        return None
    # Each side length occurs twice. The second largest is the long
    # side again, which would turn a long narrow clamp into a square.
    return [round(positive[0], 2), round(positive[-1], 2)]


def _grid_name(x, y):
    return (GRID_E + math.floor((x - GRID_E) / STEP) * STEP,
            GRID_N + math.floor((y - GRID_N) / STEP) * STEP)


def _roof_plans(rows, houses):
    """Return active home plans and aggregate roof plans near candidates."""
    wanted = set()
    for row in rows:
        g = row["geometry"]
        if g.is_empty:
            continue
        l, b, r, t = g.bounds
        x0, y0 = _grid_name(l, b)
        x1, y1 = _grid_name(r, t)
        for y in range(y0 - STEP, y1 + STEP + 1, STEP):
            for x in range(x0 - STEP, x1 + STEP + 1, STEP):
                wanted.add((x, y))
    homes, aggregate = [], []
    candidate_geoms = [row["geometry"] for row in rows]
    candidate_tree = STRtree(candidate_geoms) if candidate_geoms else None
    for x, y in sorted(wanted):
        path = houses / f"{x}_{y}.roof"
        if not path.is_file():
            continue
        try:
            a = plans(path.read_bytes(), False)[2]
        except (ValueError, AssertionError, struct.error):
            continue
        if len(a) and candidate_tree is not None:
            # First get candidate bounds for this tile, then cull roof plans
            # with a vectorized bounding-circle test. Do not make a Shapely
            # buffer or query per roof record.
            tile = sh.box(x - 120, y - 120, x + STEP + 120, y + STEP + 120)
            local_ix = candidate_tree.query(tile, predicate="intersects")
            if not len(local_ix):
                continue
            cb = sh.bounds(np.asarray(candidate_geoms, dtype=object)[local_ix])
            span = .51 * np.hypot(a[:, 3], a[:, 4])
            px, py = a[:, 0], a[:, 1]
            keep = ((px[:, None] + span[:, None] >= cb[None, :, 0]) &
                    (px[:, None] - span[:, None] <= cb[None, :, 2]) &
                    (py[:, None] + span[:, None] >= cb[None, :, 1]) &
                    (py[:, None] - span[:, None] <= cb[None, :, 3])).any(axis=1)
            near = a[keep]
            if len(near):
                use = near[:, 5].astype("u1")
                active = near[np.isin(use, (0, 7))]
                other = near[~np.isin(use, (0, 7))]
                if len(active): homes.extend(rectangles(active))
                if len(other): aggregate.extend(rectangles(other))
    return homes, aggregate


def _town_conflicts(db, candidates):
    if not candidates:
        return [False] * 0
    l = min(g.bounds[0] for g in candidates); b = min(g.bounds[1] for g in candidates)
    r = max(g.bounds[2] for g in candidates); t = max(g.bounds[3] for g in candidates)
    landmarks = [f for f in iter_bbox(db, (l - 20, b - 20, r + 20, t + 20), include_settlements=False)
                 if f.kind in ("silo", "storage_tank", "gasometer") and f.footprint is not None]
    geoms = [f.footprint for f in landmarks]
    tree = STRtree(geoms) if geoms else None
    result = []
    for g in candidates:
        hits = [] if tree is None else tree.query(g, predicate="intersects").tolist()
        duplicate = False
        for j in hits:
            q = geoms[int(j)]
            a = sh.area(sh.intersection(g, q))
            if a >= max(1.0, .36 * sh.area(g)) and a >= max(1.0, .2 * sh.area(q)):
                duplicate = True
                break
        result.append(duplicate)
    return result


def build(agriculture_db, towns_db, houses_dir, output):
    """Create candidates.json and audit.json from local indexes and roof plans."""
    raw = read_agriculture(*BBOX, kinds=("building", "installation"), path=agriculture_db)
    farmyards = read_agriculture(*BBOX, kinds="farmyard", path=agriculture_db)
    farmgeoms = [x["geometry"] for x in farmyards if x["geometry"].geom_type in ("Polygon", "MultiPolygon")]
    farmtree = STRtree(farmgeoms) if farmgeoms else None

    accepted, rejected = [], Counter()
    target_rows = 0
    for row in raw:
        kind, subtype, g, attrs = row["kind"], row["subtype"], row["geometry"], row["attributes"]
        if subtype == "man_made_bunker_silo" or subtype.endswith("_silage"):
            category = "silage_bunker"
        elif subtype == "silo" or subtype == "man_made_silo":
            category = "grain_silo"
        elif subtype == "man_made_storage_tank":
            if attrs.get("building_use") in ("slurry", "manure"):
                rejected["slurry_or_manure_tank"] += 1; continue
            category = "farm_tank"
        else:
            continue
        target_rows += 1
        if g.is_empty or not g.is_valid:
            g = sh.make_valid(g)
        area = sh.area(g) if g.geom_type in ("Polygon", "MultiPolygon") else 0.0
        # Keep points when they have farmyard context; mapped positions remain points.
        if g.geom_type not in ("Point", "Polygon", "MultiPolygon"):
            rejected["unsupported_geometry"] += 1; continue
        if area and ((category == "grain_silo" and area > 2200) or
                     (category == "farm_tank" and area > 10000) or
                     (category == "silage_bunker" and area > 6000)):
            rejected["implausible_footprint"] += 1; continue
        if category != "silage_bunker":
            if farmtree is None:
                rejected["outside_farmyard"] += 1; continue
            hits = farmtree.query(g, predicate="intersects").tolist()
            farm_context = False
            for j in hits:
                f = farmgeoms[int(j)]
                if area > 0 and sh.area(sh.intersection(g, f)) >= .35 * area:
                    farm_context = True; break
                if not area and f.covers(g):
                    farm_context = True; break
            if not farm_context:
                rejected["outside_farmyard"] += 1; continue
        accepted.append({"category": category, "geometry": g, "dimensions_m": _dimensions(g),
                         "height_m": attrs.get("height_m"), "area": area})

    # Remove overlapping duplicates that carry both a building and installation
    # tag, or duplicate registered footprints within the agricultural index.
    unique = []
    buckets = defaultdict(list)
    for item in sorted(accepted, key=lambda x: (x["category"], -x["area"])):
        g, area = item["geometry"], item["area"]
        l, b, r, t = g.bounds
        cells = [(ix, iy) for iy in range(math.floor(b / 64), math.floor(t / 64) + 1)
                 for ix in range(math.floor(l / 64), math.floor(r / 64) + 1)]
        duplicate = False
        nearby_ix = {j for cell in cells for j in buckets.get(cell, ())}
        for j in nearby_ix:
            old = unique[j]
            q = old["geometry"]
            if area and old["area"] and g.intersects(q):
                overlap = sh.area(sh.intersection(g, q))
                if overlap >= .88 * min(area, old["area"]):
                    duplicate = True; break
            elif not area and not old["area"] and g.equals(q):
                duplicate = True; break
        if duplicate:
            rejected["duplicate_agriculture_footprint"] += 1
        else:
            idx = len(unique)
            unique.append(item)
            for cell in cells:
                buckets[cell].append(idx)
    accepted = unique

    # Resolve true overlap with active home plans and current town silhouettes.
    home_geoms, aggregate_geoms = _roof_plans(accepted, Path(houses_dir))
    home_tree = STRtree(home_geoms) if home_geoms else None
    aggregate_tree = STRtree(aggregate_geoms) if aggregate_geoms else None
    town_db = connect_towns(towns_db)
    town_dupes = _town_conflicts(town_db, [x["geometry"] for x in accepted])
    town_db.close()

    records = []
    for i, item in enumerate(accepted):
        g, category = item["geometry"], item["category"]
        area = item["area"]
        conflict = []
        if town_dupes[i]:
            rejected["existing_town_silo_or_tank"] += 1
            continue
        if home_tree is not None:
            for j in home_tree.query(g, predicate="intersects").tolist():
                q = home_geoms[int(j)]
                inter = sh.area(sh.intersection(g, q)) if area else float(q.covers(g))
                if (area and inter >= max(2.0, .22 * area)) or (not area and inter):
                    rejected["active_housing_overlap"] += 1
                    conflict = ["overlaps active housing roof plan"]
                    break
                if inter > 0:
                    conflict.append("touches active housing roof plan")
            if conflict and conflict[0] == "overlaps active housing roof plan":
                continue
        # A general non-home roof plan is aggregate occupancy, not a reason to drop a mapped silo.
        if aggregate_tree is not None:
            for j in aggregate_tree.query(g, predicate="intersects").tolist():
                q = aggregate_geoms[int(j)]
                inter = sh.area(sh.intersection(g, q)) if area else float(q.covers(g))
                if (area and inter >= max(2.0, .12 * area)) or (not area and inter):
                    conflict.append("overlaps aggregate non-home roof plan; eligible for later mask")
                    break
        if home_tree is not None and not conflict:
            # General plans are deliberately not loaded here: the output records that future
            # masking may be needed when farm detail is integrated.
            pass
        pt = _centre(g)
        nearest = min(REGIONS, key=lambda k: math.hypot(pt.x - REGIONS[k][0], pt.y - REGIONS[k][1]))
        record = {"category": category, "geometry_wkb": sh.to_wkb(g, hex=True),
                  "dimensions_m": item["dimensions_m"], "height_m": item["height_m"],
                  "conflict_notes": conflict, "nearest_example_region": nearest}
        records.append(record)

    counts = Counter(x["category"] for x in records)
    examples = {}
    for key, (rx, ry) in REGIONS.items():
        nearby = []
        for x in records:
            g = sh.from_wkb(bytes.fromhex(x["geometry_wkb"]))
            c = _centre(g); distance = math.hypot(c.x - rx, c.y - ry)
            if distance <= 30000:
                nearby.append((distance, c.x, c.y, x["category"]))
        nearby.sort()
        chosen = []
        for distance, cx, cy, category in nearby:
            if any(math.hypot(cx - old[0], cy - old[1]) < 150 for old in chosen):
                continue
            chosen.append((cx, cy, category))
            if len(chosen) == 4:
                break
        examples[key] = {"within_30km": len(nearby),
                         "recommended": [[round(cx, 1), round(cy, 1), category]
                                         for cx, cy, category in chosen]}
    output = Path(output); output.mkdir(parents=True, exist_ok=True)
    payload = {"version": 1, "crs": "EPSG:27700", "candidates": records}
    (output / "candidates.json").write_text(json.dumps(payload, separators=(",", ":")) + "\n")
    audit = {"source_rows_scanned": len(raw), "target_rows_considered": target_rows,
             "eligible_candidates": len(records),
             "eligible_by_category": dict(counts), "rejected_by_reason": dict(rejected),
             "aggregate_roof_plan_overlap_candidates": sum(
                 any("aggregate non-home roof plan" in note for note in x["conflict_notes"])
                 for x in records),
             "example_bng_by_region": dict(examples),
             "height_policy": "height_m is present only when explicitly mapped; no terrain or inferred heights are supplied.",
             "overlap_policy": "Existing town silo/tank footprint matches and active housing overlaps are excluded. Generic plan occupancy is treated as aggregate overlap and is not an exclusion; farm-detail integration may mask that plan later.",
             "dimensions_policy": "Polygon dimensions are the major and minor sides of the minimum rotated rectangle; points have no invented dimensions."}
    (output / "audit.json").write_text(json.dumps(audit, indent=2, sort_keys=True) + "\n")
    return audit


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--agriculture-db", type=Path, required=True)
    p.add_argument("--towns-db", type=Path, required=True)
    p.add_argument("--houses", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    a = p.parse_args()
    print(json.dumps(build(a.agriculture_db, a.towns_db, a.houses, a.out), sort_keys=True))


if __name__ == "__main__":
    import struct
    main()
