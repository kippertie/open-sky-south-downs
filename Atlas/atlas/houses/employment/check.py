"""Sample indexed evidence around three requested BNG coordinates."""
from __future__ import annotations

import json

from . import read, report

TARGETS = ((465206, 153626), (451960, 206806), (480347, 239833))


def main():
    totals = report()
    print("grouped_totals", json.dumps({k: v for k, v in totals.items()
                                        if k not in ("os_tile_counts", "os_tile_input_features")}, sort_keys=True))
    selected = totals.get("os_tile_counts", {})
    inputs = totals.get("os_tile_input_features", {})
    coverage = {layer: sum(key.endswith(":" + layer) for key in inputs)
                for layer in ("functional_site", "important_building")}
    if coverage != {"functional_site": 49, "important_building": 50}:
        raise RuntimeError(f"Incomplete OS tile coverage: {coverage}")
    print("os_tile_coverage", json.dumps(coverage, sort_keys=True))
    for key in sorted(inputs):
        print("os_tile_count", json.dumps({"tile": key.split(":")[0], "layer": key.split(":")[1],
                                           "source_features": inputs[key],
                                           "selected_evidence": selected.get(key, 0)}, sort_keys=True))
    for east, north in TARGETS:
        rows = read(east - 100, north - 100, east + 100, north + 100)
        print(json.dumps({"centre_bng": [east, north], "radius_box_m": 100,
                          "hits": [{"category": x["category"], "evidence": x["evidence"],
                                    "reason": x["reason"], "geometry_type": x["geometry"].geom_type}
                                   for x in rows]}, sort_keys=True))


if __name__ == "__main__":
    main()
