"""Read small, paired farm-site observations from existing local Atlas data."""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
from collections import OrderedDict
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import shapely as sh
from shapely.strtree import STRtree

from atlas.monuments.trailer.survey import Surveys
from atlas.towns.catalogue import connect as connect_towns, iter_bbox

GRID_E, GRID_N, STEP = 64000, -4200, 12000


def _tile(x, y):
    return (GRID_E + math.floor((x - GRID_E) / STEP) * STEP,
            GRID_N + math.floor((y - GRID_N) / STEP) * STEP)


def _identifier(category, geometry):
    return hashlib.sha256(category.encode("ascii") + b"\0" + sh.to_wkb(geometry)).hexdigest()[:24]


def _terrain_ground(ground, cache, x, y):
    """Sample existing Native pack or 5 m terrain without legacy fallbacks."""
    from atlas.monuments.airfields.ground import cell_floor
    from atlas.terrain import path as terrain_path
    px, py = cell_floor(x, y)
    page = ground.page(px, py)
    native_value = None
    if page is not None:
        # Native pages contain 601 nodes over a 600 m square: the grid step
        # is one metre. Only the vegetation layer is a 2 m raster.
        u, v = x - px, y - py
        i, j = min(599, max(0, int(u))), min(599, max(0, int(v)))
        a, b = u - i, v - j
        raw = page[j:j+2, i:i+2]
        z = raw.astype("f8") * .025 - 100.
        if np.all(raw > 0):
            value = (1-b) * ((1-a)*z[0,0] + a*z[0,1]) + b*((1-a)*z[1,0] + a*z[1,1])
            native_value = float(value)
            # Match Ground.labelled's link-aware taper at an unjoined page
            # edge. Some legacy panels are absent locally, so keep the
            # decoded Native sample if its coarse fallback is unavailable.
            try:
                project_value, project_label = ground.labelled(x, y)
                if project_label in ("native", "native_seam"):
                    native_value = float(project_value)
                elif project_label == "native_void":
                    native_value = None
            except FileNotFoundError:
                pass
    bx, by = (64000 + math.floor((x - 64000) / 12000) * 12000,
              -4200 + math.floor((y + 4200) / 12000) * 12000)
    path = terrain_path(bx, by)
    if path.is_file():
        grid = np.memmap(path, dtype="<i2", mode="r", shape=(2, 2400, 2400))[0]
        u, v = (x - bx) / 5. - .5, (y - by) / 5. - .5
        i, j = min(2398, max(0, int(u))), min(2398, max(0, int(v)))
        a, b = u - i, v - j
        z = grid[j:j+2, i:i+2].astype("f8") * .05
        if np.all(z > -1500.):
            value = (1-b) * ((1-a)*z[0,0] + a*z[0,1]) + b*((1-a)*z[1,0] + a*z[1,1])
            terrain_value = float(value)
            if native_value is not None:
                difference = abs(native_value - terrain_value)
                if difference > 2.5:
                    return terrain_value, "terrain_5m_native_mismatch", round(difference, 2)
                return native_value, "native_pack", round(difference, 2)
            return terrain_value, "terrain_5m", None
    if native_value is not None:
        return native_value, "native_pack", None
    return None, "unavailable", None


def _native_regression(ground, cache):
    """Guard one-metre Native indexing against the project reader."""
    checked = []
    for e, n in ((410708.1, 217640.6), (300974.5, 227891.8), (410203.1, 217640.6)):
        direct, source, _ = _terrain_ground(ground, cache, e, n)
        reference, label = ground.labelled(e, n)
        if source != "native_pack" or label not in ("native", "native_seam"):
            raise AssertionError("Native regression point no longer resolves to Native ground")
        difference = abs(direct - reference)
        if difference > .03:
            raise AssertionError(f"Native reader disagrees with Ground.labelled by {difference:.3f} m")
        checked.append({"bng": [e, n], "ground_m": round(direct, 3), "source": source,
                        "project_label": label, "difference_m": round(difference, 4)})
    return checked


def _region_samples(candidates, audit, include_all=False):
    if include_all:
        return candidates
    coords = []
    for group in audit.get("example_bng_by_region", {}).values():
        for e, n, category in group.get("recommended", []):
            coords.append((e, n, category))
    selected = []
    used = set()
    for e, n, category in coords:
        best, distance = None, math.inf
        for row in candidates:
            if row["category"] != category:
                continue
            c = row["geometry"].centroid
            d = math.hypot(c.x - e, c.y - n)
            if d < distance:
                best, distance = row, d
        if best is not None and distance < 2 and best["candidate_id"] not in used:
            selected.append(best); used.add(best["candidate_id"])
    return selected


def _plane(points, heights, reference=None):
    if len(points) < 8:
        return None
    x, y = points[:, 0], points[:, 1]
    design = np.column_stack((np.ones(len(x)), x - np.median(x), y - np.median(y)))
    beta = np.linalg.lstsq(design, heights, rcond=None)[0]
    residual = heights - design @ beta
    med = np.median(residual)
    mad = 1.4826 * np.median(np.abs(residual - med))
    if mad > 0:
        keep = np.abs(residual - med) <= max(.8, 3.5 * mad)
        if keep.sum() >= 8 and keep.sum() < len(keep):
            beta = np.linalg.lstsq(design[keep], heights[keep], rcond=None)[0]
    grade = 100. * math.hypot(float(beta[1]), float(beta[2]))
    intercept = float(beta[0])
    if reference is not None:
        intercept += float(beta[1]) * (float(reference[0]) - float(np.median(x)))
        intercept += float(beta[2]) * (float(reference[1]) - float(np.median(y)))
    return intercept, grade, float(math.degrees(math.atan2(beta[1], beta[2])) % 360.)


def _paired_summary(patch, row):
    g = row["geometry"]
    # A point installation has no attested footprint; use a six-metre circle
    # solely as a sampling window. The emitted geometry remains the original point.
    sample_geom = g if g.geom_type in ("Polygon", "MultiPolygon") else g.buffer(6.)
    collar = sample_geom.buffer(8.).difference(sample_geom.buffer(2.))
    rows, cols = patch.ground.shape
    rr, cc = np.indices((rows, cols))
    e = patch.transform.c + patch.transform.a * (cc + .5)
    n = patch.transform.f + patch.transform.e * (rr + .5)
    inside = sh.contains_xy(sample_geom, e, n)
    collar_mask = sh.contains_xy(collar, e, n)
    paired = np.isfinite(patch.ground) & np.isfinite(patch.canopy)
    terrain_inside = paired & inside
    terrain_collar = np.isfinite(patch.ground) & collar_mask
    pts = np.column_stack((e[terrain_collar], n[terrain_collar]))
    fit = _plane(pts, patch.ground[terrain_collar], (g.centroid.x, g.centroid.y))
    if fit is None:
        centre_ground = float(np.nanmedian(patch.ground[terrain_inside])) if terrain_inside.any() else None
        collar_grade = None
    else:
        centre_ground, collar_grade, _ = fit
    rel = patch.canopy[terrain_inside]
    ground = patch.ground[terrain_inside]
    finite_geom = inside.sum()
    paired_fraction = float(terrain_inside.sum() / max(1, finite_geom))
    collar_fraction = float(terrain_collar.sum() / max(1, collar_mask.sum()))
    surface = {"peak_height_m": None, "peak_height_source": None}
    source = patch.pair.source
    semantics = "paired_DSM_minus_DTM" if source.startswith(("UKCEH", "DataMapWales", "Scottish LiDAR")) else "first_return_minus_DTM"
    footprint_supported = g.geom_type in ("Polygon", "MultiPolygon")
    if len(rel):
        peak = round(float(np.quantile(rel, .99)), 2)
        surface = {
            "surface_p50_m": round(float(np.quantile(rel, .50)), 2),
            "surface_p95_m": round(float(np.quantile(rel, .95)), 2),
            "surface_p99_m": peak,
            "surface_peak_m": peak,
            "peak_height_m": peak if footprint_supported and semantics == "paired_DSM_minus_DTM" and len(rel) >= 6 and paired_fraction >= .4 and peak >= .75 else None,
            "peak_height_source": "paired_DSM_minus_DTM" if footprint_supported and semantics == "paired_DSM_minus_DTM" and len(rel) >= 6 and paired_fraction >= .4 and peak >= .75 else None,
        }
    inner_fit = _plane(np.column_stack((e[terrain_inside], n[terrain_inside])), ground)
    if paired_fraction >= .85 and collar_fraction >= .7 and len(rel) >= 16:
        reliability = "strong"
    elif paired_fraction >= .4 and len(rel) >= 6:
        reliability = "partial"
    elif len(rel):
        reliability = "weak"
    else:
        reliability = "no_paired_cells"
    return {
        "pair_source": source, "pair_cell_m": round(patch.spacing, 3),
        "surface_semantics": semantics,
        "surface_sample_support": "mapped_footprint" if footprint_supported else "6m_point_context_proxy",
        "paired_cells_in_footprint": int(len(rel)),
        "paired_coverage_fraction": round(paired_fraction, 3),
        "ground_collar_coverage_fraction": round(collar_fraction, 3),
        "terrain_ground_m": None if centre_ground is None else round(centre_ground, 2),
        "terrain_ground_interior_p10_m": round(float(np.quantile(ground, .10)), 2) if len(ground) else None,
        "terrain_ground_interior_p90_m": round(float(np.quantile(ground, .90)), 2) if len(ground) else None,
        "peak_height_m": None, "peak_height_source": None,
        "interior_grade_percent": round(inner_fit[1], 2) if inner_fit else None,
        "collar_grade_percent": round(collar_grade, 2) if collar_grade is not None else None,
        "reliability": reliability, **surface,
    }


def _roads(layers_path, tile_cache, geometry):
    e, n = geometry.centroid.x, geometry.centroid.y
    origins = {_tile(e + de, n + dn) for de in (-100, 0, 100) for dn in (-100, 0, 100)}
    def load(origin):
        if origin in tile_cache:
            tile_cache.move_to_end(origin)
            return
        from bake.maps import read
        db, _ = read(Path(layers_path), *origin)
        lines, radii, codes = [], [], []
        default = [0, 5.9, 4.95, 4.3, 3.55, 3.15, 2.82, 2.95, 1.98, 1.54, 1.7, 1.27, .9, .81, 1.13, .78, 1.85, 3.3, 3.2, 2.95]
        for code in range(1, 20):
            if code not in db:
                continue
            geom, _, flags, widths = db[code]
            use = (flags & 2) == 0
            for line, width in zip(geom[use], widths[use]):
                radius = float(np.clip(.5 * width, default[code] * .45, default[code] * 3) if .3 < width < 100 else default[code])
                lines.append(line); radii.append(radius); codes.append(code)
        if 76 in db:
            geom, _, _, widths = db[76]
            for line, width in zip(geom, widths):
                lines.append(line); radii.append(float(width)); codes.append(76)
        if len(tile_cache) >= 12:
            tile_cache.popitem(last=False)
        tile_cache[origin] = (lines, np.asarray(radii), np.asarray(codes, dtype="u1"))
    d = []
    search = geometry.buffer(80.)
    for origin in origins:
        load(origin)
        lines, radii, codes = tile_cache[origin]
        if not lines:
            continue
        ix = STRtree(lines).query(search, predicate="intersects")
        for j in ix:
            j = int(j)
            d.append((geometry.distance(lines[j]) - radii[j], int(codes[j])))
    if not d:
        return None, None
    gap, code = min(d)
    return max(0., float(gap)), code


def _walls(db, bounds):
    return [f.geometry for f in iter_bbox(db, bounds, include_settlements=False) if f.kind == "wall"]


def build(cache, output, *, layers=None, catalogue=None, include_all=False):
    cache = Path(cache)
    catalogue = Path(catalogue or cache / "monuments" / "silage_sites" / "candidates.json")
    layer_dir = Path(layers or cache.parent / "layers")
    source = json.loads(catalogue.read_text())
    candidates = []
    for raw in source["candidates"]:
        geom = sh.from_wkb(bytes.fromhex(raw["geometry_wkb"]))
        item = {"candidate_id": _identifier(raw["category"], geom), "category": raw["category"], "geometry": geom}
        candidates.append(item)
    audit_path = catalogue.with_name("audit.json")
    audit = json.loads(audit_path.read_text()) if audit_path.is_file() else {}
    selected = _region_samples(candidates, audit, include_all)
    # 1 km cells bound each paired-raster window to at most roughly 1 km²;
    # all features in a cell share the same read and wall/road context query.
    groups = defaultdict(list)
    for row in selected:
        c = row["geometry"].centroid
        groups[(math.floor(c.x / 1000), math.floor(c.y / 1000))].append(row)
    native_roots = (cache.parent / "pack" / "Ridges", cache / "native" / "pack")
    from atlas.monuments.airfields.ground import Ground
    records = []
    counters = Counter()
    tile_roads = OrderedDict()
    as_ground = Ground(native_roots)
    native_check = _native_regression(as_ground, cache)
    with Surveys(cache) as surveys:
        town_db = connect_towns(cache / "towns" / "towns.sqlite3")
        try:
            for (gx, gy), rows in sorted(groups.items()):
                l = min(row["geometry"].bounds[0] for row in rows) - 30
                b = min(row["geometry"].bounds[1] for row in rows) - 30
                r = max(row["geometry"].bounds[2] for row in rows) + 30
                t = max(row["geometry"].bounds[3] for row in rows) + 30
                if (r - l) * (t - b) > 1_800_000:
                    counters["oversized_cluster_window"] += len(rows)
                    continue
                patches = list(surveys.iter_patches((l, b, r, t)))
                walls = _walls(town_db, (l - 30, b - 30, r + 30, t + 30))
                wall_tree = STRtree(walls) if walls else None
                for row in rows:
                    geom = row["geometry"]
                    c = geom.centroid
                    base, base_source, base_difference = _terrain_ground(as_ground, cache, c.x, c.y)
                    road_gap, road_code = _roads(layer_dir, tile_roads, geom)
                    wall_distance = None
                    if wall_tree is not None:
                        ix = wall_tree.query(geom.buffer(60), predicate="intersects")
                        if len(ix):
                            wall_distance = min(float(geom.distance(walls[int(j)])) for j in ix)
                    item = {"candidate_id": row["candidate_id"], "category": row["category"],
                            "bng": [round(c.x, 1), round(c.y, 1)],
                            "atlas_ground_m": None if base is None else round(base, 2), "atlas_ground_source": base_source,
                            "native_5m_difference_m": base_difference,
                            "road_clearance_m": None if road_gap is None else round(road_gap, 2),
                            "nearest_road_class": road_code,
                            "wall_distance_m": None if wall_distance is None else round(wall_distance, 2),
                            "road_exclusion": road_gap is not None and road_gap <= .1,
                            "wall_exclusion": wall_distance is not None and wall_distance <= .5,
                            "near_road_review": road_gap is not None and road_gap <= 3.,
                            "near_wall_review": wall_distance is not None and wall_distance <= 3.}
                    summaries = []
                    for patch in patches:
                        pb = patch.bounds
                        gb = geom.bounds
                        if pb[0] > gb[0] or pb[1] > gb[1] or pb[2] < gb[2] or pb[3] < gb[3]:
                            continue
                        summaries.append(_paired_summary(patch, row))
                    if summaries:
                        rank = {"strong": 3, "partial": 2, "weak": 1, "no_paired_cells": 0}
                        item.update(max(summaries, key=lambda q: (rank.get(q["reliability"], 0), q["paired_cells_in_footprint"])))
                    else:
                        item.update({"pair_source": None, "pair_cell_m": None,
                                     "surface_semantics": None, "paired_cells_in_footprint": 0,
                                     "surface_sample_support": None,
                                     "paired_coverage_fraction": 0., "peak_height_m": None,
                                     "peak_height_source": None, "reliability": "atlas_ground_only"})
                    paired_ground = item.get("terrain_ground_m")
                    collar_fraction = item.get("ground_collar_coverage_fraction", 0.)
                    if paired_ground is not None and collar_fraction >= .70:
                        item["ground_m"] = paired_ground
                        item["ground_source"] = "paired_DTM_collar"
                    else:
                        item["ground_m"] = item["atlas_ground_m"]
                        item["ground_source"] = item["atlas_ground_source"]
                    item["atlas_ground_pair_difference_m"] = (
                        None if paired_ground is None or item["atlas_ground_m"] is None
                        else round(abs(paired_ground - item["atlas_ground_m"]), 2))
                    item["atlas_ground_pair_mismatch"] = (
                        item["atlas_ground_pair_difference_m"] is not None and
                        item["atlas_ground_pair_difference_m"] > 2.5)
                    records.append(item)
                    counters[item["reliability"]] += 1
        finally:
            town_db.close()

    records.sort(key=lambda x: x["candidate_id"])
    audit_out = {
        "version": 1, "crs": "EPSG:27700", "vertical_datum": "metres ODN",
        "candidate_count": len(selected), "observations": len(records), "by_reliability": dict(counters),
        "excluded_near_road": sum(x["road_exclusion"] for x in records),
        "excluded_near_wall": sum(x["wall_exclusion"] for x in records),
        "native_5m_mismatches": sum(x["atlas_ground_source"] == "terrain_5m_native_mismatch" for x in records),
        "paired_ground_checks": sum(x["atlas_ground_pair_difference_m"] is not None for x in records),
        "atlas_paired_ground_mismatches": sum(x["atlas_ground_pair_mismatch"] for x in records),
        "selected_ground_sources": dict(Counter(x["ground_source"] for x in records)),
        "native_reader_regression": native_check,
        "near_road_review": sum(x["near_road_review"] for x in records),
        "near_wall_review": sum(x["near_wall_review"] for x in records),
        "surface_policy": "A paired DTM/DSM is summarized only inside the mapped feature footprint. The reported feature peak is the within-footprint 99th percentile of DSM minus DTM, not the raw maximum; values below 0.75 m are left unset. Point-only and Environment Agency first-return samples are context only and are not called DSM.",
        "ground_policy": "Native pages decode as 601 one-metre nodes over 600 m and pass a Ground.labelled regression check. Where a 5 m terrain tile also exists, a difference above 2.5 m uses the 5 m sample and records the discrepancy; smaller differences retain Native. Paired DTM ground uses a robust external collar plane evaluated at the site centroid, with interior p10/p90 and grade retained to expose sloping ground and voids. Atlas-versus-paired differences above 2.5 m are review flags, not automatic failures; these can arise on sloping mapped bunkers.",
        "aggregate_overlap_footprint_policy": "Keep an exact mapped polygon for any future aggregate roof mask and add at most a 0.35 m raster-edge tolerance. Do not suppress the whole aggregate roof plan. Point-only installations have no safe footprint mask until a mapped polygon or paired surface support establishes one.",
        "road_wall_policy": "Road and wall proximity are review flags, not automatic drop rules, except a candidate whose mapped footprint intersects the decoded road corridor or lies within 0.5 m of a mapped wall is marked exclusion for renderer review. Missing context remains null.",
    }
    output = Path(output); output.mkdir(parents=True, exist_ok=True)
    (output / "observations.json").write_text(json.dumps({"version": 1, "records": records}, separators=(",", ":")) + "\n")
    (output / "observation_audit.json").write_text(json.dumps(audit_out, indent=2, sort_keys=True) + "\n")
    return audit_out


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--cache", type=Path, default=Path(os.environ.get("XC_CACHE", "cache")))
    p.add_argument("--layers", type=Path)
    p.add_argument("--catalogue", type=Path)
    p.add_argument("--out", type=Path)
    p.add_argument("--all", action="store_true", help="observe every catalogue candidate instead of the regional audit examples")
    a = p.parse_args()
    out = a.out or a.cache / "monuments" / "silage_sites"
    print(json.dumps(build(a.cache, out, layers=a.layers, catalogue=a.catalogue, include_all=a.all), sort_keys=True))


if __name__ == "__main__":
    main()
