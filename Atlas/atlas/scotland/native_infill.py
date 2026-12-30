"""Select original raster pairs where important Scottish scenery still uses only 4 m lidar."""
import argparse
from collections import defaultdict
import json
from pathlib import Path

import numpy as np
import rasterio
from rasterio.transform import from_origin
from rasterio.vrt import WarpedVRT

from audit import overlaps, pair_id
from collect import GRID, PRIORITY, load_existing, publish
from inventory import atomic_text, rows

SPACING = 100
RIDGES = (
    ("Bishop Hill", 319000, 702000, 3600),
    ("Lomond Hills", 320000, 707000, 5000),
    ("Ochils west", 289000, 701000, 5000),
    ("Ochils east", 298000, 701000, 5200),
    ("Loch Earn slopes", 263000, 724000, 5000),
    ("Strathtay", 285000, 753000, 4800),
    ("Ballater and Deeside", 338000, 796000, 5200),
    ("Glen Tanar", 345000, 794000, 4000),
    ("Lochnagar", 324000, 786000, 5000),
    ("Kincraig and Insh", 283000, 806000, 4000),
    ("Kingussie", 276000, 801000, 4800),
    ("Upper Strathspey", 263000, 792000, 4500),
    ("Moray", 311000, 853000, 4000),
    ("Glen Nevis", 217000, 769000, 4500),
    ("Glen Coe", 212000, 759000, 5200),
    ("Spean Bridge", 222000, 782000, 4500),
    ("Fort Augustus", 238000, 809000, 5500),
    ("Cheviots and Bowmont Water", 386000, 629000, 5000),
    ("Eildon Hills", 355000, 632000, 5000),
    ("Lammermuir Hills", 359000, 663000, 5000),
    ("Tinto", 295000, 634000, 5000),
)


def target_support(cache, records, target):
    name, x, y, radius = target
    bounds = x - radius, y - radius, x + radius, y + radius
    dimension = (radius * 2) // SPACING
    offsets = np.arange(dimension) * SPACING + SPACING / 2 - radius
    circle = np.square(offsets[:, None]) + np.square(offsets) < radius ** 2
    transform = from_origin(bounds[0], bounds[3], SPACING, SPACING)
    groups = defaultdict(dict)
    native = {kind: np.zeros(circle.shape, dtype=np.bool_) for kind in ("dtm", "paired")}
    for record in records:
        if not overlaps(bounds, record["bounds"]):
            continue
        entry = groups[pair_id(record)]
        kind = record["kind"]
        if kind not in entry or record["metre"] < entry[kind]["metre"]:
            entry[kind] = record
    choices = {}
    for group_id, group in groups.items():
        if "dtm" not in group:
            continue
        masks = {}
        missing = []
        for kind, record in group.items():
            with rasterio.open(cache / record["path"]) as raster:
                with WarpedVRT(
                    raster, crs=GRID, transform=transform, width=dimension, height=dimension, nodata=-9999,
                ) as vrt:
                    masks[kind] = (vrt.read_masks(1) != 0) & circle
            if record["path"].startswith("overview/"):
                missing.append(record["key"])
        ground = masks["dtm"]
        paired = ground & masks.get("dsm", False)
        if group["dtm"]["path"].startswith("native/"):
            native["dtm"] |= ground
            if "dsm" in group and group["dsm"]["path"].startswith("native/"):
                native["paired"] |= paired
        if missing:
            choices[group_id] = missing, ground, paired
    return name, native, choices


def choose(cache, capacity):
    inventory = {obj.key: obj for obj in rows(cache / "inventory.csv")}
    records = json.loads((cache / "footprints.json").read_text())
    native_keys = {r["key"] for r in records if r["path"].startswith("native/")}
    candidates = defaultdict(list)
    support = {}
    for i, target in enumerate(PRIORITY + RIDGES):
        name, native, choices = target_support(cache, records, target)
        support[name] = native
        weight = 2 if i < 8 else 1
        for group_id, (keys, ground, pair) in choices.items():
            candidates[group_id].append((name, keys, ground, pair, weight))

    selected = []
    used = 0
    while candidates:
        ranked = []
        for group_id, gains in candidates.items():
            keys = sorted({key for _, keys, _, _, _ in gains for key in keys} - native_keys)
            cost = sum(inventory[key].bytes for key in keys)
            if not cost or used + cost > capacity:
                continue
            score = 0
            areas = {}
            for name, _, ground, both, weight in gains:
                unknown_ground = np.count_nonzero(ground & ~support[name]["dtm"])
                unknown_pair = np.count_nonzero(both & ~support[name]["paired"])
                score += (unknown_ground + unknown_pair) * weight
                if unknown_ground or unknown_pair:
                    areas[name] = [unknown_ground * SPACING**2 / 1e6, unknown_pair * SPACING**2 / 1e6]
            if score >= 15:
                ranked.append((score / cost, group_id, keys, cost, areas))
        if not ranked:
            break
        _, best, keys, cost, areas = max(ranked)
        used += cost
        selected.append((keys, cost, areas))
        native_keys.update(keys)
        for name, _, ground, both, _ in candidates.pop(best):
            support[name]["dtm"] |= ground
            support[name]["paired"] |= both
    return selected


def merge(cache, stage):
    staged = load_existing(stage)
    for entry in staged.values():
        relative = Path(entry["path"])
        if relative.parts[0] != "native" or ".." in relative.parts:
            raise ValueError(f"Unexpected path in the native staging index: {relative}")
        source = stage / relative
        destination = cache / relative
        metadata = destination.with_suffix(".json")
        if destination.exists():
            previous = json.loads(metadata.read_text())
            if previous["etag"] != entry["etag"] or destination.stat().st_size != entry["bytes"]:
                raise ValueError(f"Different native raster already exists at {relative}")
            continue
        atomic_text(metadata, json.dumps(entry, allow_nan=False))
        source.replace(destination)
    records = load_existing(cache)
    publish(cache, records)
    print(f"Published {len(staged)} staged native rasters in {len(records)} records", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--gb", type=float, default=15)
    parser.add_argument("--merge", type=Path, help="Merge a completed native stage after all cache writers stop")
    options = parser.parse_args()
    if options.merge:
        merge(options.cache, options.merge)
        return
    result = choose(options.cache, options.gb * 1e9)
    keys = [key for group, _, _ in result for key in group]
    atomic_text(options.cache / "native-infill-keys.txt", "\n".join(keys) + "\n")
    atomic_text(options.cache / "native-infill-plan.json", json.dumps([
        {"keys": group, "source_bytes": size, "native_gain_by_target_km2": areas}
        for group, size, areas in result
    ], indent=2))
    print(f"{len(keys)} sources, {sum(size for _, size, _ in result) / 1e9:.2f} GB", flush=True)


if __name__ == "__main__":
    main()
