"""Extract British National Grid landmark evidence from regional OSM PBFs."""

import argparse
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor, as_completed
import gzip
import io
import json
import math
from pathlib import Path
import time

import osmium
from pyproj import Transformer
import shapely as sh

from classify import EXTRACT_KEYS, MISSING, PRIVATE_BUILDINGS, classification, structure_tags


REVISION = 2
PROJECTION = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
CONTEXT_KINDS = frozenset(("abbey", "cathedral", "minster", "castle", "fort", "ruined_castle",
                           "ruined_church", "stately_home", "stadium", "sports_ground",
                           "industrial_site", "building_site", "archaeological_site"))
POINT_FIT_KINDS = frozenset(("church", "worship", "chapel", "cathedral", "minster",
                             "abbey", "castle", "stately_home", "town_hall", "civic",
                             "historic_building", "highrise", "ruined_church"))
CONTEXT_TAGS = osmium.filter.KeyFilter("building", "building:part", "barrier", "historic")
BOUNDS = (-110000, -50000, 710000, 1260000)


def code(obj):
    return ("n" if obj.is_node() else "w" if obj.is_way() else "r") + str(obj.id)


def geometry(obj, mode):
    if mode == "point":
        if obj.location.valid():
            return sh.Point(*PROJECTION.transform(obj.location.lon, obj.location.lat))
        return
    method = FACTORY.create_multipolygon if mode == "area" else FACTORY.create_linestring
    try:
        g = sh.from_wkb(method(obj))
    except (RuntimeError, ValueError, osmium.InvalidLocationError):
        return
    return sh.transform(g, PROJECTION.transform, interleaved=False)


def clean(g, mode):
    if g is None or g.is_empty or not all(math.isfinite(v) for v in g.bounds):
        return None
    x0, y0, x1, y1 = g.bounds
    if x1 < BOUNDS[0] or y1 < BOUNDS[1] or x0 > BOUNDS[2] or y0 > BOUNDS[3]:
        return None
    if mode == "area":
        if not g.is_valid:
            g = sh.make_valid(g)
            polygons = [p for p in sh.get_parts(g) if p.geom_type in ("Polygon", "MultiPolygon")]
            if not polygons:
                return None
            g = sh.union_all(polygons)
        if g.area < .12:
            return None
    if mode == "line" and g.length < .4:
        return None
    g = sh.set_precision(g, .01)
    return None if g.is_empty else g


def write_json(path, data):
    temp = path.with_suffix(path.suffix + ".part")
    with temp.open("wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", filename="", mtime=0,
                                              compresslevel=4) as compressed:
        with io.TextIOWrapper(compressed, encoding="utf-8") as stream:
            json.dump(data, stream, separators=(",", ":"), ensure_ascii=False)
            stream.write("\n")
    temp.replace(path)


def read_json(path):
    with gzip.open(path, "rt", encoding="utf-8") as stream:
        return json.load(stream)


def header_for(source):
    metadata = source.with_name(source.name + ".meta")
    header = osmium.FileProcessor(source).header
    stat = source.stat()
    return {
        "filename": source.name,
        "source_bytes": stat.st_size,
        "mtime_ns": stat.st_mtime_ns,
        "pbf_timestamp": header.get("osmosis_replication_timestamp"),
        "geofabrik": json.loads(metadata.read_text()) if metadata.exists() else {},
        "revision": REVISION,
    }


def tagged_objects(source):
    processor = (
        osmium.FileProcessor(source)
        .with_locations("flex_mem")
        .with_areas(osmium.filter.KeyFilter(*EXTRACT_KEYS))
        .with_filter(osmium.filter.KeyFilter(*EXTRACT_KEYS))
    )
    features, relations, failures = {}, {}, Counter()
    for obj in processor:
        tags = structure_tags(obj.tags)
        if not tags:
            continue
        if obj.is_area():
            ident = ("w" if obj.from_way() else "r") + str(obj.orig_id())
            mode = "area"
        else:
            ident = code(obj)
            mode = "point" if obj.is_node() else "line" if obj.is_way() else "relation"
        info = classification(tags, mode)
        if info is None:
            continue
        if mode == "relation":
            if obj.tags.get("type") in ("site", "building", "multipolygon", "boundary"):
                members = [[member.type + str(member.ref), member.role] for member in obj.members
                           if member.type in ("n", "w", "r")]
                if members:
                    relations[ident] = (tags, info.kind, info.role, info.priority, members)
            continue
        if info.kind == "building_part" and mode in ("line", "point"):
            continue
        if mode == "line" and obj.is_closed() and tags.get("area") != "no" and tags.get("barrier") not in (
                "wall", "city_wall", "retaining_wall"):
            # The assembled area with any interior rings will follow.
            continue
        if mode == "line" and info.kind not in (
                "defensive_wall", "ruin", "ruined_castle", "ruined_church", "castle_gate",
                "castle_keep", "grandstand"):
            continue
        if mode == "area" and (tags.get("area") == "no" or info.kind == "defensive_wall" and
                                not tags.get("building") and tags.get("area") != "yes"):
            continue
        if mode != "area" and info.kind == "industrial" and not tags.get("name"):
            continue
        g = clean(geometry(obj, mode), mode)
        if g is None:
            failures[(info.kind, mode)] += 1
            continue
        if info.kind == "industrial" and mode == "area" and not tags.get("name") and g.area < 2000:
            continue
        if info.kind == "civic" and not tags.get("name") and (mode != "area" or g.area < 850):
            continue
        if info.kind == "monument" and mode == "point" and not any(
                tags.get(tag) for tag in ("height", "wikidata", "wikipedia", "heritage")):
            continue
        if info.kind in ("storage_tank", "silo") and mode == "area" and g.area < 50:
            continue
        if g.area > 8e6 and info.role != "settlement":
            continue
        record = (tags, info.kind, info.role, info.priority, g)
        if ident not in features or mode == "area":
            features[ident] = record
    return features, relations, failures


def context_candidates(features):
    for ident, (tags, kind, role, priority, geom) in features.items():
        if role == "site" and kind in CONTEXT_KINDS and geom.area and geom.area < 1.5e6:
            yield ident, geom, False
        elif role == "cue" and kind in POINT_FIT_KINDS:
            yield ident, geom.buffer(9), True


def search_cells(targets, step=250):
    cells = set()
    # Reserve a margin for building outlines whose first vertex is far from the
    # mapped marker. A generic roof longer than this is usually already tagged.
    margin = 170
    for search, _ in targets:
        l, b, r, t = search.bounds
        for x in range(int((l - margin) // step), int((r + margin) // step) + 1):
            for y in range(int((b - margin) // step), int((t + margin) // step) + 1):
                cells.add((x, y))
    return cells


def relation_context(relations):
    result = defaultdict(list)
    for relation, (_, kind, role, _, members) in relations.items():
        if kind in CONTEXT_KINDS and role == "site":
            for member, member_role in members:
                if member.startswith("w") and member_role not in ("label", "admin_centre"):
                    result[member].append((relation, member_role))
    return result


def attach_context(source, features, relations):
    targets = list(context_candidates(features))
    search = [(g, is_point) for _, g, is_point in targets]
    polygons = [g for g, _ in search]
    tree = sh.STRtree(polygons)
    cells = search_cells(search)
    explicit = relation_context(relations)
    # Generic building ways suffice for point fitting and site context.
    # Complex tagged multipolygon buildings were assembled in tagged_objects.
    # Here a second area pass preserves holes for generic multipolygons too.
    processor = (osmium.FileProcessor(source)
                 .with_locations("flex_mem")
                 .with_areas(osmium.filter.KeyFilter("building", "building:part"))
                 .with_filter(CONTEXT_TAGS))
    added, links = {}, set()
    for obj in processor:
        if obj.is_area():
            ident = ("w" if obj.from_way() else "r") + str(obj.orig_id())
            mode = "area"
        elif obj.is_way():
            ident = code(obj)
            mode = "line"
        else:
            continue
        if ident in features:
            continue
        tags = obj.tags
        building = tags.get("building")
        part = tags.get("building:part")
        wall = tags.get("barrier")
        ruin = tags.get("historic") == "ruins" or tags.get("ruins") == "yes"
        if (building is None or building in MISSING or building in PRIVATE_BUILDINGS) and (
                part is None or part in MISSING) and not ruin and wall not in (
                "wall", "city_wall", "retaining_wall"):
            continue
        if mode == "line" and wall not in ("wall", "city_wall", "retaining_wall") and not ruin:
            continue
        if mode == "area" and tags.get("area") == "no":
            continue
        if mode == "area" and wall and not building and tags.get("area") != "yes":
            continue
        if mode == "line" and obj.is_closed() and not wall and tags.get("area") != "no":
            continue
        # Test an outline vertex before constructing and projecting the full geometry.
        try:
            first = next(iter(obj.outer_rings()))[0] if mode == "area" else obj.nodes[0]
            if not first.location.valid():
                continue
            x, y = PROJECTION.transform(first.location.lon, first.location.lat)
        except (IndexError, StopIteration, osmium.InvalidLocationError):
            continue
        if (int(x // 250), int(y // 250)) not in cells and ident not in explicit:
            continue
        g = clean(geometry(obj, mode), mode)
        if g is None or g.area > 100000 or g.length > 3000:
            continue
        memberships = []
        for index in tree.query(g, predicate="intersects"):
            parent, search_shape, is_point = targets[index]
            _, kind, _, _, parent_geometry = features[parent]
            if is_point:
                if mode != "area" or not 20 <= g.area <= 24000 or g.distance(parent_geometry) > 5:
                    continue
                memberships.append((parent, "point_fit", float(g.distance(parent_geometry))))
            else:
                if mode == "area":
                    share = g.intersection(search_shape).area / g.area
                    if share < .70 or g.area < 3 and not ruin:
                        continue
                else:
                    if kind not in ("castle", "ruined_castle", "fort", "ruined_church", "abbey", "archaeological_site"):
                        continue
                    if wall == "retaining_wall" or g.length < 2.5:
                        continue
                    share = g.intersection(search_shape).length / g.length
                    if share < .69:
                        continue
                memberships.append((parent, "within_site", round(share, 4)))
        memberships.extend((parent, "member:" + role, 1.) for parent, role in explicit.get(ident, ()))
        if not memberships:
            continue
        safe_tags = structure_tags(tags)
        if not safe_tags:
            continue
        overlap_wall = mode == "line" and bool(wall)
        kind = "wall" if overlap_wall else "ruin" if ruin else "building_part" if part else "building"
        added[ident] = (safe_tags, kind, "component", 1, g)
        links.update((parent, ident, reason, score) for parent, reason, score in memberships)
    return added, links


def extract(source, raw, with_context):
    started = time.monotonic()
    path = raw / source.name.replace(".osm.pbf", ".json.gz")
    header = header_for(source)
    header["with_context"] = with_context
    if path.exists():
        if read_json(path)["source"] == header:
            return source.name, "cached", 0
    features, relations, failures = tagged_objects(source)
    links = ()
    if with_context:
        added, links = attach_context(source, features, relations)
        features.update(added)
    # Use little-endian WKB, preserving independent polygons and holes.
    rows = [[ident, tags, kind, role, priority, sh.to_wkb(geom, hex=True, byte_order=1)]
            for ident, (tags, kind, role, priority, geom) in sorted(features.items())]
    write_json(path, {
        "source": header,
        "features": rows,
        "relations": relations,
        "links": sorted(links),
        "geometry_failures": {" ".join(key): n for key, n in sorted(failures.items())},
    })
    return source.name, len(rows), round(time.monotonic() - started, 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vector", type=Path)
    parser.add_argument("raw", type=Path)
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--only", nargs="+")
    parser.add_argument("--no-context", action="store_true")
    args = parser.parse_args()
    args.raw.mkdir(parents=True, exist_ok=True)
    source_paths = sorted(args.vector.glob("*.osm.pbf"))
    if args.only:
        order = {name: i for i, name in enumerate(args.only)}
        source_paths = sorted((p for p in source_paths if p.name[:-8] in order),
                              key=lambda p: order[p.name[:-8]])
        if len(source_paths) != len(order):
            parser.error("One or more named PBFs are missing")
    if not source_paths:
        parser.error("No OSM PBFs found")
    with ProcessPoolExecutor(max_workers=args.jobs) as pool:
        tasks = [pool.submit(extract, path, args.raw, not args.no_context)
                 for path in source_paths]
        for task in as_completed(tasks):
            print(*task.result(), flush=True)


if __name__ == "__main__":
    main()
