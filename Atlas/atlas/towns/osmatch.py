"""Join OS OpenMap Local landmark points and surveyed building footprints."""

from collections import defaultdict
import json

import numpy as np
from pyogrio import read_info
from pyogrio.raw import read
import shapely as sh

from classify import NAME_CATHEDRAL, NAME_MINSTER


POINT_SIZE = {
    "church": (35, 4500), "chapel": (20, 1600), "worship": (25, 4000),
    "cathedral": (160, 22000), "abbey": (70, 15000), "minster": (100, 16000),
    "town_hall": (75, 35000), "civic": (75, 65000), "historic_building": (40, 20000),
    "stately_home": (85, 50000), "highrise": (25, 35000),
    "water_tower": (5, 450), "lighthouse": (5, 450), "windmill": (10, 550),
    "clock_tower": (4, 320), "observation_tower": (4, 450),
    "tower": (5, 320), "religious_tower": (4, 240), "spire": (4, 145),
    "chimney": (4, 240), "silo": (6, 1300), "storage_tank": (14, 8500),
    "cooling_tower": (75, 13500), "gasometer": (40, 14500),
    "stadium": (1500, 150000), "castle_keep": (10, 2500), "castle_gate": (5, 650),
}
NEAR_FIT_KINDS = frozenset(("church", "chapel", "worship", "cathedral", "abbey",
                            "minster", "town_hall", "stately_home", "lighthouse",
                            "windmill", "water_tower", "cooling_tower"))


def provenance(path, layer, info):
    return {
        "file": path.name,
        "layer": layer,
        "crs": info["crs"],
        "features_in_sheet": info["features"],
        "bytes": {ext: path.with_suffix(ext).stat().st_size for ext in (".shp", ".shx", ".dbf", ".prj")},
        "attribution": "Contains OS data © Crown copyright and database right 2026.",
        "license": "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/",
    }


def regional_important_points(vector, features, sources, constructor):
    """Use only OS important-building classes germane to skyline anchors."""
    for path in sorted(vector.glob("*_ImportantBuilding.shp")):
        info = read_info(path)
        if info["crs"] != "EPSG:27700":
            raise ValueError(f"Unexpected CRS for {path.name}")
        source = f"os:{path.stem}"
        sources[source] = "OS OpenMap Local", provenance(path, "ImportantBuilding", info)
        rows = read(path, columns=["ID", "DISTNAME", "BUILDGTHEM", "CLASSIFICA", "FEATCODE"])
        ids, names, themes, classes, featcodes = rows[3]
        for i, area_name in enumerate(names):
            name = area_name if area_name and area_name.casefold() != "unknown" else None
            if themes[i] == "Religious Buildings" and classes[i] == "Place Of Worship":
                if not name:
                    # Untyped unnamed OS pins lack enough architectural information.
                    continue
                kind = ("cathedral" if NAME_CATHEDRAL.search(name) else
                        "minster" if NAME_MINSTER.search(name) else "worship")
                priority = 3 if kind in ("cathedral", "minster") else 2
            elif themes[i] == "Cultural Facility" and name and (
                    "castle museum" in name.lower() or "palace" in name.lower()):
                kind, priority = "civic", 2
            else:
                continue
            g = sh.from_wkb(rows[2][i], on_invalid="ignore")
            if g is None or g.is_empty or g.geom_type != "Point":
                continue
            uid = "os-ib:" + str(ids[i])
            tags = {"name": name, "os:class": classes[i], "os:theme": themes[i],
                    "os:featcode": str(featcodes[i])}
            features[uid] = constructor(uid, source, tags, kind, "cue", priority, g)


def eligible(f, aliases, osm_fit, attached_cues):
    if f.mode == "footprint":
        if f.role == "component" and f.kind in ("building_part", "roof"):
            return False
        return f.kind not in ("storage_tank", "silo", "gasometer") or f.priority >= 3
    return (f.mode == "location" and f.uid not in aliases and f.uid not in osm_fit and
            f.uid not in attached_cues and f.kind in POINT_SIZE)


def area_evidence(feature, surveyed):
    if surveyed.area < .5 or feature.shape.area < .2:
        return None
    overlap = feature.shape.intersection(surveyed).area
    own_share, os_share = overlap / feature.shape.area, overlap / surveyed.area
    if own_share < .20 and not (own_share >= .065 and os_share >= .87) or os_share < .36:
        return None
    ratio = min(surveyed.area, feature.shape.area) / max(surveyed.area, feature.shape.area)
    confidence = min(1., .53 * own_share + .38 * os_share + .09 * ratio)
    return confidence, "overlap", own_share, os_share, None


def point_evidence(feature, surveyed):
    low, high = POINT_SIZE[feature.kind]
    if not low <= surveyed.area <= high:
        return None
    distance = surveyed.distance(feature.shape)
    if surveyed.covers(feature.shape):
        centre = surveyed.representative_point()
        edge_distance = surveyed.boundary.distance(feature.shape)
        scale = max(1, (surveyed.area / np.pi) ** .5)
        depth = min(1., edge_distance / max(1, scale * .50))
        alignment = min(1., centre.distance(feature.shape) / (scale * 1.8))
        confidence = .76 + .19 * depth - .07 * alignment
        return confidence, "contains", None, None, 0.
    if not feature.name or distance > 4.5:
        return None
    return .72 - .077 * distance, "near", None, None, distance


def safe_fallback(feature, best, following):
    confidence, _, method, _, _, distance, _, _, _ = best
    if method == "overlap":
        return False
    if method == "contains":
        return confidence >= .75 and not (following and following[2] == "contains" and
                                         confidence - following[0] < .12)
    if distance > 2.7 or feature.kind not in NEAR_FIT_KINDS or confidence < .51:
        return False
    return following is None or confidence - following[0] >= .17


def usable_polygon(a):
    # Most records are valid simple polygons. Only repair records actually
    # intersecting a candidate, not millions of unrelated national roofs.
    if a is None or a.is_empty:
        return None
    if not a.is_valid:
        a = sh.make_valid(a)
        polygons = [p for p in sh.get_parts(a) if p.geom_type in ("Polygon", "MultiPolygon")]
        a = sh.union_all(polygons)
    return a if a.area >= .5 else None


def join(db, vector, features, aliases):
    """Keep up to four overlaps or three point-fit possibilities per feature."""
    osm_fit = {row[0] for row in db.execute(
        "SELECT f.uid FROM link l JOIN feature f ON f.id=l.parent WHERE l.reason='osm_footprint'"
    )}
    attached_cues = {row[0] for row in db.execute("""
        SELECT part.uid FROM link l JOIN feature part ON part.id=l.child
        WHERE l.reason='roof_component' AND part.geometry_role='location'
          AND part.kind IN ('spire','religious_tower','clock_tower','stadium_arch')
    """)}
    selected = [f for f in features.values() if eligible(f, aliases, osm_fit, attached_cues)]
    match_search = [f.shape if f.mode == "footprint" else f.shape.buffer(4.6) for f in selected]
    match_search = np.array(match_search, dtype=object)
    national = sh.STRtree(match_search)
    candidates = defaultdict(dict)
    scanned = 0
    for path in sorted(vector.glob("*_Building.shp")):
        sheet = read_info(path)
        if sheet["crs"] != "EPSG:27700":
            raise ValueError(f"Unexpected CRS for {path.name}")
        region = sh.box(*sheet["total_bounds"])
        ids = national.query(region, predicate="intersects")
        if not len(ids):
            continue
        local = [selected[i] for i in ids]
        tree = sh.STRtree(match_search[ids])
        bbox = sh.total_bounds([match_search[i] for i in ids])
        source = "os:" + path.stem
        db.execute("INSERT INTO source VALUES (?,?,?)",
                   (source, "OS OpenMap Local", json.dumps(
                       provenance(path, "Building", sheet), sort_keys=True)))
        # Sequential feature-order iteration avoids relying on spatial index
        # sidecars and lets the driver cull records outside this sheet's query.
        cursor = 0
        found = 0
        limit = 50000
        with_bounds = tuple(float(v) for v in bbox)
        while True:
            rows = read(path, columns=["ID", "FEATCODE"], bbox=with_bounds,
                        max_features=limit, skip_features=cursor)
            wkb, (os_ids, featcodes) = rows[2:]
            if not len(wkb):
                break
            geometries = sh.from_wkb(wkb, on_invalid="ignore")
            scanned += len(wkb)
            pairs = tree.query(geometries)
            related = defaultdict(list)
            for shape_idx, target_idx in pairs.T:
                related[int(shape_idx)].append(int(target_idx))
            for shape_idx, candidates_in_area in related.items():
                g = usable_polygon(geometries[shape_idx])
                if g is None:
                    continue
                uid = "os-b:" + str(os_ids[shape_idx])
                for target_idx in candidates_in_area:
                    f = local[target_idx]
                    evidence = (area_evidence if f.mode == "footprint" else point_evidence)(f, g)
                    if evidence is None:
                        continue
                    confidence, method, feature_cover, os_cover, distance = evidence
                    current = candidates[f.index].get(uid)
                    result = (confidence, uid, method, feature_cover, os_cover, distance,
                              source, int(featcodes[shape_idx]), wkb[shape_idx] if g is geometries[shape_idx]
                              else sh.to_wkb(g, byte_order=1))
                    if current is None or current[0] < confidence:
                        candidates[f.index][uid] = result
                        found += 1
            cursor += len(wkb)
            if len(wkb) < limit:
                break
        print("Matched", path.stem, found, "candidate intersections", flush=True)
    osm = []
    footprints = {}
    for f in selected:
        values = candidates.get(f.index)
        if not values:
            continue
        ranked = sorted(values.values(), key=lambda item: (-item[0], item[1]))
        best = ranked[0]
        following = ranked[1] if len(ranked) > 1 else None
        fallback = safe_fallback(f, best, following)
        for i, result in enumerate(ranked[:4 if f.mode == "footprint" else 3], 1):
            conf, uid, method, a, b, distance, source, featcode, wkb = result
            if uid not in footprints:
                footprints[uid] = (uid, source, wkb, featcode, round(sh.from_wkb(wkb).area, 2))
            osm.append((f.index, uid, i, method, round(conf, 4),
                        round(a, 4) if a is not None else None,
                        round(b, 4) if b is not None else None,
                        round(distance, 3) if distance is not None else None, int(i == 1 and fallback)))
    db.executemany("INSERT INTO os_footprint VALUES (?,?,?,?,?)",
                   (footprints[uid] for uid in sorted(footprints)))
    db.executemany("INSERT INTO os_match VALUES (?,?,?,?,?,?,?,?,?)", osm)
    print("OS building shapes scanned", scanned, "retained", len(footprints), "links", len(osm), flush=True)
