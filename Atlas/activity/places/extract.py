"""Extract activity and placement constraints from cached Geofabrik OSM PBFs."""
from __future__ import annotations

import argparse
from concurrent.futures import ProcessPoolExecutor, as_completed
from dataclasses import dataclass
import gzip
from hashlib import sha256
import json
import math
from pathlib import Path

import osmium
from pyproj import Transformer
import shapely as sh

PROJECTION = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
SPORTS = {"soccer", "cricket", "rugby_union", "rugby_league", "bowls", "tennis"}
WORKS = {
    "aggregates", "asphalt", "cement", "clay", "concrete", "depot", "distribution",
    "factory", "glass", "logistics", "manufacturing", "metal", "mining", "oil",
    "port", "recycling", "sawmill", "scrap_yard", "steel", "timber", "warehouse",
}
SITE_FILTER = (
    ("landuse", "quarry"), ("landuse", "industrial"), ("landuse", "landfill"),
    ("leisure", "pitch"), ("leisure", "sports_centre"), ("leisure", "stadium"),
    ("man_made", "works"), ("man_made", "chimney"), ("man_made", "cooling_tower"),
    ("man_made", "mine"), ("man_made", "mineshaft"),
    ("power", "plant"), ("power", "generator"), ("place", "village"),
    ("place", "hamlet"), ("place", "town"), ("place", "city"), ("place", "suburb"),
    ("amenity", "school"), ("amenity", "college"), ("amenity", "recycling"),
    ("building", "warehouse"), ("building", "industrial"),
)
CONTEXT_FILTER = (
    ("highway", "service"), ("highway", "track"), ("highway", "footway"),
    ("building", "yes"), ("building", "industrial"), ("building", "warehouse"),
    ("building", "commercial"), ("building", "retail"), ("building", "garage"),
    ("building", "garages"), ("building", "shed"), ("building", "sports_hall"),
    ("building", "house"), ("building", "school"), ("building", "detached"),
    ("natural", "water"), ("natural", "wood"), ("landuse", "forest"),
    ("landuse", "reservoir"), ("landuse", "basin"), ("waterway", "riverbank"),
)
FIELDS = {
    "name", "operator", "access", "service", "sport", "surface", "lit", "industrial",
    "resource", "produce", "product", "height", "diameter", "ref", "place", "building",
    "power", "plant:source", "plant:method", "generator:source", "generator:method",
    "man_made", "landuse", "leisure", "amenity", "start_date", "tracktype", "layer",
    "tunnel", "bridge", "oneway", "indoor", "usage", "width", "website",
}
STOP_WORDS = ("disused:", "abandoned:", "demolished:", "razed:", "proposed:", "was:")
STOP_TAGS = ("disused", "abandoned", "demolished", "razed", "proposed", "construction")


@dataclass
class Feature:
    uid: str
    version: int
    kind: str
    tags: dict
    shape: object

    def record(self):
        return [self.uid, self.version, self.kind, self.tags, self.shape.wkb_hex]


def disabled(t):
    return any(t.get(k) in ("yes", "industrial", "quarry", "pitch") for k in STOP_TAGS) or any(
        tag.k.startswith(STOP_WORDS) and tag.k.split(":")[1] in
        {"landuse", "man_made", "industrial", "power", "leisure", "sport"} for tag in t
    )


def classify(t, area):
    if disabled(t) or t.get("indoor") == "yes" or t.get("location") == "underground":
        return ""
    if t.get("place") in {"hamlet", "village", "town", "city", "suburb"} and not area:
        return "place"
    if t.get("man_made") in {"chimney", "cooling_tower"}:
        return t["man_made"]
    if t.get("power") == "plant":
        return "plant"
    if t.get("amenity") in {"school", "college"} and area:
        return "school"
    if t.get("leisure") in {"sports_centre", "stadium"} and area:
        return "sports"
    if t.get("leisure") == "pitch" and area:
        return "pitch" if SPORTS.intersection((t.get("sport") or "").split(";")) else ""
    name = " ".join((t.get(k) or "").casefold() for k in ("name", "operator"))
    if any(w in name for w in ("former ", "disused", "abandoned", "closed ", "restored ", "heritage", "museum")):
        return ""
    if t.get("landuse") == "quarry" and area:
        return "quarry"
    if t.get("man_made") in {"mine", "mineshaft"}:
        return "mine"
    if t.get("man_made") == "works" or t.get("industrial") in WORKS or t.get("landuse") == "landfill":
        return "work"
    if t.get("landuse") == "industrial" and area:
        return "industrial"
    if t.get("building") in {"warehouse", "industrial"} and area:
        return "factory"
    return ""


def context_kind(t, area):
    if not area or t.get("building") in {"no", "roof", "construction"}:
        return ""
    if t.get("building"):
        return "building"
    if t.get("natural") == "wood" or t.get("landuse") == "forest":
        return "wood"
    if t.get("natural") == "water" or t.get("landuse") in {"reservoir", "basin"} or t.get("waterway") == "riverbank":
        return "water"
    return ""


def geometry(obj):
    if obj.is_area():
        geom = sh.from_wkb(FACTORY.create_multipolygon(obj))
        if not geom.is_valid:
            geom = sh.make_valid(geom, method="structure", keep_collapsed=False)
        if geom.geom_type not in ("Polygon", "MultiPolygon"):
            return None
    elif obj.is_way():
        geom = sh.from_wkb(FACTORY.create_linestring(obj))
    elif obj.location.valid():
        geom = sh.Point(obj.location.lon, obj.location.lat)
    else:
        return None
    return geom if not geom.is_empty and all(map(math.isfinite, geom.bounds)) else None


def to_grid(geom):
    return sh.set_precision(sh.transform(geom, PROJECTION.transform, interleaved=False), 0.05)


def identity(obj):
    if obj.is_area():
        return f"{'w' if obj.from_way() else 'r'}{obj.orig_id()}"
    return f"{'w' if obj.is_way() else 'n'}{obj.id}"


def write_cache(dest, value):
    dest.parent.mkdir(parents=True, exist_ok=True)
    staged = dest.with_suffix(".part")
    with gzip.open(staged, "wt", compresslevel=3) as f:
        json.dump(value, f, separators=(",", ":"), ensure_ascii=False)
    staged.replace(dest)


def extract(source, output, context=None):
    is_context = context is not None
    folder = "context" if is_context else "sites"
    dest = output / folder / (source.name.removesuffix(".osm.pbf") + ".json.gz")
    stamp = [source.stat().st_size, source.stat().st_mtime_ns, sha256(Path(__file__).read_bytes()).hexdigest()]
    if is_context:
        stamp.append(context[0])
    if dest.is_file():
        with gzip.open(dest, "rt") as f:
            existing = json.load(f)
        if existing.get("stamp") == stamp:
            return source.name, "cached", len(existing["features"])
    selected = osmium.filter.TagFilter(*(CONTEXT_FILTER if is_context else SITE_FILTER))
    area_filter = osmium.filter.TagFilter(*(
        tuple(x for x in CONTEXT_FILTER if x[0] != "highway") if is_context else SITE_FILTER
    ))
    entities = osmium.osm.AREA | (osmium.osm.WAY if is_context else osmium.osm.NODE)
    proc = osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(1))
    proc.with_locations("flex_mem").with_areas(area_filter)
    proc.with_filter(osmium.filter.EntityFilter(entities)).with_filter(selected)
    records = {}
    skipped = 0
    masks = context[1] if is_context else None
    # Reject distant buildings before projection or geometry assembly in Python.
    # Bins are in 0.01 degree cells and are deliberately wider than the pad search.
    for obj in proc:
        t = obj.tags
        area = obj.is_area()
        if is_context and obj.is_way():
            if t.get("highway") not in {"service", "track", "footway"} or disabled(t):
                continue
            if t.get("bridge") not in (None, "no") or t.get("tunnel") not in (None, "no") or t.get("layer") not in (None, "0"):
                continue
            kind = t["highway"]
        else:
            kind = context_kind(t, area) if is_context else classify(t, area)
        if not kind:
            continue
        try:
            if is_context:
                nodes = next(iter(obj.outer_rings())) if area else obj.nodes
                loc = nodes[0].location
                if not loc.valid() or (math.floor(loc.lon * 100), math.floor(loc.lat * 100)) not in masks:
                    # Large rings and long ways can cross the mask without
                    # starting within it. Their other nodes still establish overlap.
                    if not any(n.location.valid() and
                               (math.floor(n.lon * 100), math.floor(n.lat * 100)) in masks for n in nodes):
                        continue
            geom = geometry(obj)
            if geom is None:
                continue
            geom = to_grid(geom)
            if geom.is_empty or (area and geom.area < 0.8):
                continue
            uid = identity(obj)
            attrs = {tag.k: tag.v for tag in t if tag.k in FIELDS}
            rec = Feature(uid, obj.version, kind, attrs, geom)
            records[(uid, kind)] = rec.record()
        except (RuntimeError, ValueError, IndexError, StopIteration, osmium.InvalidLocationError, sh.errors.GEOSException):
            skipped += 1
    result = {"stamp": stamp, "snapshot": str(proc.header.get("osmosis_replication_timestamp") or "unknown"),
              "skipped": skipped, "features": sorted(records.values())}
    write_cache(dest, result)
    return source.name, "built", len(records)


def read(folder):
    features = {}
    for path in sorted(folder.glob("*.json.gz")):
        with gzip.open(path, "rt") as f:
            data = json.load(f)
        for uid, version, kind, tags, wkb in data["features"]:
            key = (uid, kind)
            if key not in features or version > features[key][0]:
                features[key] = version, tags, wkb
    return [
        Feature(uid, v, kind, tags, sh.from_wkb(wkb))
        for (uid, kind), (v, tags, wkb) in features.items()
    ]


def make_mask(output):
    stamps = sha256()
    for path in sorted((output / "sites").glob("*.json.gz")):
        stamps.update(path.name.encode())
        stamps.update(str(path.stat().st_mtime_ns).encode())
    masks = set()
    for f in read(output / "sites"):
        if f.kind not in {"quarry", "work", "mine", "pitch", "industrial", "plant"}:
            continue
        if f.kind == "industrial" and not (f.tags.get("name") or f.tags.get("operator")):
            continue
        if f.kind == "plant" and not f.tags.get("name"):
            continue
        e0, n0, e1, n1 = f.shape.bounds
        if e1 - e0 > 7000 or n1 - n0 > 7000:
            continue
        lon0, lat0, lon1, lat1 = PROJECTION.transform_bounds(e0-100, n0-100, e1+100, n1+100,
                                                              direction="INVERSE")
        for y in range(math.floor(lat0*100), math.floor(lat1*100)+1):
            for x in range(math.floor(lon0*100), math.floor(lon1*100)+1):
                masks.add((x, y))
    return stamps.hexdigest(), masks


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vector", type=Path, required=True)
    p.add_argument("--scratch", type=Path, required=True)
    p.add_argument("--jobs", type=int, choices=(1, 2, 3), default=2)
    p.add_argument("--phase", choices=("sites", "context"), required=True)
    p.add_argument("--region", action="append", default=[])
    a = p.parse_args()
    sources = sorted(a.vector.glob("*.osm.pbf"), key=lambda f: (-f.stat().st_size, f.name))
    if a.region:
        sources = [f for f in sources if f.name.removesuffix(".osm.pbf") in a.region]
    if not sources:
        p.error("No matching PBFs")
    context = make_mask(a.scratch) if a.phase == "context" else None
    if context is not None:
        print("Placement cells", len(context[1]), flush=True)
    with ProcessPoolExecutor(a.jobs) as pool:
        jobs = [pool.submit(extract, f, a.scratch, context) for f in sources]
        for future in as_completed(jobs):
            print(*future.result(), flush=True)


if __name__ == "__main__":
    main()
