"""Deduplicate evidence, encode the addition, and check its physical layout."""

from collections import Counter, defaultdict
import json

import numpy as np
import shapely as sh

from ...clubs import club_catalogue as clubs
from ...towns import catalogue as towns
from .. import civic
from ..fabric import quad
from ..model import Model
from ..model import vertex
from ..region import verify
from . import buildings, furniture, perimeters, surfaces
from .build import sha
from .ground import Ground
from .height_inputs import HeightInputs
from .selection import Legacy, candidate, make_plan, same_outline
from .validate import check_index


ATTRIBUTION = {
    "openstreetmap": "Map data © OpenStreetMap contributors, available under ODbL 1.0. Extracts by Geofabrik.",
    "os": "Contains OS data © Crown copyright and database right 2026. Open Government Licence v3.0.",
    "historic_england": "Contains public sector information from Historic England licensed under the Open Government Licence v3.0.",
}
DETAIL_KEEP = civic.SACRED | civic.TALL | civic.BEACONS
BUILDING_ROLES = ("hangar", "clubhouse", "terminal", "control_tower", "candidate_hangar", "candidate_clubhouse")


class Prior:
    def __init__(self, db):
        self.db = db
        self.placements = []
        self.keys = []
        query = """
            SELECT f.uid,p.placement,p.easting,p.northing,p.angle_rad,p.length_m,p.width_m
            FROM previous_architecture p JOIN feature f ON p.feature_id=f.id
        """
        for uid, ident, x, y, angle, length, width in db.execute(query):
            if length is not None and width is not None and min(length, width) > .1:
                self.placements.append(sh.Polygon(quad((x, y), angle, length, width)).buffer(.8))
                self.keys.append((uid, ident))
        self.tree = sh.STRtree(self.placements)

    def overlap(self, shape):
        for index in self.tree.query(shape, predicate="intersects"):
            if same_outline(shape, self.placements[index], .52):
                return self.keys[index]
        return None

    def replaced(self, uid, polygon):
        west, south, east, north = polygon.bounds
        all_rows = towns.iter_bbox(self.db, (west - 20., south - 20., east + 20., north + 20.), include_settlements=False)
        common = [r for r in all_rows if r.kind in DETAIL_KEEP and not r.prior_placements
                  and (r.uid == uid or same_outline(r.footprint, polygon, .71))]
        return {r.uid for r in common}


def provenance(row):
    d = dict(row)
    result = {k: d[k] for k in ("family", "role", "source_file", "cell_m", "attribution")}
    result["provenance"] = json.loads(d["provenance"])
    return result


def audit_source(source):
    if source is None:
        return None
    return {k: source[k] for k in ("uid", "family", "provenance")}


def rank(r):
    roles = {key: i for i, key in enumerate(("clubhouse", "hangar", "control_tower", "terminal", "candidate_clubhouse", "candidate_hangar"))}
    return (roles.get(r["site_role"], 100), -r["confidence"], -r["geometry"].area, r["uid"])


def club_buildings(model, ground, plan, legacy, prior, height_db, inputs, seen, excluded):
    output = []
    chosen = []
    unresolved = Counter()
    features = [r for r in plan.features if r["site_role"] in BUILDING_ROLES]
    for r in sorted(features, key=rank):
        original = r["geometry"]
        survey = clubs.roof(height_db, r["uid"])
        acceptable, reason = candidate(r, plan, survey)
        if acceptable:
            acceptable, guard_reason = legacy.can_add_building(plan.label, r)
            if not acceptable:
                reason = guard_reason
        if acceptable and not plan.runway.is_empty:
            overlap = original.intersection(plan.runway).area
            if overlap > 3.6 and overlap > .04 * original.area:
                acceptable, reason = False, "footprint overlaps mapped landing surface"
        if acceptable and any(original.intersection(strip["geometry"].buffer(1.8)).area > 2.3 for strip in plan.strips):
            acceptable, reason = False, "footprint crosses a mapped runway centreline"
        if acceptable:
            old = prior.overlap(original)
            if old is not None:
                acceptable, reason = False, f"retained older architecture placement {old[0]} / {old[1]}"
        if acceptable and (r["uid"] in seen or any(same_outline(original, p, .60) for p in chosen)):
            acceptable, reason = False, "mapped duplicate of a retained structure"
        if not acceptable:
            unresolved[reason] += 1
            continue
        grid = inputs.roof_levels(clubs.roof_field(height_db, r["uid"]), survey) if survey else None
        before = model.tris[:]
        results = buildings.emit(model, ground, plan, r, survey, grid)
        if not results:
            unresolved["outline too small after simplification"] += 1
            continue
        if all(a["roof_source"].startswith("inferred") for a in results):
            layer = None
        elif survey:
            layer = survey["source"]
        else:
            layer = None
        aliases = prior.replaced(r["uid"], original)
        excluded.update(aliases)
        chosen.append(original)
        seen.add(r["uid"])
        dims = [round(v, 2) if v is not None else None for v in (r["easting"], r["northing"],
                 r["major_m"], r["minor_m"], r["part_angle_rad"])]
        output.append({"uid": r["uid"], "role": r["site_role"], "family": r["family"], "evidence": reason,
                       "source_geometry": dims, "footprint_area_m2": round(original.area, 2),
                       "source_height_layer": layer, "parts": results, "town_uids_replaced": sorted(aliases),
                       "triangles": [q - p for p, q in zip(before, model.tris, strict=True)]})
    return output, chosen, unresolved


def check_scene(plan, props, records):
    seen = set()
    for prop in props:
        shape = sh.Polygon(prop["static_clearance_polygon"])
        if not shape.is_valid or not plan.safe_detail(shape, ground_parking=True):
            raise ValueError((plan.label, prop["uid"], "parking exceeds a scenery clearance"))
        for previous in seen:
            if shape.dwithin(previous, 2.45):
                raise ValueError((plan.label, prop["uid"], "parking footprints intersect"))
        seen.add(shape)
    for r in records:
        for h in r["parts"]:
            if not h["base_odn"] < h["z_floor_odn"] < h["z_eave_odn"] <= h["z_top_odn"]:
                raise ValueError((plan.label, r["uid"], "invalid structure ground and roof levels"))


def filter_quantized_triangles(model):
    """Drop triangles that become collinear on the packed 25 mm, 31 mm grid."""
    trimmed = [0, 0, 0]
    q = np.dtype([("x", "<i2"), ("y", "<i2"), ("z", "<u2"), ("rest", "V8")])
    assert q.itemsize == vertex.size
    for block in model.pages.values():
        for lod in range(3):
            if not block[lod]:
                continue
            data = np.frombuffer(block[lod], dtype=q).reshape(-1, 3)
            xy = np.stack([data["x"], data["y"], data["z"]], axis=-1).astype(np.int64)
            area = np.cross(xy[:, 1, :] - xy[:, 0, :], xy[:, 2, :] - xy[:, 0, :])
            good = np.any(area != 0, axis=1)
            count = len(good) - int(good.sum())
            if count:
                block[lod] = bytearray(data[good].tobytes())
                model.tris[lod] -= count
                trimmed[lod] += count
    return trimmed


def survey_rows(path, club_sha, require):
    if not path.is_file():
        if require:
            raise FileNotFoundError(f"Run the perimeter extractor before building: {path}")
        return {}
    survey = perimeters.read(path)
    if survey["inputs"]["clubs"] != club_sha or survey["inputs"]["revision"] != perimeters.REVISION:
        raise ValueError("Perimeter extract is stale for this club plan database")
    records = defaultdict(list)
    for location, uid, tags, blob in survey["records"]:
        records[location].append((uid, tags, sh.from_wkb(bytes.fromhex(blob))))
    return records


def line_metadata(plan):
    def length(s):
        return round(s["geometry"].length, 2)
    return [{"uid": s["uid"], "length_m": length(s), "surface": s["surface"],
             "width_m": s["width_m"], "source": s["width_source"],
             "existing_markings": s["legacy"] is not None,
             "polygon": s["strip_geometry"] is not None} for s in plan.strips]


def run(options, output, root):
    cache = options.cache
    club_path = cache / "clubs" / "clubs.sqlite3"
    height_path = cache / "clubs" / "club-heights.sqlite3"
    town_path = cache / "towns" / "towns.sqlite3"
    club_sha = sha(club_path)
    perimeter_records = survey_rows(root / "perimeters.json.gz", club_sha, options.require_perimeters)
    native = tuple(options.native or [cache.parent / "pack" / "Ridges", cache.parent / "stage" / "Ridges"])
    ground = Ground(native)
    legacy = Legacy(options.legacy, options.marks)
    model = Model()
    report = []
    seen = set()
    excluded = set()
    matched = set()
    clearances = []
    with clubs.connect(club_path) as club_db, clubs.connect_heights(height_path) as height_db, towns.connect(town_path) as town_db:
        check_catalogue = height_db.execute("SELECT value FROM metadata WHERE key='club_catalogue_sha256'").fetchone()
        if check_catalogue is None or check_catalogue[0] != club_sha:
            raise ValueError("Club roof surveys must be rebuilt from this club plan database")
        layer_info = {row["id"]: provenance(row) for row in height_db.execute("SELECT * FROM layer WHERE role='paired_roof'")}
        prior = Prior(town_db)
        requested = {label.casefold() for label in options.only or ()}
        with HeightInputs(cache, layer_info) as inputs:
            for site in clubs.site_list(club_db):
                label = site["label"]
                if requested and label.casefold() not in requested:
                    continue
                matched.add(label.casefold())
                refs = audit_source(clubs.site_documentation(club_db, site["code"]))
                for loc in clubs.locations(club_db, site["code"]):
                    plan = make_plan(club_db, loc, label, legacy)
                    clearances.append((label, plan.safety))
                    parts, emitted, misses = club_buildings(model, ground, plan, legacy, prior, height_db, inputs, seen, excluded)
                    paving = surfaces.add_surface_evidence(model, ground, plan, emitted)
                    details = surfaces.perimeter_details(model, ground, plan, legacy, perimeter_records.get(loc["id"], []))
                    props = furniture.placements(model, ground, plan, emitted)
                    check_scene(plan, props, parts)
                    report.append({"site": label, "location": loc["id"], "matched_uid": loc["source_uid"], "profile": plan.profile,
                                   "anchor_bng": [loc["easting"], loc["northing"]], "documentary": refs, "runways": line_metadata(plan),
                                   "buildings": parts, "land": paving, "perimeter": details, "static": props, "buildings_not_added": dict(misses)})
    if requested - matched:
        raise ValueError(f"Unmatched club names: {', '.join(sorted(requested - matched))}")
    if not seen:
        raise ValueError("No airfield buildings were selected")
    dropped = filter_quantized_triangles(model)
    model.save(output)
    stats = verify(output / "Index.bin")
    physical = check_index(output / "Index.bin", clearances)
    layer_ids = {r["source_height_layer"] for s in report for r in s["buildings"] if r["source_height_layer"]}
    layer_summary = dict(Counter(layer_info.get(k, {}).get("family", "unspecified") for k in layer_ids))
    site_count = Counter(s["profile"] for s in report)
    building_roles = Counter(r["role"] for s in report for r in s["buildings"])
    roof_input = Counter(p["roof_source"] for s in report for r in s["buildings"] for p in r["parts"])
    ground_input = Counter(p["ground_source"] for s in report for r in s["buildings"] for p in r["parts"])
    perimeter_types = Counter(r["kind"] for s in report for r in s["perimeter"])
    static_types = Counter(r["kind"] for s in report for r in s["static"])
    summary = {"locations": len(report), "active_location_output": sum(bool(s["buildings"] or s["land"] or s["perimeter"])
                                                                      for s in report),
               "buildings": len(seen), "profile": dict(site_count), "use": dict(building_roles),
               "roof_input": dict(roof_input), "ground_input": dict(ground_input), "perimeter_types": dict(perimeter_types),
               "static": dict(static_types), "survey_layer_families": layer_summary,
               "legacy_strips_retained": sum(s["existing_markings"] for p in report for s in p["runways"]),
               "ground_mark_draws": sum(bool(s["triangles"]) for p in report for s in p["land"]),
               "tree_masks_on_mapped_strips": sum(s.get("tree_masks", 0) for p in report for s in p["land"]),
               "replaced_town_uids": len(excluded), "removed_collinear_triangles": dropped,
               "physical_checks": physical, "packed": stats}
    ledger = {"format": "airfield-scenery-audit-v1", "coordinate_system": "EPSG:27700, ODN metres",
              "inputs": {"club_catalogue_sha256": club_sha, "club_heights_sha256": sha(height_path),
                         "town_catalogue_sha256": sha(town_path), "terrain_roots": [str(path) for path in native],
                         "baseline_airfields_sha256": sha(legacy.mark_source), "perimeters": bool(perimeter_records),
                         "club_houses_sha256": sha(options.legacy / "ClubHouses.tsv")},
              "index_sha256": sha(output / "Index.bin"), "summary": summary,
              "sources": {str(k): layer_info[k] for k in sorted(layer_ids) if k in layer_info},
              "attribution": ATTRIBUTION, "locations": report}
    (output / "exclude.json").write_text(json.dumps(sorted(excluded), indent=2) + "\n")
    (output / "audit.json").write_text(json.dumps(ledger, separators=(",", ":")) + "\n")
    return ledger
