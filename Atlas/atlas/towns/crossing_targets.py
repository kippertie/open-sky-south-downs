"""Check CEH tower coverage and publish concise landmark bridge evidence."""

import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import struct

import numpy as np
import shapely as sh
from shapely.geometry import mapping, shape

from crossing_catalogue import (connect, connect_profiles, documentary_stations, get,
                                mapped_supports, named, profile_summary, support_observations)
from missing import polygon_buffer
from survey import sparse_blocks
from validate_crossings import CASES


REQUIRED = ("Prince of Wales Bridge", "Severn Bridge", "Clifton Suspension Bridge", "Humber Bridge")
EXTRA = (
    "Queen Elizabeth II Bridge", "Mersey Gateway Bridge", "Silver Jubilee Bridge", "Tyne Bridge",
    "Gateshead Millennium Bridge", "Tower Bridge", "Royal Border Bridge", "Royal Tweed Bridge",
    "Welland Viaduct", "Warrington Transporter Bridge", "Kessock Bridge", "Cleddau Bridge",
    "Kylesku Bridge", "Avonmouth Bridge", "Tees Newport Bridge", "Chirk Viaduct", "Chirk Aqueduct",
)
DESIGNS = ("cable_stayed", "suspension", "cantilever", "bascule", "vertical_lift", "tied_arch", "transporter")
TOWER_TYPES = frozenset(("pylon", "tower", "bridge_tower", "bridge_pylon"))


@dataclass
class CEHTiles:
    west: float
    north: float
    source: object
    local: object | None

    def offered(self, geometry):
        return self.count(geometry, self.source)

    def fetched(self, geometry):
        return self.count(geometry, self.local) if self.local is not None else 0

    def count(self, geometry, index):
        l, b, r, t = geometry.bounds
        x0 = max(0, int(np.floor((l - self.west) / 256)))
        x1 = min(index.shape[1], int(np.floor((r - self.west) / 256)) + 1)
        y0 = max(0, int(np.floor((self.north - t) / 256)))
        y1 = min(index.shape[0], int(np.floor((self.north - b) / 256)) + 1)
        if x0 >= x1 or y0 >= y1:
            return 0
        count = 0
        for yy, xx in zip(*np.nonzero(index[y0:y1, x0:x1])):
            x = self.west + (xx + x0) * 256
            y = self.north - (yy + y0) * 256
            if geometry.intersects(sh.box(x, y - 256, x + 256, y)):
                count += 1
        return count


def read_ceh(root, kind):
    index = root / f"{kind}.idx"
    local = root / f"{kind}.tif"
    with index.open("rb") as f:
        data = f.read(4700)
    if data[:4] != b"II+\0":
        raise ValueError(f"Unexpected UKCEH tile directory for {kind}")
    fd = struct.unpack_from("<Q", data, 8)[0]
    count = struct.unpack_from("<Q", data, fd)[0]
    fields = {k: v for k, _, _, v in (
        struct.unpack_from("<HHQQ", data, fd + 8 + i * 20) for i in range(count)
    )}
    if fields[322] != 256 or fields[323] != 256:
        raise ValueError(f"Expected a 256 m UKCEH directory for {kind}")
    rows, cols = (fields[257] + 255) // 256, (fields[256] + 255) // 256
    west, north = struct.unpack_from("<dd", data, fields[33922] + 24)
    sizes = np.memmap(index, dtype="<u4", mode="r", offset=fields[325], shape=(rows, cols))
    cached = sparse_blocks(local) if local.is_file() else None
    return CEHTiles(west, north, sizes >= 1200, cached.available if cached else None)


def candidates(db):
    explicit = {}
    for name in [*CASES, *EXTRA]:
        b = next((item for item in named(db, name) if (
            name != "Queen Elizabeth II Bridge" or item.length_m >= 550
        )), None)
        if b is not None:
            explicit[b.uid] = b
    marks = ",".join("?" for _ in DESIGNS)
    nearby = db.execute(f"""
        SELECT uid FROM bridge WHERE design IN ({marks}) AND priority=4
            AND length_m>=185 AND name IS NOT NULL
        ORDER BY length_m DESC,uid
    """, DESIGNS).fetchall()
    seen = set()
    for b in [*explicit.values(), *(get(db, row["uid"]) for row in nearby)]:
        if b.uid not in seen:
            seen.add(b.uid)
            yield b, b.uid in explicit


def support_json(s):
    return {k: s[k] for k in (
        "uid", "kind", "station_m", "easting", "northing", "tagged_height_m", "evidence", "confidence", "tags"
    )}


def target_geometry(bridge, supports, hints):
    pylons = [s for s in supports if s["kind"] in TOWER_TYPES]
    if len(pylons) >= 2:
        for i, s in enumerate(pylons, 1):
            yield "pylon", i, s["geometry"], s["uid"]
        return
    if hints:
        for h in hints:
            g = sh.Point(h["easting"], h["northing"])
            yield "pylon", h["ordinal"], g, None
        return
    if pylons:
        yield "pylon", 1, pylons[0]["geometry"], pylons[0]["uid"]
    # The deck and the structure may be geometrically separate where the map
    # only supplies carriageways. Buffer the actual transport alignment.
    yield "crossing", 0, bridge.outline if bridge.outline is not None else bridge.main_axis, None


def assess(base, bridge, role, number, g, support_uid, tiles):
    original = polygon_buffer(g, 240)
    area = g if g.area else g.buffer(36., quad_segs=4)
    checked = {
        "source_dtm_tiles_near_structure": tiles["dtm"].offered(area),
        "source_dsm_tiles_near_structure": tiles["dsm"].offered(area),
        "local_dtm_tiles_near_structure": tiles["dtm"].fetched(area),
        "local_dsm_tiles_near_structure": tiles["dsm"].fetched(area),
    }
    already = base.covers(g) or original.intersection(base).area >= .83 * original.area
    field = checked["source_dsm_tiles_near_structure"]
    local = checked["local_dsm_tiles_near_structure"]
    if already:
        state = "already_in_request"
    elif not field:
        state = "UKCEH surface tiles unavailable near structure"
    elif local == field and checked["local_dtm_tiles_near_structure"] == checked["source_dtm_tiles_near_structure"]:
        state = "already acquired in 1 m cache"
    else:
        state = "add"
    point = g.representative_point()
    uid = f"{bridge.uid}:crossing-refine" if not number else f"{bridge.uid}:pylon:{number}"
    info = {"uid": uid, "bridge_uid": bridge.uid, "support_uid": support_uid, "kind": role,
            "name": bridge.name, "easting": round(point.x, 2), "northing": round(point.y, 2),
            "priority": 5, "buffer_m": 240, "evidence": "mapped or documentary bridge structure",
            "request_status": state, **checked}
    return info, original


def atomic_json(file, data, *, pretty=False):
    stage = file.with_suffix(file.suffix + ".part")
    stage.write_text(json.dumps(data, ensure_ascii=False, indent=2 if pretty else None,
                                separators=None if pretty else (",", ":")) + "\n", encoding="utf-8")
    stage.replace(file)


def run(args):
    baseline = json.loads(args.base.read_text())
    old = (baseline["features"] if args.preserve_areas else
           [f for f in baseline["features"] if "bridge_uid" not in f["properties"]])
    requested_bridges = {f["properties"]["bridge_uid"] for f in old if "bridge_uid" in f["properties"]}
    union = sh.union_all([shape(f["geometry"]) for f in old])
    tiles = {k: read_ceh(args.ceh, k) for k in ("dtm", "dsm")}
    england = sh.union_all([
        shape(f["geometry"]) for f in json.loads(args.countries.read_text())["features"]
        if f["properties"]["CTRY24NM"] == "England"
    ]).buffer(250.)
    chosen = []
    landmarks = []
    with connect(args.crossings) as db, connect_profiles(args.profiles) as height:
        for bridge, explicit in candidates(db):
            mapped = list(mapped_supports(db, bridge.uid))
            hints = list(documentary_stations(db, bridge.uid))
            observations = list(support_observations(height, bridge.uid))
            planned = []
            for role, number, geom, support_uid in target_geometry(bridge, mapped, hints):
                details, area = assess(union, bridge, role, number, geom, support_uid, tiles)
                if (bridge.name not in REQUIRED and details["request_status"] == "add" and
                        not england.intersects(bridge.main_axis)):
                    details["request_status"] = "outside England supplemental area"
                if details["request_status"] == "add":
                    if args.preserve_areas:
                        details["request_status"] = "available outside published request"
                    elif len(old) + len(chosen) >= 500:
                        details["request_status"] = "beyond the 500-area ceiling"
                    else:
                        chosen.append({"type": "Feature", "geometry": mapping(area), "properties": details})
                        details["request_status"] = "added"
                        union = sh.union(union, area)
                planned.append(details)
            if explicit or bridge.uid in requested_bridges or any(a["request_status"] == "added" for a in planned):
                landmarks.append({
                    "uid": bridge.uid, "name": bridge.name, "design": bridge.design,
                    "design_source": bridge.design_source, "length_m": bridge.length_m,
                    "width_m": bridge.width_m, "width_source": bridge.width_source,
                    "easting": bridge.easting, "northing": bridge.northing,
                    "reference": bridge.reviewed_reference,
                    "mapped_supports": [support_json(s) for s in mapped],
                    "documentary_stations": hints, "support_observations": observations,
                    "main_axis_samples": profile_summary(height, bridge.uid),
                    "ceh_requests": planned,
                })
    tower_requests = {
        bridge["name"]: [f for f in bridge["ceh_requests"] if f["kind"] == "pylon"]
        for bridge in landmarks if bridge["name"] in REQUIRED
    }
    approved_states = ("added", "already_in_request", "already acquired in 1 m cache")
    absent = [name for name in REQUIRED if len(tower_requests.get(name, ())) < 2 or
              any(f["request_status"] not in approved_states for f in tower_requests[name])]
    if absent:
        raise RuntimeError("Required tower group lacks an eligible request: " + ", ".join(absent))
    baseline["features"] = old + chosen
    assert 350 <= len(baseline["features"]) <= 500
    assert len({f["properties"]["uid"] for f in baseline["features"]}) == len(baseline["features"])
    assert all(f["geometry"]["type"] == "Polygon" and shape(f["geometry"]).is_valid for f in baseline["features"])
    if not args.preserve_areas:
        atomic_json(args.output, baseline)
    supplemental_count = sum("bridge_uid" in f["properties"] for f in baseline["features"])
    result = {"crs": "EPSG:27700", "rule": "Published dimensions, mapped supports and sampled surface evidence",
              "licence": "ODbL 1.0 for OpenStreetMap geometry; OGL v3.0 for credited public terrain",
              "crossings": landmarks, "added_ceh_areas": supplemental_count,
              "total_priority_areas": len(baseline["features"])}
    atomic_json(args.landmarks, result, pretty=True)
    print(len(chosen), "additional bridge areas;", len(baseline["features"]), "complete priority areas;",
          len(landmarks), "summarized crossings", flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("base", type=Path)
    p.add_argument("crossings", type=Path)
    p.add_argument("profiles", type=Path)
    p.add_argument("ceh", type=Path)
    p.add_argument("countries", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("landmarks", type=Path)
    p.add_argument("--preserve-areas", action="store_true",
                   help="Refresh the bridge summary using the existing priority area request")
    run(p.parse_args())


if __name__ == "__main__":
    main()
