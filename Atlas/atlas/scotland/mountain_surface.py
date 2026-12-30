"""Cache a separately indexed Copernicus surface model for Scottish lidar gaps."""
import argparse
import json
import math
from pathlib import Path

import numpy as np
import rasterio
from rasterio.crs import CRS
from rasterio.features import geometry_mask
from rasterio.transform import from_origin
from rasterio.warp import Resampling, reproject, transform_bounds
from rasterio.windows import from_bounds

from collect import GRID, NODATA, REMOTE, stats
from inventory import atomic_text

ENDPOINT = "https://copernicus-dem-30m.s3.eu-central-1.amazonaws.com/"
WGS84 = CRS.from_epsg(4326)
SPACING = 30
UPLAND_MINIMUM = 350
MAX_SURFACE_DIFFERENCE = 20
REGIONS = {
    "lochaber-great-glen": (176010, 746010, 270000, 833010),
    "cairngorms": (255000, 764010, 345000, 834000),
    "cheviots": (363000, 597000, 423000, 645000),
    "central-highlands": (208980, 798000, 337020, 912000),
    "northwest-highlands": (125010, 861000, 287010, 979020),
    "west-coast-and-isles": (83010, 676020, 216000, 867000),
    "outer-hebrides": (66000, 750000, 172020, 982020),
    "eastern-highlands": (312000, 674010, 430020, 909000),
    "southern-uplands": (180000, 532020, 379020, 713010),
}
CREDIT = (
    "produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and "
    "© Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS "
    "by the European Union and ESA; all rights reserved."
)


def source_tiles(bounds, included):
    west, _, _, north = bounds
    lon_min, lat_min, lon_max, lat_max = transform_bounds(GRID, WGS84, *bounds, densify_pts=21)
    height, width = included.shape
    for lat in range(math.floor(lat_min), math.ceil(lat_max)):
        for lon in range(math.floor(lon_min), math.ceil(lon_max)):
            left, bottom, right, top = transform_bounds(
                WGS84, GRID, lon, lat, lon + 1, lat + 1, densify_pts=21,
            )
            c0 = max(0, math.floor((left - west) / SPACING) - 1)
            c1 = min(width, math.ceil((right - west) / SPACING) + 1)
            r0 = max(0, math.floor((north - top) / SPACING) - 1)
            r1 = min(height, math.ceil((north - bottom) / SPACING) + 1)
            if c1 <= c0 or r1 <= r0 or not included[r0:r1, c0:c1].any():
                continue
            lat_name = f"{'N' if lat >= 0 else 'S'}{abs(lat):02d}"
            lon_name = f"{'E' if lon >= 0 else 'W'}{abs(lon):03d}"
            name = f"Copernicus_DSM_COG_10_{lat_name}_00_{lon_name}_00_DEM"
            yield ENDPOINT + f"{name}/{name}.tif"


def terrain_on_grid(shape, bounds, transform, terrain):
    west, south, east, north = bounds
    min_col, max_col = west // 50 - 1, math.ceil(east / 50) + 1
    min_row, max_row = south // 50 - 1, math.ceil(north / 50) + 1
    source_transform = from_origin(min_col * 50, max_row * 50, 50, 50)
    source = np.asarray(terrain[min_row:max_row, min_col:max_col][::-1])
    t50 = np.full(shape, NODATA, dtype=np.float32)
    reproject(
        source, t50, src_crs=GRID, src_transform=source_transform, dst_crs=GRID,
        dst_transform=transform, dst_nodata=NODATA, resampling=Resampling.bilinear,
    )
    return t50


def compare_t50(values, t50):
    report = {}
    for low, high in ((450, 800), (800, 1380)):
        valid = (values != NODATA) & (t50 >= low) & (t50 < high)
        sample = (values - t50)[valid]
        if sample.size:
            report[f"{low}-{high}m"] = {
                "cells": sample.size,
                "median_surface_minus_terrain_m": round(float(np.median(sample)), 2),
                "surface_minus_terrain_percentiles_m": [
                    round(float(val), 2) for val in np.percentile(sample, [5, 95])
                ],
            }
    return report


def reconcile_overlaps(values, bounds, cache, previous):
    for prior in previous:
        old_west, old_south, old_east, old_north = prior["bounds"]
        west, south, east, north = bounds
        left, bottom = max(west, old_west), max(south, old_south)
        right, top = min(east, old_east), min(north, old_north)
        if left >= right or bottom >= top:
            continue
        rows = slice((north - top) // SPACING, (north - bottom) // SPACING)
        columns = slice((left - west) // SPACING, (right - west) // SPACING)
        current = values[rows, columns]
        with rasterio.open(cache / prior["path"]) as src:
            old = src.read(1, window=from_bounds(left, bottom, right, top, src.transform))
        valid = old != NODATA
        current[valid] = old[valid]


def build(cache, scotland, terrain, reuse):
    output = cache / "mountain"
    output.mkdir(parents=True, exist_ok=True)
    records = []
    for name, bounds in REGIONS.items():
        west, south, east, north = bounds
        transform = from_origin(west, north, SPACING, SPACING)
        shape = ((north - south) // SPACING, (east - west) // SPACING)
        values = np.full(shape, NODATA, dtype=np.float32)
        t50 = terrain_on_grid(shape, bounds, transform, terrain)
        inside = geometry_mask([scotland], out_shape=shape, transform=transform, invert=True)
        included = inside & (t50 >= UPLAND_MINIMUM)
        urls = list(source_tiles(bounds, included))
        relative = f"mountain/{name}.tif"
        dst = cache / relative
        if reuse and dst.exists():
            with rasterio.open(dst) as src:
                if src.crs != GRID or src.transform != transform or src.shape != shape:
                    raise ValueError(f"Unexpected grid in cached Copernicus surface: {dst.name}")
                values = src.read(1)
        else:
            for url in urls:
                with rasterio.Env(**REMOTE):
                    with rasterio.open("/vsicurl/" + url) as src:
                        if src.crs.to_epsg() != 4326 or src.count != 1 or src.dtypes[0] != "float32":
                            raise ValueError(f"Unexpected Copernicus source format: {src.profile}")
                        reproject(
                            rasterio.band(src, 1), values, src_crs=WGS84, dst_crs=GRID,
                            dst_transform=transform, dst_nodata=NODATA, init_dest_nodata=False,
                            resampling=Resampling.bilinear,
                        )
        values[~included] = NODATA
        observed = int(np.count_nonzero(values != NODATA))
        eligible = int(np.count_nonzero(included))
        if eligible == 0 or observed < eligible * (0.95 if reuse else 0.999):
            raise ValueError(f"Unexpected upland coverage in {name}: {observed} of {eligible} cells")
        disagree = (values != NODATA) & (np.abs(values - t50) > MAX_SURFACE_DIFFERENCE)
        values[disagree] = NODATA
        reconcile_overlaps(values, bounds, cache, records)
        count, limits = stats(np.ma.array(values, mask=values == NODATA))
        compared = compare_t50(values, t50)
        partial = dst.with_suffix(".part.tif")
        with rasterio.open(
            partial, "w", driver="GTiff", width=shape[1], height=shape[0], count=1,
            dtype=np.float32, crs=GRID, transform=transform, nodata=NODATA,
            tiled=True, blockxsize=256, blockysize=256, compress="zstd", predictor=3,
        ) as out:
            out.write(values, 1)
            out.update_tags(
                source="Copernicus DEM GLO-30 (2021), AWS Open Data", credit=CREDIT,
                reading="Surface height in metres relative to EGM2008 (EPSG:3855)",
            )
        partial.replace(dst)
        record = {
            "path": relative, "bounds": bounds, "metre": SPACING, "shape": shape, "source": urls,
            "vertical_reference": "EGM2008 (EPSG:3855)", "kind": "satellite-surface",
            "coverage": round(count / values.size, 5), "value_range": limits,
            "eligible_cells": eligible, "minimum_reference_terrain_m": UPLAND_MINIMUM,
            "maximum_reference_difference_m": MAX_SURFACE_DIFFERENCE,
            "cells_discarded_in_this_pass": int(np.count_nonzero(disagree)),
            "bytes": dst.stat().st_size, "os_terrain_50_comparison": compared,
        }
        records.append(record)
        print(name, dst.stat().st_size, limits, compared, flush=True)
    atomic_text(output / "footprints.json", json.dumps(records, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cache", type=Path)
    parser.add_argument("countries", type=Path, help="ONS 2024 country boundaries in EPSG:27700")
    parser.add_argument("terrain50", type=Path, help="Float32 OS Terrain 50 without row padding, south first")
    parser.add_argument("--reuse", action="store_true", help="Rebuild the index using existing surface rasters")
    args = parser.parse_args()
    countries = json.loads(args.countries.read_text())
    if countries["crs"]["properties"]["name"] != "EPSG:27700":
        parser.error("Expected EPSG:27700 country boundaries")
    scotland = next(
        feature["geometry"] for feature in countries["features"]
        if feature["properties"]["CTRY24CD"] == "S92000003"
    )
    terrain = np.load(args.terrain50, mmap_mode="r")
    if terrain.shape[0] < 17000 or terrain.shape[1] < 9000 or terrain.dtype.kind != "f":
        parser.error("Expected south-first Terrain 50 starting at British National Grid [0, 0]")
    build(args.cache, scotland, terrain, args.reuse)


if __name__ == "__main__":
    main()
