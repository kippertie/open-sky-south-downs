#!/usr/bin/env python3
"""Rasterize CROME 2024 land-use hexagons into a compact BNG class raster."""

from __future__ import annotations

import argparse
import json
import math
import sys
import time
from collections import Counter
from pathlib import Path

import numpy as np
import pyogrio
import rasterio
from rasterio.features import rasterize
from rasterio.transform import from_origin
from rasterio.windows import Window
from shapely import from_wkb


# Compact output IDs. Zero is reserved for raster pixels with no CROME coverage.
LEGEND = {
    0: "No CROME coverage",
    1: "Wheat",
    2: "Other cereals",
    3: "Oilseed and mustard crops",
    4: "Maize",
    5: "Potatoes",
    6: "Beet and other roots",
    7: "Legumes and clover",
    8: "Fruit and perennial crops",
    9: "Vegetables and horticulture",
    10: "Other arable, mixed and cover crops",
    11: "Permanent grass",
    12: "Temporary grass",
    13: "Fallow",
    14: "Heath and bracken",
    15: "Trees, scrub and short rotation coppice",
    16: "Water",
    17: "Non-agricultural and built land",
}


def _codes(*values: str) -> set[str]:
    return set(values)


CODE_CLASS: dict[str, int] = {}
CODE_CLASS.update(dict.fromkeys(_codes("AC32", "AC66"), 1))
CODE_CLASS.update(dict.fromkeys(_codes(
    "AC01", "AC06", "AC18", "AC19", "AC24", "AC30", "AC63", "AC65", "AC68", "AC69",
), 2))
CODE_CLASS.update(dict.fromkeys(_codes(
    "AC04", "AC16", "AC36", "AC37", "AC38", "AC64", "AC67",
), 3))
CODE_CLASS["AC17"] = 4
CODE_CLASS["AC44"] = 5
CODE_CLASS.update(dict.fromkeys(_codes("AC03", "AC07", "AC20", "AC23", "AC35", "AC41"), 6))
CODE_CLASS.update(dict.fromkeys(_codes(
    "LG01", "LG02", "LG03", "LG04", "LG06", "LG07", "LG08", "LG09", "LG11", "LG13",
    "LG14", "LG15", "LG16", "LG18", "LG20", "LG21",
), 7))
CODE_CLASS.update(dict.fromkeys(_codes("TC01", "AC27"), 8))
CODE_CLASS.update(dict.fromkeys(_codes(
    "AB06", "AC08", "AC09", "AC10", "AC11", "AC15", "AC22", "AC26", "AC34", "AC45",
    "AC50", "AC52", "AC54", "AC70", "AC71", "AC72", "AC74", "AC76", "AC77", "AC81",
    "AC85", "AC90", "AC94", "NU01",
), 9))
CODE_CLASS.update(dict.fromkeys(_codes(
    "AC05", "AC14", "AC58", "AC59", "AC60", "AC61", "AC62", "AC88", "AC92", "AC100", "CA02",
    "AC00",
), 10))
CODE_CLASS["PG01"] = 11
CODE_CLASS["TG01"] = 12
CODE_CLASS["FA01"] = 13
CODE_CLASS["HE02"] = 14
CODE_CLASS.update(dict.fromkeys(_codes("WO12", "SR01"), 15))
CODE_CLASS["WA00"] = 16
CODE_CLASS["NA01"] = 17


def class_for(code: object) -> int:
    return CODE_CLASS.get(str(code).strip(), 10)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="CROME 2024 GeoPackage")
    parser.add_argument("output", type=Path, help="Output BNG GeoTIFF")
    parser.add_argument("--resolution", type=int, default=20, help="Pixel size in metres (default: 20)")
    parser.add_argument("--extent", nargs=4, type=float, default=(0, 0, 700_000, 700_000),
                        metavar=("XMIN", "YMIN", "XMAX", "YMAX"))
    parser.add_argument("--tile-pixels", type=int, default=1400,
                        help="Square processing window in pixels (default: 1400 / 28 km)")
    args = parser.parse_args()
    source, output = args.source, args.output
    res = args.resolution
    xmin, ymin, xmax, ymax = args.extent
    if res <= 0 or args.tile_pixels <= 0:
        parser.error("resolution and tile-pixels must be positive")
    if any((xmax - xmin) % res != 0 for _ in (0,)) or (ymax - ymin) % res != 0:
        parser.error("extent dimensions must be divisible by resolution")

    output.parent.mkdir(parents=True, exist_ok=True)
    layers = pyogrio.list_layers(source)
    candidates = []
    for layer, geom_type in layers:
        info = pyogrio.read_info(source, layer=layer)
        field_lookup = {str(f).upper(): str(f) for f in info["fields"]}
        if "LUCODE" in field_lookup:
            candidates.append((layer, geom_type, info, field_lookup["LUCODE"]))
    if not candidates:
        raise RuntimeError("No GeoPackage layer contains a LUCODE field")
    # The supplied GPKG contains county layers plus one national, merged layer.
    # Prefer that single national layer to prevent overlap/order differences.
    national = [c for c in candidates if c[0] == "Crop_Map_of_England_2024"]
    if national:
        layer, geom_type, info, lucode_field = national[0]
    elif len(candidates) == 1:
        layer, geom_type, info, lucode_field = candidates[0]
    else:
        raise RuntimeError(f"Multiple LUCODE layers and no canonical national layer: {[x[0] for x in candidates]}")
    crs = str(info.get("crs") or "")
    if "27700" not in crs:
        raise RuntimeError(f"Expected EPSG:27700 source, got {crs}")
    feature_count = int(info.get("features", -1))
    width, height = round((xmax - xmin) / res), round((ymax - ymin) / res)
    tile = args.tile_pixels
    # The raster transform has a north-west origin. Pixel centers are at x/y+res/2.
    transform = from_origin(xmin, ymax, res, res)
    profile = {
        "driver": "GTiff", "width": width, "height": height, "count": 1,
        "dtype": "uint8", "crs": "EPSG:27700", "transform": transform,
        "nodata": 0, "tiled": True, "blockxsize": 512, "blockysize": 512,
        "compress": "DEFLATE", "predictor": 2, "zlevel": 6,
        "BIGTIFF": "IF_SAFER", "SPARSE_OK": "TRUE",
    }
    counts = np.zeros(len(LEGEND), dtype=np.uint64)
    unknown_codes: Counter[str] = Counter()
    tiles_total = math.ceil(width / tile) * math.ceil(height / tile)
    processed = 0
    t0 = time.monotonic()
    print(f"Layer={layer!r}, geometry={geom_type}, source_features={feature_count:,}, "
          f"grid={width}x{height}@{res}m, processing windows={tiles_total}", flush=True)

    with rasterio.open(output, "w", **profile) as dst:
        dst.update_tags(
            source="Crop Map of England (CROME) 2024",
            source_layer=str(layer),
            attribution="© Rural Payments Agency copyright and/or database right 2024. All rights reserved.",
            licence="Open Government Licence v3.0",
            class_legend=json.dumps(LEGEND, separators=(",", ":")),
            pixel_rule="Class of polygon containing pixel centre; 0 means no CROME feature",
        )
        for row in range(0, height, tile):
            h = min(tile, height - row)
            ytop = ymax - row * res
            ybottom = ytop - h * res
            for col in range(0, width, tile):
                w = min(tile, width - col)
                xleft = xmin + col * res
                xright = xleft + w * res
                _, _, geometries, attributes = pyogrio.raw.read(
                    source, layer=layer, columns=[lucode_field],
                    bbox=(xleft, ybottom, xright, ytop),
                )
                if geometries is not None and len(geometries):
                    values = np.asarray(attributes[0]).astype(str)
                    classes = np.fromiter((class_for(v) for v in values), dtype=np.uint8, count=len(values))
                    unknown_codes.update(v for v in set(values.tolist()) if v not in CODE_CLASS)
                    shapes = ((from_wkb(g), int(c)) for g, c in zip(geometries, classes))
                    arr = rasterize(
                        shapes, out_shape=(h, w), transform=from_origin(xleft, ytop, res, res),
                        fill=0, all_touched=False, dtype="uint8",
                    )
                    dst.write(arr, 1, window=Window(col, row, w, h))
                    counts += np.bincount(arr.ravel(), minlength=len(LEGEND)).astype(np.uint64)
                else:
                    counts[0] += w * h
                processed += 1
                if processed % 25 == 0 or processed == tiles_total:
                    elapsed = time.monotonic() - t0
                    print(f"windows {processed}/{tiles_total}; covered pixels={int(counts[1:].sum()):,}; "
                          f"elapsed={elapsed:.0f}s", flush=True)

        summary = {
            "source": str(source), "layer": str(layer), "source_features": feature_count,
            "crs": "EPSG:27700", "extent": [xmin, ymin, xmax, ymax],
            "resolution_m": res, "shape": [height, width],
            "pixel_rule": "class of CROME polygon containing pixel centre",
            "pixels_total": int(width * height),
            "pixels_covered": int(counts[1:].sum()), "pixels_no_data": int(counts[0]),
            "coverage_percent": float(100 * counts[1:].sum() / (width * height)),
            "class_pixel_counts": {str(k): int(counts[k]) for k in LEGEND},
            "legend": LEGEND,
            "unmapped_lucodes": dict(unknown_codes),
            "attribution": "© Rural Payments Agency copyright and/or database right 2024. All rights reserved.",
            "licence": "Open Government Licence v3.0",
        }
        dst.update_tags(summary_json=json.dumps(summary, separators=(",", ":")))

    sidecar = output.with_suffix(".json")
    sidecar.write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps({k: summary[k] for k in (
        "pixels_total", "pixels_covered", "pixels_no_data", "coverage_percent", "unmapped_lucodes",
    )}, indent=2))
    print(f"Wrote {output} and {sidecar}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
