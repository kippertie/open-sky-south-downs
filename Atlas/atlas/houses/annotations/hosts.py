"""Find conservative roof associations using existing Atlas OSM building bins."""

from __future__ import annotations

from collections import defaultdict
import math
from pathlib import Path
import struct
import zlib

import numpy as np
import shapely as sh

BLOCK = 12000
ORIGIN = (64000, -4200)
HEADER = struct.Struct("<I")
OUTLINE = struct.Struct("<q7BI")
MIN_COVER = .94
EDGE_MARGIN_M = .25

# Category codes are part of the read_roofs.py cache format.
CODE_SCOPE = {
    **dict.fromkeys(range(2, 11), "home"),
    **dict.fromkeys(range(11, 15), "auxiliary"),
    15: "airport_industrial", 16: "civic_commercial", 17: "civic_commercial", 18: "auxiliary",
}


def tile(easting, northing):
    return (math.floor((easting - ORIGIN[0]) / BLOCK) * BLOCK + ORIGIN[0],
            math.floor((northing - ORIGIN[1]) / BLOCK) * BLOCK + ORIGIN[1])


def roof_files(path: Path):
    bins = defaultdict(list)
    for region in sorted(path.iterdir()):
        if not region.is_dir() or region.name.endswith(".partial"):
            continue
        for source in sorted(region.glob("*.bld")):
            bins[tuple(map(int, source.stem.split("_")))].append(source)
    return bins


def roof_outlines(paths):
    coordinates, counts, records = [], [], []
    seen = set()
    for path in paths:
        with path.open("rb") as source:
            while size := source.read(HEADER.size):
                raw = zlib.decompress(source.read(HEADER.unpack(size)[0]))
                offset = 0
                while offset < len(raw):
                    osm_id, category, _, _, _, _, _, _, count = OUTLINE.unpack_from(raw, offset)
                    offset += OUTLINE.size
                    if osm_id not in seen:
                        seen.add(osm_id)
                        points = np.frombuffer(raw, dtype="<i4", offset=offset, count=2 * count)
                        coordinates.append(points.reshape((count, 2)))
                        counts.append(count)
                        records.append((f"w{osm_id}", category, path.parent.name))
                    offset += count * 8
                if offset != len(raw):
                    raise ValueError(f"Malformed roof block {path}")
    if not records:
        return np.empty(0, dtype=object), []
    rings = sh.linearrings(np.concatenate(coordinates) * .1,
                          indices=np.repeat(np.arange(len(counts)), counts))
    roofs = sh.polygons(rings)
    invalid = ~sh.is_valid(roofs)
    if invalid.any():
        roofs[invalid] = sh.buffer(roofs[invalid], 0.)
    area = sh.area(roofs)
    good = (area > 8.) & (area < 90000.) & (sh.get_type_id(roofs) == 3)
    return roofs[good], [record for record, accepted in zip(records, good, strict=True) if accepted]


def match(observations, excluded, roofs, records):
    """Return index, building area, UID, category and roof fraction per unique match."""
    if not len(observations) or not len(roofs):
        return {}
    pairs = sh.STRtree(roofs).query(observations, predicate="intersects")
    left, right = pairs
    is_same = np.array([excluded[i] == records[j][0] for i, j in zip(left, right, strict=True)], dtype=bool)
    left, right = left[~is_same], right[~is_same]
    if not len(left):
        return {}
    marker = sh.get_type_id(observations[left]) == 0
    ratios = np.ones(len(left))
    ratios[marker] = (sh.distance(observations[left[marker]], sh.boundary(roofs[right[marker]]))
                      >= EDGE_MARGIN_M)
    panels, hosts = observations[left[~marker]], roofs[right[~marker]]
    ratios[~marker] = sh.area(sh.intersection(panels, hosts)) / sh.area(panels)
    good = ratios >= MIN_COVER
    area = sh.area(roofs)
    grouped = defaultdict(list)
    for i, j, fraction in zip(left[good], right[good], ratios[good], strict=True):
        grouped[i].append((j, float(fraction)))
    found = {}
    for i, options in grouped.items():
        if len(options) == 1:
            j, fraction = options[0]
            found[i] = (*records[j], float(area[j]), fraction)
    return found
