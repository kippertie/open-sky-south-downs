"""Cache and verify Scottish lidar for terrain and surface construction."""
import argparse
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
import hashlib
import json
import math
from pathlib import Path
import subprocess
import time
from urllib.parse import quote

import numpy as np
import rasterio
from rasterio.crs import CRS
from rasterio.transform import from_origin
from rasterio.warp import Resampling, reproject

from inventory import DATASETS, ENDPOINT, atomic_text, rows

GRID = CRS.from_epsg(27700)
NODATA = -9999.0
OVERVIEW_METRES = 4
PRIORITY = (
    ("Portmoak", 318055, 700402, 5000),
    ("Aboyne", 349000, 798563, 6000),
    ("Feshiebridge", 285415, 802804, 6000),
    ("Easterton", 321966, 856015, 5000),
    ("Cairngorms", 298830, 798346, 3000),
    ("Ben Nevis", 216709, 771297, 5000),
    ("Great Glen", 237928, 804074, 3000),
    ("Cheviots", 393398, 620470, 5000),
    ("Balado", 309448, 703686, 3000),
    ("Strathaven", 269032, 644025, 3000),
    ("Borders", 348013, 615208, 3000),
    ("Inverness", 273246, 844056, 3000),
    ("Dumfries", 297864, 576231, 3000),
    ("Falgunzeon", 288640, 562413, 3000),
    ("Buchan", 406507, 848432, 3000),
)
# Broad scenery corridors in British National Grid metres.
CORRIDORS = {
    "Ochils to Lochaber": (
        (318000, 700000), (312000, 702000), (280000, 693000), (287000, 722000),
        (278000, 721000), (259000, 724000), (233000, 730000), (210000, 759000),
    ),
    "Perthshire to Strathspey": (
        (318000, 700000), (312000, 723000), (303000, 743000), (294000, 758000),
        (287000, 765000), (264000, 785000), (276000, 801000), (290000, 813000),
    ),
    "Deeside and Glenshee": (
        (349000, 799000), (337000, 796000), (315000, 791000), (314000, 778000), (294000, 758000),
    ),
    "Donside to Strathspey": ((349000, 799000), (327000, 809000), (317000, 819000), (290000, 813000)),
    "Lochaber to Badenoch": (
        (167000, 797000), (190000, 781000), (210000, 774000), (222000, 782000),
        (227000, 781000), (237000, 787000), (276000, 801000), (285000, 803000),
    ),
    "Great Glen": (
        (210000, 774000), (222000, 782000), (238000, 809000), (242000, 817000),
        (251000, 830000), (267000, 845000),
    ),
    "Wester Ross": ((190000, 857000), (203000, 862000), (216000, 858000), (213000, 894000)),
    "Southern Uplands": ((388000, 624000), (319000, 621000), (243000, 582000)),
}
SEGMENTS = tuple(segment for line in CORRIDORS.values() for segment in zip(line, line[1:]))
REMOTE = {
    "GDAL_DISABLE_READDIR_ON_OPEN": "EMPTY_DIR",
    "CPL_VSIL_CURL_ALLOWED_EXTENSIONS": ".tif,.tiff",
    "GDAL_HTTP_CONNECTTIMEOUT": 10,
    "GDAL_HTTP_TIMEOUT": 45,
    "GDAL_HTTP_MAX_RETRY": 2,
    "GDAL_HTTP_RETRY_DELAY": 2,
    "GDAL_INGESTED_BYTES_AT_OPEN": 32768,
    "VSI_CACHE": False,
}


class InvalidSamples(ValueError):
    """A survey value within its nominal valid mask is physically implausible."""


def invalid_elevations(values):
    return ~np.isfinite(values) | (values < -150) | (values > 2200)


def priorities(obj):
    for index, (_, x, y, radius) in enumerate(PRIORITY):
        dx = max(obj.west - x, x - obj.east, 0)
        dy = max(obj.south - y, y - obj.north, 0)
        distance = math.hypot(dx, dy)
        if distance < radius:
            yield (distance > 10, index, distance / radius)


def native_plan(objects, capacity):
    groups = {}
    for obj in objects:
        priority = min(priorities(obj), default=None)
        if priority is not None:
            pair = (obj.dataset, obj.bounds, obj.metre)
            groups.setdefault((priority, DATASETS.index(obj.dataset), pair), []).append(obj)
    selected = []
    used = 0
    for _, group in sorted(groups.items()):
        size = sum(obj.bytes for obj in group)
        if used + size <= capacity:
            selected.extend(group)
            used += size
    return selected


def source_url(obj):
    return ENDPOINT + quote(obj.key)


def download(obj, path):
    if path.exists() and path.stat().st_size == obj.bytes:
        return
    if path.exists() and path.stat().st_size > obj.bytes:
        path.unlink()
    subprocess.run(
        ["curl", "-fsS", "--connect-timeout", "12", "--speed-time", "45",
         "--speed-limit", "16384", "--retry", "3", "--limit-rate", "8M",
         "--continue-at", "-", "--output", str(path), source_url(obj)],
        check=True,
    )
    if path.stat().st_size != obj.bytes:
        raise ValueError(f"Source expected {obj.bytes} bytes")
    if len(obj.etag) == 32 and "-" not in obj.etag:
        with path.open("rb") as handle:
            if hashlib.file_digest(handle, "md5").hexdigest() != obj.etag:
                path.unlink()
                raise ValueError("S3 object digest mismatch")


def check_header(src, obj, overview_output=False):
    dtype = np.dtype(src.dtypes[0])
    accepted = dtype.name == "float32" or (overview_output and dtype.kind in "iuf")
    if src.count != 1 or src.crs != GRID or not accepted:
        raise ValueError(f"Unexpected elevation band: {src.count} band(s), {dtype}, {src.crs}")
    if src.scales != (1.0,) or src.offsets != (0.0,):
        raise ValueError(f"Unexpected elevation scale or offset: {src.scales}, {src.offsets}")
    width, height = src.res
    if abs(width - obj.metre) > 0.02 or abs(height - obj.metre) > 0.02:
        raise ValueError(f"Unexpected source resolution: {width}, {height}")
    west, south, east, north = src.bounds
    if min(east, obj.east) <= max(west, obj.west) or min(north, obj.north) <= max(south, obj.south):
        raise ValueError(f"Source bounds do not intersect nominal tile: {src.bounds} / {obj.bounds}")


def stats(values):
    valid = values.compressed()
    if invalid_elevations(valid).any():
        raise InvalidSamples("Invalid unmasked elevation samples")
    return valid.size, (
        [round(float(valid.min()), 2), round(float(valid.max()), 2)] if valid.size else None
    )


def record(src, obj, relative_path, count, value_range):
    return {
        "path": relative_path,
        "dataset": obj.dataset,
        "kind": obj.kind,
        "bounds": list(src.bounds),
        "metre": round(float(src.res[0]), 6),
        "native_metre": obj.metre,
        "key": obj.key,
        "etag": obj.etag,
        "source_bytes": obj.bytes,
        "coverage": round(count / (src.width * src.height), 5),
        "value_range": value_range,
        "nodata": src.nodata,
        "shape": [src.height, src.width],
    }


def validate_native(path, obj, relative):
    with rasterio.open(path) as src:
        check_header(src, obj)
        count = 0
        value_range = None
        for _, window in src.block_windows(1):
            valid, limits = stats(src.read(1, window=window, masked=True))
            count += valid
            if limits:
                value_range = limits if value_range is None else [
                    min(value_range[0], limits[0]), max(value_range[1], limits[1]),
                ]
        return record(src, obj, relative, count, value_range)


def overview(source, obj, destination, relative, clean=False):
    with rasterio.open(source) as header:
        check_header(header, obj, overview_output=True)
        overview_levels = header.overviews(1)
        ratio = OVERVIEW_METRES / obj.metre
        level = max((i for i, factor in enumerate(overview_levels) if factor <= ratio), default=None)
        if level is None and str(source).startswith("/vsicurl/"):
            return None
        west, south, east, north = header.bounds
        west = math.floor(west / OVERVIEW_METRES) * OVERVIEW_METRES
        south = math.floor(south / OVERVIEW_METRES) * OVERVIEW_METRES
        east = math.ceil(east / OVERVIEW_METRES) * OVERVIEW_METRES
        north = math.ceil(north / OVERVIEW_METRES) * OVERVIEW_METRES
        transform = from_origin(west, north, OVERVIEW_METRES, OVERVIEW_METRES)
        width = (east - west) // OVERVIEW_METRES
        height = (north - south) // OVERVIEW_METRES

    values = np.full((height, width), NODATA, dtype=np.float32)
    options = {} if level is None else {"overview_level": level}
    discarded = 0
    with rasterio.open(source, **options) as src:
        source_values = rasterio.band(src, 1)
        source_options = {}
        if clean:
            src_values = src.read(1, masked=True)
            invalid = invalid_elevations(src_values.data) & ~np.ma.getmaskarray(src_values)
            discarded = int(np.count_nonzero(invalid))
            src_values.data[invalid] = NODATA
            source_values = src_values.filled(NODATA)
            source_options = {"src_crs": GRID, "src_transform": src.transform, "src_nodata": NODATA}
        reproject(
            source_values, values, dst_crs=GRID, dst_transform=transform,
            dst_nodata=NODATA, resampling=Resampling.average, num_threads=1,
            **source_options,
        )
    mask = values == NODATA
    count, value_range = stats(np.ma.array(values, mask=mask))
    with rasterio.open(
        destination, "w", driver="GTiff", dtype=np.float32, width=width, height=height,
        count=1, transform=transform, nodata=NODATA, crs=GRID, compress="zstd",
        predictor=3, tiled=True, blockxsize=256, blockysize=256,
    ) as dst:
        dst.write(values, 1)
        dst.update_tags(source=source_url(obj), native_metre=obj.metre)
        metadata = record(dst, obj, relative, count, value_range)
        metadata["discarded_unphysical_samples"] = discarded
        return metadata


def checked_overview(source, obj, path, relative):
    try:
        return overview(source, obj, path, relative)
    except InvalidSamples:
        return overview(source, obj, path, relative, clean=True)


def acquire(cache, mode, obj):
    relative = f"{mode}/{obj.key}"
    destination = cache / relative
    sidecar = destination.with_suffix(".json")
    if destination.exists() and sidecar.exists():
        metadata = json.loads(sidecar.read_text())
        if metadata.get("etag") == obj.etag and metadata.get("bytes") == destination.stat().st_size:
            return metadata
    destination.parent.mkdir(parents=True, exist_ok=True)
    partial = destination.with_name(destination.stem + ".part.tif")
    if mode == "native":
        download(obj, partial)
        metadata = validate_native(partial, obj, relative)
    else:
        with rasterio.Env(**REMOTE):
            metadata = checked_overview("/vsicurl/" + source_url(obj), obj, partial, relative)
        if metadata is None:
            staging = partial.with_name(partial.stem + ".source.tif")
            download(obj, staging)
            try:
                metadata = checked_overview(staging, obj, partial, relative)
            finally:
                staging.unlink(missing_ok=True)
    metadata["bytes"] = partial.stat().st_size
    partial.replace(destination)
    atomic_text(sidecar, json.dumps(metadata, allow_nan=False))
    return metadata


def load_existing(cache):
    records = {}
    for mode in ("native", "overview"):
        for path in (cache / mode).rglob("*.json"):
            record = json.loads(path.read_text())
            raster = cache / record["path"]
            if raster.is_file() and raster.stat().st_size == record.get("bytes"):
                records[record["path"]] = record
    return records


def publish(cache, records):
    atomic_text(
        cache / "footprints.json",
        json.dumps(sorted(records.values(), key=lambda entry: entry["path"]), allow_nan=False),
    )


def corridor_distance(obj):
    x = (obj.west + obj.east) / 2
    y = (obj.south + obj.north) / 2
    padding = math.hypot(obj.east - x, obj.north - y)
    distances = []
    for (ex, ny), (end_x, end_y) in SEGMENTS:
        dx, dy = end_x - ex, end_y - ny
        position = min(1, max(0, ((x - ex) * dx + (y - ny) * dy) / (dx * dx + dy * dy)))
        distances.append(math.hypot(x - ex - position * dx, y - ny - position * dy))
    return max(0, min(distances) - padding)


def overview_order(obj):
    priority = min(priorities(obj), default=None)
    distance = corridor_distance(obj)
    return (
        priority is None, distance > 22000, distance // 8000,
        True if priority is None else priority[0],
        obj.bounds, DATASETS.index(obj.dataset), obj.kind,
    )


def collect(cache, modes, jobs, native_capacity, capacity, dataset_names, native_keys):
    allowed = set(dataset_names or DATASETS)
    all_objects = [obj for obj in rows(cache / "inventory.csv") if obj.dataset in allowed]
    if native_keys:
        by_key = {obj.key: obj for obj in all_objects}
        selected = [by_key[key] for key in dict.fromkeys(native_keys.read_text().splitlines()) if key]
        if sum(obj.bytes for obj in selected) > native_capacity:
            raise ValueError("Planned native source objects exceed the native input budget")
    else:
        selected = native_plan(all_objects, native_capacity)
    existing = load_existing(cache)
    publish(cache, existing)
    used = sum(entry["bytes"] for entry in existing.values())
    errors = 0
    for mode in modes:
        skip_native = {entry["key"] for entry in existing.values() if entry["path"].startswith("native/")}
        ordered = selected if mode == "native" else sorted(
            (obj for obj in all_objects if obj.key not in skip_native), key=overview_order,
        )
        todo = [
            obj for obj in ordered
            if existing.get(f"{mode}/{obj.key}", {}).get("etag") != obj.etag
        ]
        print(f"{mode}: {len(todo)} pending, {len(existing)} cached, {used / 1e9:.2f} GB", flush=True)
        complete = 0
        last_publish = time.monotonic()
        pending = iter(todo)
        futures = {}
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            while True:
                while len(futures) < jobs and used + jobs * 600_000_000 < capacity:
                    obj = next(pending, None)
                    if obj is None:
                        break
                    future = pool.submit(acquire, cache, mode, obj)
                    futures[future] = obj
                    time.sleep(0.12)
                if not futures:
                    break
                done, _ = wait(futures, return_when=FIRST_COMPLETED)
                for future in done:
                    obj = futures.pop(future)
                    try:
                        result = future.result()
                        previous = existing.get(result["path"], {})
                        used += result["bytes"] - previous.get("bytes", 0)
                        existing[result["path"]] = result
                        complete += 1
                    except (OSError, ValueError, subprocess.SubprocessError) as error:
                        print(f"ERROR {mode} {obj.key}: {error}", flush=True)
                        errors += 1
                if time.monotonic() - last_publish > 15:
                    publish(cache, existing)
                    print(f"{mode}: {complete}/{len(todo)} completed, {used / 1e9:.2f} GB", flush=True)
                    last_publish = time.monotonic()
        publish(cache, existing)
        print(f"{mode}: {complete}/{len(todo)} completed, {used / 1e9:.2f} GB", flush=True)
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--modes", nargs="+", choices=("native", "overview"), default=["native", "overview"])
    parser.add_argument("--datasets", nargs="+", choices=DATASETS)
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--native-gb", type=float, default=20)
    parser.add_argument("--gb", type=float, default=55)
    parser.add_argument("--native-keys", type=Path, help="Optional list of specific native source keys")
    options = parser.parse_args()
    if not 1 <= options.jobs <= 6 or not 0 < options.native_gb <= options.gb:
        parser.error("Use 1 to 6 workers and a positive native cap no larger than the cache cap")
    errors = collect(
        options.cache, options.modes, options.jobs, options.native_gb * 1e9, options.gb * 1e9,
        options.datasets, options.native_keys,
    )
    raise SystemExit(1 if errors else 0)


if __name__ == "__main__":
    main()
