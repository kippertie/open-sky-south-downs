"""Audit cached GeoTIFF headers and measure valid terrain and paired surface coverage."""
import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path

import numpy as np
import rasterio
from rasterio.features import bounds as geometry_bounds, geometry_mask
from rasterio.transform import from_origin
from rasterio.vrt import WarpedVRT
from shapely.geometry import LineString

from collect import CORRIDORS, GRID, PRIORITY

SPACING = 25


def overlaps(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def pair_id(entry):
    filename = entry["key"].rsplit("/", 1)[-1]
    return (entry["dataset"], filename.split("_", 1)[0], entry["native_metre"])


def header_issues(cache, records):
    issues = []
    for item in records:
        path = cache / item["path"]
        try:
            if path.stat().st_size != item["bytes"]:
                issues.append([item["path"], "Unexpected file size"])
            with rasterio.open(path) as src:
                if src.crs != GRID or src.count != 1 or src.dtypes[0] != "float32":
                    issues.append([item["path"], "Unexpected GeoTIFF CRS or band type"])
                if list(src.bounds) != item["bounds"] or list(src.shape) != item["shape"]:
                    issues.append([item["path"], "Footprint or dimensions differ from the GeoTIFF header"])
        except OSError as error:
            issues.append([item["path"], str(error)])
    return issues


def coverage(cache, records, name, x, y, radius):
    west, south, east, north = (x - radius, y - radius, x + radius, y + radius)
    dimension = (radius * 2) // SPACING
    centre = dimension // 2
    transform = from_origin(west, north, SPACING, SPACING)
    reference = np.arange(dimension) * SPACING + SPACING / 2 - radius
    circle = np.square(reference[:, None]) + np.square(reference) < radius ** 2

    groups = defaultdict(list)
    for item in records:
        if overlaps(item["bounds"], (west, south, east, north)):
            groups[pair_id(item)].append(item)

    totals = {kind: np.zeros(circle.shape, dtype=np.bool_) for kind in ("dtm", "dsm", "paired")}
    fine = np.zeros(circle.shape, dtype=np.bool_)
    centre_sources = {"dtm": [], "dsm": []}
    for group in groups.values():
        masks = {kind: np.zeros(circle.shape, dtype=np.bool_) for kind in ("dtm", "dsm")}
        for item in group:
            with rasterio.open(cache / item["path"]) as src:
                with WarpedVRT(
                    src, crs=GRID, transform=transform, width=dimension, height=dimension, nodata=-9999.0,
                ) as vrt:
                    values = vrt.read(1, masked=True)
                    valid = ~np.ma.getmaskarray(values) & np.isfinite(values.data)
                    masks[item["kind"]] |= valid
                    if item["kind"] == "dtm" and item["metre"] < 1.1:
                        fine |= valid
                    # Read the exact requested point separately from the coverage pixel.
                    sample = next(src.sample([(x, y)], masked=True))[0]
                    if (not np.ma.is_masked(sample) and np.isfinite(sample)
                            and item["bounds"][0] <= x < item["bounds"][2]
                            and item["bounds"][1] <= y < item["bounds"][3]):
                        centre_sources[item["kind"]].append([
                            item["dataset"], item["metre"], round(float(sample), 2),
                        ])
        totals["dtm"] |= masks["dtm"]
        totals["dsm"] |= masks["dsm"]
        totals["paired"] |= masks["dtm"] & masks["dsm"]

    def fraction(mask):
        return round(float(np.count_nonzero(mask & circle) / np.count_nonzero(circle)), 4)

    return {
        "site": name,
        "radius_m": radius,
        "dtm_coverage": fraction(totals["dtm"]),
        "native_dtm_coverage": fraction(fine),
        "dsm_coverage": fraction(totals["dsm"]),
        "paired_coverage": fraction(totals["paired"]),
        "paired_at_nearest_grid_centre": bool(totals["paired"][centre, centre]),
        "centre_sources": centre_sources,
    }


def scotland_coverage(cache, records, countries):
    polygon = next(
        feature["geometry"] for feature in countries["features"]
        if feature["properties"]["CTRY24CD"] == "S92000003"
    )
    if countries["crs"]["properties"]["name"] != "EPSG:27700":
        raise ValueError("Expected ONS country boundaries in EPSG:27700")
    spacing = 100
    west, south, east, north = geometry_bounds(polygon)
    west, south = (math.floor(value / spacing) * spacing for value in (west, south))
    east, north = (math.ceil(value / spacing) * spacing for value in (east, north))
    shape = ((north - south) // spacing, (east - west) // spacing)
    boundary = geometry_mask(
        [polygon], out_shape=shape, transform=from_origin(west, north, spacing, spacing), invert=True,
    )
    totals = {kind: np.zeros(shape, dtype=np.bool_) for kind in ("dtm", "dsm", "paired", "native_dtm")}
    groups = defaultdict(list)
    for item in records:
        groups[pair_id(item)].append(item)
    for items in groups.values():
        left = min(item["bounds"][0] for item in items)
        bottom = min(item["bounds"][1] for item in items)
        right = max(item["bounds"][2] for item in items)
        top = max(item["bounds"][3] for item in items)
        c0 = max(0, math.floor((left - west) / spacing))
        c1 = min(shape[1], math.ceil((right - west) / spacing))
        r0 = max(0, math.floor((north - top) / spacing))
        r1 = min(shape[0], math.ceil((north - bottom) / spacing))
        if c1 <= c0 or r1 <= r0:
            continue
        transform = from_origin(west + c0 * spacing, north - r0 * spacing, spacing, spacing)
        masks = {kind: np.zeros((r1 - r0, c1 - c0), dtype=np.bool_) for kind in ("dtm", "dsm")}
        for item in items:
            with rasterio.open(cache / item["path"]) as src:
                with WarpedVRT(
                    src, crs=GRID, transform=transform, width=c1 - c0, height=r1 - r0, nodata=-9999.0,
                ) as vrt:
                    valid = vrt.read_masks(1) != 0
                    masks[item["kind"]] |= valid
                    if item["kind"] == "dtm" and item["metre"] < 1.1:
                        totals["native_dtm"][r0:r1, c0:c1] |= valid
        totals["dtm"][r0:r1, c0:c1] |= masks["dtm"]
        totals["dsm"][r0:r1, c0:c1] |= masks["dsm"]
        totals["paired"][r0:r1, c0:c1] |= masks["dtm"] & masks["dsm"]
    cells = np.count_nonzero(boundary)
    totals["overview_only_dtm"] = totals["dtm"] & ~totals["native_dtm"]
    corridors = {}
    radius = 12000
    for name, points in CORRIDORS.items():
        corridor = LineString(points).buffer(radius)
        left, bottom, right, top = corridor.bounds
        c0 = max(0, math.floor((left - west) / spacing))
        c1 = min(shape[1], math.ceil((right - west) / spacing))
        r0 = max(0, math.floor((north - top) / spacing))
        r1 = min(shape[0], math.ceil((north - bottom) / spacing))
        crop = np.s_[r0:r1, c0:c1]
        in_area = geometry_mask(
            [corridor], out_shape=(r1-r0, c1-c0), invert=True,
            transform=from_origin(west + c0 * spacing, north - r0 * spacing, spacing, spacing),
        ) & boundary[crop]
        in_count = np.count_nonzero(in_area)
        corridors[name] = {
            "radius_m": radius,
            "area_km2": in_count * spacing**2 / 1e6,
            "percent": {kind: round(100 * np.count_nonzero(mask[crop] & in_area) / in_count, 2)
                        for kind, mask in totals.items()},
        }
    return {
        "spacing_m": spacing,
        "boundary_km2": cells * spacing**2 / 1e6,
        "area_km2": {kind: round(np.count_nonzero(mask & boundary) * spacing**2 / 1e6, 2)
                     for kind, mask in totals.items()},
        "percent": {kind: round(100 * np.count_nonzero(mask & boundary) / cells, 2)
                    for kind, mask in totals.items()},
        "corridors": corridors,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--headers", action="store_true", help="Reopen and check all indexed rasters")
    parser.add_argument("--countries", type=Path, help="Measure coverage across the ONS country boundary")
    args = parser.parse_args()
    records = json.loads((args.cache / "footprints.json").read_text())
    count = Counter(f"{item['path'].split('/', 1)[0]} {item['kind']}" for item in records)
    datasets = Counter(item["dataset"] for item in records)
    issues = header_issues(args.cache, records) if args.headers else None
    report = {
        "assets": count,
        "datasets": datasets,
        "bytes": sum(item["bytes"] for item in records),
        "header_issues": issues,
        "sites": [coverage(args.cache, records, *site) for site in PRIORITY],
    }
    if args.countries:
        report["scotland"] = scotland_coverage(args.cache, records, json.loads(args.countries.read_text()))
    print(json.dumps(report, indent=2))
    if issues:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
