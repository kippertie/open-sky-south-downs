"""Assemble regional OSM and OS OpenMap Local landmark evidence in SQLite."""

import argparse
from collections import Counter, defaultdict
import csv
from dataclasses import dataclass
import json
import math
from pathlib import Path
import re
import sqlite3
import time

import numpy as np
from pyproj import Geod, Transformer
import shapely as sh

from classify import CHRISTIAN, WORSHIP, condition, heights, number
from extract import CONTEXT_KINDS, POINT_FIT_KINDS, read_json


HERE = Path(__file__).resolve().parent
RELIGION = frozenset(("church", "cathedral", "minster", "chapel", "abbey",
                      "worship", "ruined_church", "mosque", "synagogue",
                      "temple", "shrine", "pagoda", "gurdwara"))
FORTS = frozenset(("castle", "ruined_castle", "castle_keep", "castle_gate",
                   "fort", "archaeological_site", "keep"))
TOWER_COMPONENTS = frozenset(("religious_tower", "spire", "clock_tower", "castle_keep", "castle_gate",
                              "defensive_wall", "grandstand", "wall", "ruin", "building_part",
                              "roof", "stadium_arch"))
GRID = Transformer.from_crs(4326, 27700, always_xy=True)
GEOD = Geod(ellps="WGS84")
RELIGIOUS_ANNEX = re.compile(
    r"\b(cathedral|minster|abbey|priory|monastery)\s+"
    r"(?:(?:road|street|lane|school|college|museum|visitor|shop|cafe|inn|hotel|tavern|"
    r"library|centre|center|office|park|gardens|house|trust|apartments|lodge|"
    r"gates?|building|court|view|insulation|tea|restaurant|car park)\b)",
    re.I,
)
RELIGIOUS_NAME = re.compile(
    r"\b(cathedral|minster|abbey|priory|monastery|convent|friary|eglwys gadeiriol|abaty|"
    r"priodordy|cathair-eaglais)\s*(?:(?=\s*(?:\(|$))|church\b|of\s+|ruins?\b)",
    re.I,
)


@dataclass
class Feature:
    uid: str
    source: str
    tags: dict
    kind: str
    role: str
    priority: int
    shape: object
    mode: str = ""
    country: str | None = None
    index: int = 0

    @property
    def name(self):
        return self.tags.get("name") or self.tags.get("official_name") or self.tags.get("name:en")

    @property
    def label(self):
        return self.shape.representative_point()

    def __post_init__(self):
        if not self.mode:
            if self.shape.geom_type == "Point":
                self.mode = "location"
            elif self.shape.area:
                self.mode = "boundary" if self.role in ("site", "settlement") else "footprint"
            else:
                self.mode = "alignment"


def ranked(f):
    # Prefer true structural geometries to amenity markers and tagged site
    # boundaries. Among duplicate heritage boundaries prefer the old fabric.
    return (
        {"footprint": 4, "alignment": 3, "boundary": 2, "members": 1, "location": 0}[f.mode],
        int(f.kind in ("ruined_castle", "ruined_church")),
        f.priority,
        int(bool(f.tags.get("historic"))),
        int(bool(f.tags.get("building"))),
        int(bool(f.name)),
        len(f.tags),
    )


def read_regions(raw):
    features, relations, all_links, sources = {}, {}, set(), {}
    for region in sorted(raw.glob("*.json.gz")):
        data = read_json(region)
        source = "osm:" + region.name.removesuffix(".json.gz")
        sources[source] = ("OpenStreetMap", data["source"] | {"geometry_failures": data["geometry_failures"]})
        for uid, tags, kind, role, priority, wkb in data["features"]:
            # Names of neighbouring schools, museums and streets can contain
            # a landmark's name without identifying the landmark itself.
            label = tags.get("name", "")
            if kind in ("cathedral", "minster", "abbey") and (
                    RELIGIOUS_ANNEX.search(label) or label and not RELIGIOUS_NAME.search(label)):
                use = (tags.get("building"), tags.get("building:use"), tags.get("historic"))
                if not WORSHIP.intersection(use):
                    if tags.get("amenity") == "place_of_worship":
                        kind = "church" if tags.get("religion") in CHRISTIAN else "worship"
                    elif tags.get("building") and role == "landmark" and (
                            tags.get("heritage") or tags.get("historic") or tags.get("wikidata")):
                        kind = "historic_building"
                    else:
                        continue
                    priority = 2
            if kind == "castle" and tags.get("castle_type") in ("manor", "palace", "stately_home"):
                kind = "stately_home"
            if tags.get("building") == "roof" and kind in ("highrise", "historic_building"):
                kind, role = "roof", "component"
            if kind == "stadium" and tags.get("roof:shape") in ("round", "arch"):
                dimensions = heights(tags)
                top = dimensions.get("height_m", 0)
                if top >= 55 and dimensions.get("roof_height_m", 0) >= .85 * top:
                    kind, role = "stadium_arch", "component"
            new = Feature(uid, source, tags, kind, role, priority, sh.from_wkb(wkb))
            old = features.get(uid)
            new_score = ranked(new)
            if old is None or (new_score, new.shape.area) > (ranked(old), old.shape.area):
                features[uid] = new
        for uid, (tags, kind, role, priority, members) in data["relations"].items():
            previous = relations.get(uid)
            if previous is None or len(members) > len(previous[-1]):
                relations[uid] = source, tags, kind, role, priority, members
        all_links.update(tuple(link) for link in data["links"])
    if not sources:
        raise ValueError("No regional extractions")
    return features, relations, all_links, sources


def rect_metrics(g):
    if g.area <= 0:
        if g.geom_type == "LineString":
            a, b = g.coords[0], g.coords[-1]
            if a != b:
                return (
                    round(math.atan2(b[1] - a[1], b[0] - a[0]) % math.pi, 6),
                    round(g.length, 2), 0., None, None, None
                )
        return (None,) * 6
    part = max(sh.get_parts(g), key=lambda p: p.area) if g.geom_type == "MultiPolygon" else g
    xy = np.array(part.minimum_rotated_rectangle.exterior.coords)
    edges = np.diff(xy, axis=0)
    lengths = np.hypot(edges[:, 0], edges[:, 1])
    i = int(np.argmax(lengths))
    longest, shortest = lengths[i], min(lengths)
    if shortest <= 0:
        return (None,) * 6
    a = math.atan2(edges[i, 1], edges[i, 0]) % math.pi
    # A square has two equally valid axes. Prefer the heading nearest east.
    if abs(longest - shortest) <= .03 * longest:
        a %= math.pi / 2
    fill = min(1., part.area / (longest * shortest))
    circle = min(1., 4 * math.pi * part.area / part.length**2)
    return (round(a, 6), round(longest, 2), round(shortest, 2), round(g.area, 2),
            round(fill, 4), round(circle, 4))


def grid_direction(f, easting, northing):
    cardinal = {
        "n": 0, "nne": 22.5, "ne": 45, "ene": 67.5,
        "e": 90, "ese": 112.5, "se": 135, "sse": 157.5,
        "s": 180, "ssw": 202.5, "sw": 225, "wsw": 247.5,
        "w": 270, "wnw": 292.5, "nw": 315, "nnw": 337.5,
    }
    raw = f.tags.get("roof:direction")
    if not raw:
        return None
    true_bearing = cardinal.get(raw.strip().lower())
    if true_bearing is None:
        true_bearing = number(raw.rstrip("° "), maximum=360)
    if true_bearing is None:
        return None
    lon, lat = GRID.transform(easting, northing, direction="INVERSE")
    lon, lat, _ = GEOD.fwd(lon, lat, true_bearing, 30)
    east, north = GRID.transform(lon, lat)
    return round(math.degrees(math.atan2(east - easting, north - northing)) % 360, 4)


def assign_countries(features, path):
    if path is None:
        for f in features.values():
            county = f.source.partition(":")[2]
            if f.source.startswith("osm:"):
                f.country = county.title() if county in ("scotland", "wales") else "England"
        return
    from shapely.geometry import shape
    country_shapes = {}
    for entry in json.loads(path.read_text())["features"]:
        name = entry["properties"]["CTRY24NM"]
        if name in ("England", "Scotland", "Wales"):
            country_shapes[name] = shape(entry["geometry"])
    if set(country_shapes) != {"England", "Scotland", "Wales"}:
        raise ValueError("Expected England, Scotland and Wales in the BNG boundary GeoJSON")
    seq = list(features.values())
    labels = sh.point_on_surface([f.shape for f in seq])
    east, north = sh.get_x(labels), sh.get_y(labels)
    for name, outline in country_shapes.items():
        x0, y0, x1, y1 = outline.bounds
        idx = np.where((east >= x0) & (east <= x1) & (north >= y0) & (north <= y1))[0]
        contained = sh.contains_xy(outline, east[idx], north[idx])
        for i in idx[contained]:
            seq[i].country = name
    # A lighthouse or structure on a pier can lie beyond the boundary line.
    for f in seq:
        if f.country is None and f.source.startswith("osm:"):
            county = f.source.partition(":")[2]
            f.country = county.title() if county in ("scotland", "wales") else "England"


def links_from_relations(features, relations, links):
    for relation, (source, tags, kind, role, priority, members) in sorted(relations.items()):
        if relation not in features:
            members_kept = [features[uid] for uid, _ in members if uid in features]
            if not members_kept or role == "settlement":
                continue
            if role == "site":
                # The union/convex hull of members could include wide open land
                # and must not be treated as a mapped site boundary.
                g = sh.union_all([m.shape for m in members_kept])
                if g.is_empty or not all(math.isfinite(v) for v in g.bounds):
                    continue
                features[relation] = Feature(relation, source, tags, kind, "site", priority, g, "members")
            else:
                continue
        parent = features[relation]
        for child, member_role in members:
            if child in features and child != relation:
                if member_role in ("outer", "inner") and parent.mode == "footprint":
                    # These ways supply a multipolygon ring, so a renderer
                    # should not redraw independently extracted ring areas.
                    links.add((relation, child, "ring:" + member_role, 1.))
                else:
                    links.add((relation, child, "member:" + member_role, 1.))


def same_name(a, b):
    if not a.name or not b.name:
        return False
    from unicodedata import normalize
    def key(text):
        return "".join(c for c in normalize("NFKD", text).casefold() if c.isalnum())
    return key(a.name) == key(b.name)


def physically_compatible(a, b):
    if a.kind == b.kind:
        return True
    if a.kind in RELIGION and b.kind in RELIGION:
        return True
    if a.kind in FORTS and b.kind in FORTS:
        return True
    return a.kind in ("civic", "town_hall") and b.kind in ("civic", "town_hall")


def link_spatially(features, links):
    seq = list(features.values())
    outlines = [f for f in seq if f.mode in ("footprint", "boundary") or
                f.mode == "alignment" and f.kind in TOWER_COMPONENTS]
    geoms = [f.shape for f in outlines]
    tree = sh.STRtree(geoms)
    aliases = {}
    for item in seq:
        g = item.shape
        if item.mode == "boundary" and item.kind in CONTEXT_KINDS and 0 < g.area < 1.5e6:
            for i in tree.query(g, predicate="intersects"):
                element = outlines[i]
                if element.uid == item.uid or element.mode not in ("footprint", "alignment"):
                    continue
                if item.kind in RELIGION and element.role != "component" and element.kind not in RELIGION | TOWER_COMPONENTS:
                    continue
                if item.kind in FORTS and element.kind not in FORTS | TOWER_COMPONENTS | {"building", "ruined_church"}:
                    continue
                if item.kind in ("stadium", "sports_ground") and element.kind not in (
                        "stadium", "stadium_arch", "grandstand", "building_part", "building", "roof"):
                    continue
                x = element.shape
                fraction = g.intersection(x).area / x.area if x.area else g.intersection(x).length / x.length
                if fraction >= .70:
                    links.add((item.uid, element.uid, "within_site", round(fraction, 4)))
        if item.mode == "footprint" and item.kind == "building_part" or item.kind in TOWER_COMPONENTS and item.mode in (
                "footprint", "location", "alignment"):
            choices = []
            geom = g.buffer(.4) if g.area == 0 else g
            for i in tree.query(geom, predicate="intersects"):
                parent = outlines[i]
                if parent.uid == item.uid or parent.mode != "footprint" or parent.role != "landmark":
                    continue
                if item.kind in ("spire", "religious_tower") and parent.kind not in RELIGION | {
                        "religious_tower", "spire"}:
                    continue
                if not g.area:
                    share = 1. if parent.shape.covers(item.label) else .5
                else:
                    share = g.intersection(parent.shape).area / g.area
                if share >= .69:
                    choices.append((share, -parent.shape.area, parent.uid))
            if choices:
                coverage, _, parent = max(choices)
                links.add((parent, item.uid, "roof_component", round(coverage, 4)))
        if item.mode == "location" and item.role == "cue":
            best = None
            g = item.shape
            for i in tree.query(g.buffer(7), predicate="intersects"):
                candidate = outlines[i]
                if not physically_compatible(item, candidate):
                    continue
                if candidate.mode == "boundary" and candidate.kind not in CONTEXT_KINDS and not same_name(item, candidate):
                    continue
                d = g.distance(candidate.shape)
                match = same_name(item, candidate)
                if d > (7 if match else .2):
                    continue
                if item.name and candidate.name and not match and candidate.shape.area > 4000:
                    # A separately labelled building/POI may live on the same grounds.
                    if item.tags.get("wikidata") != candidate.tags.get("wikidata") or not item.tags.get("wikidata"):
                        continue
                score = (int(match), -d, ranked(candidate), -candidate.shape.area, candidate.uid)
                if best is None or score > best:
                    best = score
            if best is not None:
                aliases[item.uid] = best[-1]
    return aliases


def duplicate_entities(features, aliases, links):
    same_wikidata = defaultdict(list)
    for item in features.values():
        if item.role != "settlement" and item.tags.get("wikidata"):
            same_wikidata[item.tags["wikidata"]].append(item)
    for group in same_wikidata.values():
        if len(group) <= 1:
            continue
        group.sort(key=lambda f: (ranked(f), f.uid), reverse=True)
        for smaller in group[1:]:
            for better in group:
                if smaller is better:
                    break
                if (better.kind in TOWER_COMPONENTS or smaller.kind in TOWER_COMPONENTS) and better.kind != smaller.kind:
                    continue
                if better.shape.distance(smaller.shape) <= 35 and physically_compatible(better, smaller):
                    aliases[smaller.uid] = better.uid
                    break
    for parent, child, reason, _ in links:
        if reason == "ring:outer" and features[child].mode == "footprint" and (
                physically_compatible(features[parent], features[child]) and
                not features[child].tags.get("building:part")):
            aliases[child] = parent
    for uid, alias in list(aliases.items()):
        visited = {uid}
        while alias in aliases and alias not in visited:
            visited.add(alias)
            alias = aliases[alias]
        if alias in visited:
            # Preserve both records if two source associations disagree.
            for member in visited:
                aliases.pop(member, None)
        else:
            aliases[uid] = alias
    return aliases


def filter_links(features, links):
    return {(parent, child, reason, score) for parent, child, reason, score in links
            if parent in features and child in features and parent != child}


def best_fit_links(features, links, aliases):
    candidates = defaultdict(list)
    keep = set()
    for parent, child, reason, weight in links:
        if reason != "point_fit":
            keep.add((parent, child, reason, weight))
        else:
            candidates[parent].append((child, weight))
    for parent, choices in candidates.items():
        if parent in aliases:
            continue
        mark = features[parent]
        rank = sorted((not features[child].shape.covers(mark.shape),
                       not same_name(mark, features[child]), dist,
                       features[child].shape.area, child)
                      for child, dist in choices)
        near, different_name, dist, area, child = rank[0]
        if near and different_name and (dist > 3 or len(rank) > 1 and rank[1][2] - dist < 2):
            continue
        if not near and len(rank) > 1 and not rank[1][0] and different_name and rank[1][1]:
            # Conflicting containing roofs have no single safe fallback.
            continue
        keep.add((parent, child, "osm_footprint", round(dist, 3)))
    return keep


def add_previous_csv(db, features, path):
    if path is None:
        return
    placements = defaultdict(int)
    insert = []
    with path.open(newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            uid = row["osm"]
            if uid in features:
                insert.append((features[uid].index, placements[uid], row["role"], float(row["e"]),
                               float(row["n"]), float(row["angle_rad"]), float(row["length"]),
                               float(row["width"]), float(row["eaves"]), float(row["top"]),
                               int(row["flags"]), row["source"]))
                placements[uid] += 1
    db.executemany("INSERT INTO previous_architecture VALUES (?,?,?,?,?,?,?,?,?,?,?,?)", insert)


def add_features(db, features, aliases, links):
    attached = {child for parent, child, reason, score in links
                if reason.startswith(("member:", "within_site", "roof_component", "osm_footprint"))}
    ordered = sorted(features)
    for index, uid in enumerate(ordered, 1):
        features[uid].index = index
    rows, bounds, duplicate_links = [], [], []
    for uid in ordered:
        f = features[uid]
        e, n = f.label.coords[0]
        extent = f.shape.bounds
        h = heights(f.tags)
        rows.append((
            f.index, uid, f.source, f.country, f.name, f.kind, f.role, f.priority, f.mode,
            round(e, 3), round(n, 3), sh.to_wkb(f.shape, byte_order=1), *rect_metrics(f.shape),
            condition(f.tags), *(h.get(k) for k in (
                "height_m", "min_height_m", "roof_height_m", "eaves_m", "levels", "min_level",
                "roof_levels", "width_m", "diameter_m")),
            grid_direction(f, e, n), json.dumps(f.tags, sort_keys=True, ensure_ascii=False, separators=(",", ":")),
            int(uid in attached)
        ))
        bounds.append((f.index, extent[0], extent[2], extent[1], extent[3]))
        if uid in aliases:
            duplicate_links.append((features[aliases[uid]].index, f.index))
    db.executemany(
        """INSERT INTO feature(
          id,uid,source_id,country,name,kind,role,priority,geometry_role,easting,northing,geom,
          angle_rad,major_m,minor_m,area_m2,rectangle_fill,circularity,condition,
          height_m,min_height_m,roof_height_m,eaves_m,levels,min_level,roof_levels,width_m,diameter_m,
          roof_direction_grid,tags,attached) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
        rows
    )
    db.executemany("INSERT INTO feature_bbox VALUES (?,?,?,?,?)", bounds)
    db.executemany("UPDATE feature SET duplicate_of=? WHERE id=?", duplicate_links)
    # Combine repeated evidence for the same reason and keep the strongest overlap.
    evidence = {}
    for parent, child, reason, score in links:
        key = (features[parent].index, features[child].index, reason)
        evidence[key] = max(score, evidence.get(key, -math.inf))
    db.executemany("INSERT INTO link VALUES (?,?,?,?)", ((*key, value) for key, value in sorted(evidence.items())))


def metadata(db):
    data = {
        "schema": "open-sky-xc-town-evidence-v1",
        "crs": "EPSG:27700",
        "units": "metres; heights on feature are OSM tags above ground unless min_height",
        "openstreetmap_attribution": "© OpenStreetMap contributors. Extracts via Geofabrik.",
        "openstreetmap_license": "https://opendatacommons.org/licenses/odbl/1-0/",
        "os_attribution": "Contains OS data © Crown copyright and database right 2026.",
        "public_sector_license": "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/",
        "geometry": "Little-endian WKB. Site boundaries and member unions are not building footprints.",
    }
    db.executemany("INSERT INTO metadata VALUES (?,?)", sorted(data.items()))


def run(args):
    start = time.monotonic()
    features, relations, links, sources = read_regions(args.raw)
    print("OSM inventory", len(features), "features", len(relations), "relations", flush=True)
    links_from_relations(features, relations, links)
    if args.vector:
        from osmatch import regional_important_points
        regional_important_points(args.vector, features, sources, Feature)
    assign_countries(features, args.countries)
    aliases = link_spatially(features, links)
    links = filter_links(features, links)
    aliases = duplicate_entities(features, aliases, links)
    links = best_fit_links(features, links, aliases)
    print("Evidence", len(links), "links", len(aliases), "aliases", flush=True)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temp = args.output.with_suffix(args.output.suffix + ".part")
    if temp.exists():
        temp.unlink()
    with sqlite3.connect(temp) as db:
        db.executescript((HERE / "schema.sql").read_text())
        db.execute("PRAGMA cache_size=-80000")
        metadata(db)
        db.executemany("INSERT INTO source VALUES (?,?,?)", (
            (key, family, json.dumps(value, ensure_ascii=False, sort_keys=True))
            for key, (family, value) in sorted(sources.items())
        ))
        add_features(db, features, aliases, links)
        add_previous_csv(db, features, args.previous)
        if args.vector:
            from osmatch import join
            join(db, args.vector, features, aliases)
        if db.execute("PRAGMA foreign_key_check").fetchone() is not None:
            raise RuntimeError("Dangling catalogue key")
        db.execute("ANALYZE")
        db.commit()
        verdict = db.execute("PRAGMA quick_check").fetchone()[0]
        if verdict != "ok":
            raise RuntimeError(verdict)
    temp.replace(args.output)
    print("Finished", args.output, args.output.stat().st_size, round(time.monotonic() - start, 1), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--vector", type=Path, help="OS OpenMap Local shapefile directory")
    parser.add_argument("--countries", type=Path, help="ONS national boundaries in EPSG:27700")
    parser.add_argument("--previous", type=Path, help="Previous architecture.csv placement ledger")
    args = parser.parse_args()
    run(args)


if __name__ == "__main__":
    main()
