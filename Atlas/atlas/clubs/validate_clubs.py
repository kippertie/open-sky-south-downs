"""Verify the club scenery files against the directory and produce a coverage report."""

import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path

import numpy as np
import shapely as sh

import club_catalogue as cc


EXAMPLES = {
    "Lasham": {"location": "w60261654", "strips": 3, "hangar": 5, "clubhouse": 2},
    "Challock": {"strips": 3, "hangar": 2},
    "Talgarth": {"location": "w388991454", "strips": 2, "hangar": 1},
    "Nympsfield": {"strips": 1, "hangar": 3},
    "Portmoak": {"strips": 3, "apron": 1, "clubhouse": 1, "hangar": 2},
    "Feshiebridge": {"strips": 1, "candidate_clubhouse": 1},
    "Ridgewell": {"strips": 1},
    "Wormingford": {"strips": 1},
    "RAF Yeovilton": {"location": "r14753642", "strips": 1},
    "Bembridge": {"strips": 1},
    "RNS Culdrose & Predannack": {"sites": 2, "strips": 3},
    "Dunstable": {"exact_strips": 0, "hangar": 1, "clubhouse": 1},
    "Waldershare Park": {"exact_strips": 1, "documented_strips": 1},
    "Chiltern Park": {},
    "Isle of Man": {"exact_strips": 0},
    "Winthorpe": {"strips": 1},
    "Rougham": {"control_tower": 1},
    "Kirton In Lindsey": {"control_tower": 1},
}
CORE_ROLES = ("hangar", "clubhouse", "candidate_hangar", "candidate_clubhouse", "apron",
              "runway", "taxiway", "aeronautical_parking", "windsock", "aircraft_parking",
              "vehicle_parking", "trailer_parking", "control_tower")
FEATURE_TYPES = {
    "footprint": ("Polygon", "MultiPolygon"),
    "surface": ("Polygon", "MultiPolygon"),
    "marker": ("Point",),
    "alignment": ("LineString",),
    "boundary": ("Polygon", "MultiPolygon"),
}


def all_sites(db, heights, matches):
    sites = list(cc.site_list(db))
    directory = {(row["code"], name) for name, row in matches.items()}
    assert {(s["code"], s["label"]) for s in sites} == directory, "Directory entries changed"
    data = {}
    for site in sites:
        label = site["label"]
        assert [site["directory_e"], site["directory_n"]] == matches[label]["bn"], label
        low = []
        roof_counts = Counter()
        roles = Counter()
        associated = set()
        for location in cc.locations(db, site["code"]):
            extent = location["search_extent"]
            assert extent.is_valid and extent.area > 0 and extent.covers(sh.Point(location["easting"],
                                                                                    location["northing"])), label
            entries = list(cc.features(db, location["id"]))
            strips = list(cc.strips(db, location["id"]))
            linked = {e["uid"] for e in entries}
            assays = Counter(row["evidence"] for row in strips)
            for e in entries:
                g = e["geometry"]
                assert (g.is_valid and not g.is_empty and
                        g.geom_type in FEATURE_TYPES[e["geometry_role"]]), (label, e["uid"], g.geom_type)
                assert 0 <= e["confidence"] <= 1, (label, e["uid"])
                assert e["tags"].get("contact") is None and e["tags"].get("operator") is None
                for key in e["tags"]:
                    assert not key.startswith(("contact:", "addr:", "owner", "note", "person"))
                roles[e["site_role"]] += 1
                if e["geometry_role"] == "footprint" and e["uid"] not in associated:
                    sample = cc.roof(heights, e["uid"])
                    if sample:
                        roof_counts["sampled"] += 1
                        if sample["supported_top_m"] is not None:
                            roof_counts["supported_top"] += 1
                            if e["site_role"] in ("hangar", "clubhouse"):
                                roof_counts["supported_explicit_facility"] += 1
                        if sample["cell_m"] <= 2:
                            roof_counts["fine"] += 1
                associated.add(e["uid"])
            for strip in strips:
                g = strip["geometry"]
                assert g.geom_type == "LineString" and g.length > 15 and not g.is_ring, (label, strip["uid"])
                assert strip["uid"] in linked and (strip["strip_uid"] is None or strip["strip_uid"] in linked)
                if strip["strip_uid"]:
                    assert strip["strip_geometry"].area > 0
                    assert g.intersection(strip["strip_geometry"].buffer(6)).length >= .5 * g.length
                if width := strip["width_m"]:
                    assert 2 <= width <= 150 and strip["width_source"]
            low.append({"id": location["id"], "name": location["label"], "source_feature": location["source_uid"],
                        "geometry_role": location["geometry_role"], "counts": len(entries),
                        "strips": len(strips), "strip_sources": dict(assays)})
        data[label] = {"code": site["code"], "status": site["match_status"], "note": site["note"],
                       "locations": low, "features": dict(roles), "roofs": dict(roof_counts)}
    return data


def example_assertions(db, coverage):
    for name, test in EXAMPLES.items():
        c = coverage[name]
        locs = c["locations"]
        strips = sum(l["strips"] for l in locs)
        queried = {k: v for k, v in test.items() if k in CORE_ROLES or k == "club_facility_marker"}
        assert len(locs) >= test.get("sites", 1), name
        assert strips >= test.get("strips", 0), (name, strips)
        assert strips == test.get("exact_strips", strips), (name, strips)
        if "location" in test:
            assert any(l["source_feature"] == test["location"] for l in locs), locs
        if expected := test.get("documented_strips"):
            assert sum(l["strip_sources"].get("published geographic alignment", 0) for l in locs) == expected
        for role, minimum in queried.items():
            assert c["features"].get(role, 0) >= minimum, (name, role, c["features"])
    dunstable, = cc.locations(db, "Dunstable")
    building, = [f for f in cc.features(db, dunstable["id"]) if f["site_role"] == "clubhouse"]
    assert building["uid"] == "w316209559" and building["geometry"].covers(sh.Point(500112, 220210))
    waldershare, = cc.locations(db, "Waldershare Park")
    strip, = cc.strips(db, waldershare["id"])
    assert 925 <= strip["geometry"].length <= 1150 and strip["width_m"] == 90
    assert cc.source(db, "public:waldersharepark")["provenance"]["references"]
    rougham, = cc.locations(db, "Rougham")
    tower, = [f for f in cc.features(db, rougham["id"]) if f["site_role"] == "control_tower"]
    assert tower["geometry"].covers(sh.Point(589211, 264168))
    assert cc.site_documentation(db, rougham["site_code"])["provenance"]["bng"] == [589100, 264100]
    ridgewell, = cc.locations(db, "Ridgewell")
    wormingford, = cc.locations(db, "Wormingford")
    assert math.dist((ridgewell["easting"], ridgewell["northing"]),
                     (wormingford["easting"], wormingford["northing"])) > 14000


def validate_elevation(path, db, heights):
    with path.open("rb") as f:
        actual = hashlib.file_digest(f, "sha256").hexdigest()
    recorded = heights.execute("SELECT value FROM metadata WHERE key='club_catalogue_sha256'").fetchone()[0]
    assert actual == recorded, "Elevation belongs to a different geometry catalogue"
    features = {r["uid"] for r in db.execute("SELECT uid FROM feature WHERE geometry_role='footprint'")}
    used_axes = {r[0] for r in db.execute("SELECT DISTINCT f.uid FROM runway_axis a "
                                         "JOIN feature f ON f.id=a.centreline_id")}
    roof_families = Counter()
    roof_roles = Counter()
    for row in heights.execute("SELECT r.*, l.family FROM roof r JOIN layer l ON l.id=r.source"):
        assert row["uid"] in features
        assert row["measured_cells"] >= row["core_cells"] >= 0
        assert 0.35 <= row["covered_fraction"] <= 1
        assert 0 <= row["p25_m"] <= row["median_m"] <= row["p90_m"] <= row["p95_m"] <= row["raw_max_m"]
        supported = row["supported_top_m"]
        assert supported is None or row["p90_m"] <= supported <= row["raw_max_m"]
        roof_families[row["family"]] += 1
        roof_roles[row["use_role"]] += int(supported is not None)
    for (uid,) in heights.execute("SELECT uid FROM roof_field"):
        field = cc.roof_field(heights, uid)
        assert field["cell_m"] <= 2. and np.isfinite(field["height_m"]).any()
    station_counts = Counter()
    station_axes = set()
    previous = None
    for row in heights.execute("SELECT * FROM runway_ground ORDER BY uid,idx"):
        uid = row["uid"]
        assert uid in used_axes
        station_axes.add(uid)
        if previous and previous["uid"] == uid:
            assert row["idx"] == previous["idx"] + 1 and 0 < row["station_m"] - previous["station_m"] <= 20.01
        else:
            assert row["idx"] == row["station_m"] == 0
        assert (row["ground_m"] is None) == (row["source"] is None)
        station_counts[row["evidence"]] += 1
        previous = row
    return {"roof_sources": dict(roof_families), "supported_roofs_by_role": dict(roof_roles),
            "height_profile_axes": len(station_axes), "ground_stations": dict(station_counts)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("clubs", type=Path)
    parser.add_argument("heights", type=Path)
    parser.add_argument("matches", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with cc.connect(args.clubs) as db, cc.connect_heights(args.heights) as heights:
        for file in (db, heights):
            assert file.execute("PRAGMA quick_check").fetchone()[0] == "ok"
            assert file.execute("PRAGMA foreign_key_check").fetchone() is None
        matches = json.loads(args.matches.read_text())
        coverage = all_sites(db, heights, matches)
        example_assertions(db, coverage)
        raster = validate_elevation(args.clubs, db, heights)
        summary = {
            "directory_entries": len(coverage), "surface_locations": sum(len(c["locations"]) for c in coverage.values()),
            "locations_with_features": sum(bool(l["counts"]) for c in coverage.values() for l in c["locations"]),
            "site_match_statuses": dict(Counter(c["status"] for c in coverage.values())),
            "feature_objects": db.execute("SELECT count(*) FROM feature").fetchone()[0],
            "roles": {key: count for key, count in db.execute(
                "SELECT role,count(*) FROM location_feature GROUP BY role")},
            "strips": {ev: n for ev, n in db.execute("SELECT evidence,count(*) FROM runway_axis GROUP BY evidence")},
            "os_footprint_alternatives": db.execute("SELECT count(*) FROM os_match").fetchone()[0],
            "raster": raster, "validation_examples": list(EXAMPLES), "passed": True,
        }
    dest = args.output.with_suffix(args.output.suffix + ".part")
    dest.write_text(json.dumps({"summary": summary, "sites": coverage}, indent=2, sort_keys=True) + "\n")
    dest.replace(args.output)
    print(json.dumps(summary, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
