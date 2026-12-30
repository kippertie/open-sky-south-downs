"""Select important English landmark gaps for the next one-metre LiDAR pass."""

import argparse
from collections import Counter
from contextlib import chdir
from dataclasses import dataclass
import json
import math
from pathlib import Path
import re
import sys

import shapely as sh
from shapely.geometry import mapping, shape
from shapely.prepared import prep

from catalogue import SELECT, components, connect, landmark
from extract import read_json


MANUAL_PRIORITY = {
    "w37621913",  # Carisbrooke Castle
    "w345876461",  # Appuldurcombe House
    "r1578648",  # Osborne House
    "r70978",  # Quarr Abbey
    "r3851561",  # Hurst Castle
    "w108538775",  # Yarmouth Castle
    "r1515613",  # Berkeley Castle
    "r6941053",  # Leeds Castle
    "w231443457",  # Chilham Castle
    "w28021345",  # Canterbury Cathedral
    "w94653456",  # Rochester Cathedral
}
SIGNATURE_BRIDGES = frozenset((
    "w1009751001", "w105572903", "w1113626609", "w1179810621", "w1225161044",
    "w123101058", "w20003982", "w24729277", "w259080039", "w28871632",
    "w353065606", "w3578235", "w378541210", "w398032977", "w470680885",
    "w511816111", "w532680444", "w560206588", "w612010567", "w662180416",
    "w672053667", "w934488819",
))

GROUPS = {
    "religious": {"cathedral": 145, "minster": 137, "abbey": 110, "ruined_church": 104,
                  "church": 85, "religious_tower": 77, "spire": 85, "chapel": 70,
                  "mosque": 84, "temple": 79, "worship": 72},
    "fortified": {"castle": 124, "ruined_castle": 121, "fort": 105, "castle_keep": 103,
                   "castle_gate": 99, "keep": 102},
    "civic": {"stately_home": 116, "town_hall": 89, "clock_tower": 102, "observatory": 84,
              "highrise": 93, "civic": 80, "monument": 81, "historic_building": 80, "ruin": 79},
    "coastal_and_towers": {"lighthouse": 110, "water_tower": 88, "windmill": 91,
                           "observation_tower": 99, "tower": 82},
    "industrial": {"chimney": 84, "industrial": 84, "industrial_site": 80,
                   "cooling_tower": 113, "gasometer": 95, "silo": 79},
    "stadia": {"stadium": 104, "grandstand": 85},
    "bridge": {"bridge": 105},
}
WEIGHTS = {"religious": .29, "fortified": .23, "civic": .18, "coastal_and_towers": .041,
           "industrial": .034, "stadia": .055, "bridge": .17}
KINDS = {kind: group for group, scores in GROUPS.items() for kind in scores}
STRONG_NONAME = frozenset(("highrise", "church", "clock_tower", "water_tower", "spire",
                            "chimney", "cooling_tower", "lighthouse"))
SITE_KINDS = frozenset(("castle", "ruined_castle", "fort", "abbey", "ruined_church", "stadium",
                         "industrial_site", "stately_home"))
MIN_SHAPE = {
    "church": 360, "religious_tower": 38, "spire": 20, "chapel": 160, "ruined_church": 150,
    "highrise": 300, "historic_building": 310, "ruin": 240, "fort": 900, "castle": 170,
    "ruined_castle": 96, "stately_home": 280, "stadium": 2100, "grandstand": 1000,
    "industrial": 2400, "industrial_site": 2800, "chimney": 19, "silo": 200, "water_tower": 55,
    "civic": 650, "worship": 380, "clock_tower": 9, "lighthouse": 8, "town_hall": 85,
}
EARTHWORK_NAME = re.compile(r"\b(castle hill|castle mound|castle earthworks|castle field|castle site)\b", re.I)


@dataclass(frozen=True)
class Candidate:
    uid: str
    name: str
    kind: str
    group: str
    outline: object
    evidence: str
    score: float
    manual: bool = False

    @property
    def centre(self):
        return self.outline.representative_point()


def source_plan(code, countries):
    # Reuse the first pass's target preparation so that pending blocks count
    # as covered while they're still being downloaded.
    sys.path.insert(0, str(code / "atlas"))
    try:
        from ceh import prepare
        with chdir(code):
            plan = prepare(countries)
    finally:
        sys.path.pop(0)
    return sh.union_all([g for g, _ in plan])


def visible_estimate(f):
    return max(f.mapped_dimensions.get("height_m", 0),
               f.mapped_dimensions.get("levels", 0) * 3.1)


def site_fabric(db, f, manual):
    solids = []
    alignments = []
    for reason, _, child in components(db, f.uid):
        if not reason.startswith(("within_site", "member:", "roof_component")):
            continue
        if child.footprint is not None and child.role in ("landmark", "component"):
            solids.append(child.footprint)
        elif child.geometry_role == "alignment" and child.kind in ("wall", "defensive_wall"):
            alignments.append(child.geometry)
    if solids:
        out = sh.union_all(solids + [line.buffer(.6, cap_style="flat") for line in alignments])
        if not out.is_empty and out.area >= 35 and out.convex_hull.area <= 400000:
            return out, "mapped_site_fabric"
    if manual and f.geometry_role == "boundary" and f.geometry.area <= 320000:
        return f.geometry, "mapped_site_boundary"
    return None, None


def interest_score(f, area, height, parts, manual):
    # Surface demand rises with visible height and size, but prevents one
    # enormous industrial site from displacing a whole town skyline.
    heritage = 10 if f.tags.get("heritage") else 0
    identified = 6 if f.tags.get("wikidata") else 0
    famous = 4 if f.tags.get("wikipedia") else 0
    size = min(16, max(0, 3.3 * math.log2(max(1, area / 150))))
    vertical = min(31, height / 3)
    details = min(9, parts * 1.8)
    previously_modelled = 8 if f.prior_placements else 0
    base = GROUPS[KINDS[f.kind]][f.kind]
    return (base + heritage + identified + famous + size + vertical + details
            - previously_modelled + (100 if manual else 0))


def choose_buildings(db, expected):
    q = ",".join("?" for _ in KINDS)
    sql = SELECT + f"""
    WHERE f.country='England' AND f.duplicate_of IS NULL AND f.role!='settlement'
      AND f.role!='component' AND f.priority>=2 AND f.kind IN ({q})
    """
    for row in db.execute(sql, tuple(sorted(KINDS))):
        f = landmark(row)
        manual = f.uid in MANUAL_PRIORITY
        source = f.footprint_source
        if (not manual and f.kind in ("castle", "ruined_castle", "fort") and
                f.role == "site" and f.name and EARTHWORK_NAME.search(f.name)):
            continue
        if not manual and expected.covers(f.geometry.representative_point()):
            continue
        height = visible_estimate(f)
        if not manual and not f.name and not (f.kind in STRONG_NONAME and height >= 25):
            continue
        if f.footprint is not None:
            outline = f.footprint
        elif f.role == "site" and f.kind in SITE_KINDS:
            outline, source = site_fabric(db, f, manual)
        else:
            continue
        if outline is None or not outline.area or outline.area > 350000:
            continue
        if not manual and outline.area < MIN_SHAPE.get(f.kind, 45):
            continue
        if f.kind in ("church", "worship", "chapel") and not manual and (
                height < 20 and outline.area < 750 and not f.tags.get("heritage")):
            continue
        if f.kind == "industrial" and not manual and height < 20 and not (
                f.tags.get("wikidata") or f.tags.get("heritage") or f.tags.get("historic")):
            continue
        if f.kind == "highrise" and not manual and height < 38:
            continue
        if not manual and expected.covers(outline.representative_point()):
            continue
        parts = db.execute("""
            SELECT count(DISTINCT l.child) FROM link l JOIN feature f ON f.id=l.parent
            WHERE f.uid=? AND l.reason IN ('roof_component','within_site')
        """, (f.uid,)).fetchone()[0]
        score = interest_score(f, outline.area, height, parts, manual)
        yield Candidate(f.uid, f.name or f.kind.replace("_", " "), f.kind, KINDS[f.kind],
                        outline, source, score, manual)


def choose_bridges(bridges, expected, england):
    for uid, name, span, conserved, tags, wkb in read_json(bridges)["features"]:
        g = sh.from_wkb(wkb)
        if span < 85 and not conserved or g.is_empty or g.length > 8000:
            continue
        label = g.representative_point()
        if expected.covers(label) or not england.covers(label):
            continue
        score = GROUPS["bridge"]["bridge"] + min(24.0, span / 53) + (8 if conserved else 0)
        score += 7 if tags.get("bridge:structure") in ("suspension", "cable-stayed", "arch") else 0
        if uid in SIGNATURE_BRIDGES:
            score += 70
        yield Candidate(uid, name, "bridge", "bridge", g, "named_osm_bridge", score,
                        uid in SIGNATURE_BRIDGES)


def collect_candidates(buildings, bridges, limit):
    candidates = sorted([*buildings, *bridges], key=lambda c: (-c.score, c.uid))
    by_group = Counter()
    accepted = []
    locations = {}
    names = {}
    seen = set()

    def insert(item):
        if item.uid in seen:
            return False
        label = item.centre
        coordinate = (math.floor(label.x / 800), math.floor(label.y / 800))
        neighbours = [p for a in (-1, 0, 1) for b in (-1, 0, 1)
                      for p in locations.get((coordinate[0] + a, coordinate[1] + b), ())]
        if not item.manual and any(label.distance(p) < 335 for p in neighbours):
            return False
        key = item.name.casefold()
        if any(label.distance(p) < 1250 for p in names.get(key, ())):
            return False
        seen.add(item.uid)
        accepted.append(item)
        names.setdefault(key, []).append(label)
        locations.setdefault(coordinate, []).append(label)
        by_group[item.group] += 1
        return True

    for item in candidates:
        if item.manual or by_group[item.group] < round(WEIGHTS[item.group] * limit):
            insert(item)
        if len(accepted) >= limit:
            return accepted
    for item in candidates:
        insert(item)
        if len(accepted) >= limit:
            return accepted
    return accepted


def polygon_buffer(geometry, distance):
    envelope = sh.buffer(geometry, distance, quad_segs=5)
    if envelope.geom_type == "MultiPolygon":
        # One AOI per landmark. Widely disjoint satellite buildings need one
        # contiguous envelope for deterministic tile selection.
        envelope = envelope.convex_hull
    if envelope.is_empty or not envelope.is_valid or envelope.geom_type != "Polygon":
        raise ValueError("Expected a valid priority AOI polygon")
    return envelope


def output_features(accepted, priority, buffer_m):
    for item in accepted:
        geometry = polygon_buffer(item.outline, buffer_m)
        centre = item.centre
        yield {
            "type": "Feature",
            "properties": {
                "priority": priority,
                "uid": item.uid,
                "name": item.name,
                "kind": item.kind,
                "easting": round(centre.x, 2),
                "northing": round(centre.y, 2),
                "evidence": item.evidence,
                "buffer_m": buffer_m,
            },
            "geometry": mapping(geometry),
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalogue", type=Path)
    parser.add_argument("bridges", type=Path)
    parser.add_argument("atlas_source", type=Path)
    parser.add_argument("countries", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--limit", type=int, default=420)
    parser.add_argument("--buffer-m", type=int, default=240)
    args = parser.parse_args()
    if not 350 <= args.limit <= 500 or not 200 <= args.buffer_m <= 300:
        parser.error("Expected 350–500 priority sites and a 200–300 m buffer")
    countries = args.countries.resolve()
    plan = source_plan(args.atlas_source.resolve(), countries)
    # The first pass rasterises all intersecting 256 m blocks. This small
    # allowance accounts for the building-centre footprint of edge tiles.
    expected = prep(plan.buffer(115, quad_segs=3))
    england = prep(sh.union_all([
        shape(f["geometry"]) for f in json.loads(countries.read_text())["features"]
        if f["properties"]["CTRY24NM"] == "England"
    ]).buffer(175))
    with connect(args.catalogue) as db:
        buildings = list(choose_buildings(db, expected))
    bridges = list(choose_bridges(args.bridges, expected, england))
    accepted = collect_candidates(buildings, bridges, args.limit)
    if len(accepted) < args.limit:
        raise RuntimeError(f"Only {len(accepted)} eligible sites after geometric filtering")
    rows = list(output_features(accepted, 5, args.buffer_m))
    area_km2 = sh.union_all([shape(feature["geometry"]) for feature in rows]).area / 1_000_000
    data = {
        "type": "FeatureCollection",
        "crs": {"type": "name", "properties": {"name": "EPSG:27700"}},
        "source_attribution": "© OpenStreetMap contributors via Geofabrik. Contains OS data © Crown copyright and database right 2026.",
        "features": rows,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temp = args.output.with_suffix(args.output.suffix + ".part")
    temp.write_text(json.dumps(data, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")
    temp.replace(args.output)
    print("Published", len(rows), "priority areas", round(area_km2, 1), "km²",
          dict(Counter(item.group for item in accepted)), flush=True)
    missing = MANUAL_PRIORITY - {item.uid for item in accepted}
    if missing:
        print("Manual IDs represented by another canonical site or geometry", ", ".join(sorted(missing)), flush=True)


if __name__ == "__main__":
    main()
