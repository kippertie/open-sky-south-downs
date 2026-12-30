"""Verify mapped maritime evidence and the complete illustrative craft layouts."""

from __future__ import annotations

import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import time

import shapely as sh

from . import candidates, connect, features, get_feature, source
from .domain import Feature, LEGACY, measured
from .placement import Planner, boat
from .tags import classify
from .water import Water, Window


WINDOWS = {
    "Lymington": (431000., 91600., 437000., 96600.),
    "Yarmouth and western Solent": (433000., 86500., 441200., 92400.),
    "Cowes and the Medina": (447900., 92800., 453500., 98000.),
    "Hamble estuary": (446900., 105000., 453500., 111300.),
    "Portsmouth and Gosport": (458000., 96500., 466200., 104000.),
    "Chichester Harbour": (473000., 99300., 485000., 109300.),
    "Poole Harbour": (397000., 86600., 406200., 94000.),
    "Weymouth and Portland": (365000., 73000., 374700., 83000.),
    "Cardiff Bay": (315000., 169500., 324500., 175700.),
    "Conwy and Deganwy": (274600., 375200., 281700., 382900.),
    "Porthmadog and drying flats": (254200., 335200., 262400., 342700.),
    "Windermere": (335500., 491000., 345700., 503000.),
    "Loch Lomond": (234000., 688000., 239600., 696600.),
    "Amberley legacy waterfront": tuple(LEGACY["Amberley existing craft and landing stages"].bounds),
}


def smoke():
    cases = [
        ({"man_made": "pier", "floating": "yes"}, "axis", "pontoon"),
        ({"man_made": "pier", "pier": "jetty"}, "axis", "jetty"),
        ({"leisure": "slipway"}, "axis", "slipway"),
        ({"leisure": "marina", "type": "multipolygon"}, "area", "marina"),
        ({"seamark:type": "berth", "seamark:berth:category": "container"}, "point", "berth"),
        ({"seamark:type": "mooring_buoy"}, "point", "mooring"),
        ({"mooring": "private"}, "point", None),
        ({"man_made": "pier", "building": "houseboat"}, "area", None),
        ({"water": "basin", "landuse": "basin"}, "area", None),
        ({"man_made": "pier", "disused": "yes"}, "axis", "pier"),
    ]
    for tags, role, expected in cases:
        selected = classify(tags, role)
        assert (selected.kind if selected else None) == expected, (tags, expected)
    block = classify({"seamark:type": "berth", "seamark:berth:category": "container"}, "point")
    assert block.craft_class == "large_commercial"
    assert classify({"seamark:type": "mooring_buoy"}, "point").mooring_class == "swing"

    class FixtureWater(Water):
        def __init__(self):
            tidal = sh.box(100., 110., 200., 200.)
            foreshore = sh.box(100., 110., 200., 116.)
            safe = tidal.difference(foreshore.buffer(1.65))
            self.fixture = Window(safe, sh.GeometryCollection(), foreshore, safe, (), (100.,110.,200.,200.))

        def local(self, _x, _y):
            return self.fixture

    water = FixtureWater()
    assert water.under(boat(126., 124., .25, 7.1, 2.3))
    assert water.under(boat(126., 117.7, .25, 7.1, 2.3)) is None

    def feature(uid, kind, geo, role):
        f = Feature(uid, "synthetic", geo, kind, role, "mapped", None, None, None,
                    None, None, None, None, None, priority=3)
        f.easting, f.northing, f.axis_rad, f.geometry_length_m, f.geometry_width_m = measured(geo, role)
        return f

    marina = feature("w1", "marina", sh.box(115., 120., 180., 151.), "area")
    pier = feature("w2", "pontoon", sh.LineString(((123., 133.), (171., 133.))), "axis")
    pier.context = marina
    planner = Planner([marina, pier], water)
    accepted = planner.run()
    assert accepted and all(p.context is marina and p.geometry.distance(pier.geometry) >= 1.37 for p in accepted)
    pier.context = None
    assert not Planner([marina, pier], water).run()


def file_sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def results(path, vector):
    checked = {"candidate_total": 0, "feature_total": 0, "spot_checks": {}, "candidate_water_kinds": {}}
    osm_kinds = ("marina", "pontoon", "jetty", "pier", "mooring", "berth", "mooring_area", "slipway", "harbour", "dock_basin", "lake")
    required_craft = {"Portsmouth and Gosport", "Chichester Harbour", "Hamble estuary", "Poole Harbour",
                      "Cardiff Bay", "Conwy and Deganwy", "Windermere"}
    with closing(connect(path)) as db:
        stats = json.loads(db.execute("SELECT value FROM metadata WHERE key='summary'").fetchone()[0])
        checked["feature_total"] = db.execute("SELECT count(*) FROM feature").fetchone()[0]
        checked["candidate_total"] = db.execute("SELECT count(*) FROM candidate").fetchone()[0]
        assert (stats["direct_osm_features"], stats["candidate_positions"]) == (checked["feature_total"], checked["candidate_total"])
        assert db.execute("SELECT count(*) FROM feature_bbox").fetchone()[0] == checked["feature_total"]
        assert db.execute("SELECT count(*) FROM candidate_bbox").fetchone()[0] == checked["candidate_total"]
        for family in ("feature_bbox", "candidate_bbox"):
            assert db.execute("SELECT rtreecheck(?)", (family,)).fetchone()[0] == "ok"
        assert db.execute("PRAGMA foreign_key_check").fetchone() is None

        wet = Water(vector)
        all_candidates = list(candidates(db, (-145000., -45000., 805000., 1310000.)))
        shapes = [r["geometry"] for r in all_candidates]
        classified = {}
        for k, r in enumerate(all_candidates):
            geom = shapes[k]
            rebuild = boat(r["easting"], r["northing"], r["heading_rad"], r["length_m"], r["beam_m"])
            assert geom.is_valid and geom.area > 3. and geom.hausdorff_distance(rebuild) < .004
            assert 3.0 <= r["length_m"] < 11.0 and .7 <= r["beam_m"] <= 3.2
            support = wet.under(geom, guard=.85)
            assert support is not None and support.kind == r["water_kind"]
            assert support.boundary_clearance_m >= .84
            if support.foreshore_clearance_m is not None:
                assert support.foreshore_clearance_m >= 2.46
            provenance = source(db, r["water_source_id"])
            assert provenance["family"] == "Ordnance Survey OpenMap Local" and provenance["identifier"] == support.source
            context = get_feature(db, r["context_id"])
            assert context and context["kind"] in ("marina","small_craft_facility","mooring_area","harbour","dock_basin","lake")
            if context["kind"] == "lake":
                assert context["geometry"].covers(geom) and r["water_kind"] == "inland_surface_water"
            assert all(not b.intersects(geom) for b in LEGACY.values())
            classified[support.kind] = classified.get(support.kind, 0) + 1
        index = sh.STRtree(shapes)
        for k, geom in enumerate(shapes):
            for q in index.query(geom.buffer(1.55), predicate="intersects"):
                if q > k:
                    assert geom.distance(shapes[q]) >= 1.52
        checked["candidate_water_kinds"] = classified

        # Stream every stored feature to verify actual geometry, projected
        # bounds and the surveyed anchor independently of the query filter.
        rows = db.execute("""
            SELECT f.geometry,f.easting,f.northing,b.min_e,b.max_e,b.min_n,b.max_n
            FROM feature f CROSS JOIN feature_bbox b ON b.id=f.id ORDER BY f.id
        """)
        for blob, x, y, w, e, s, n in rows:
            geometry = sh.from_wkb(blob)
            assert geometry.is_valid and not geometry.is_empty
            assert geometry.distance(sh.Point(x, y)) < .004
            actual = tuple(round(v * 10) for v in geometry.bounds)
            assert actual == (w, s, e, n)

        for name, box in WINDOWS.items():
            clock = time.monotonic()
            observed = list(features(db, box, kinds=osm_kinds))
            suggested = list(candidates(db, box))
            elapsed_ms = round((time.monotonic() - clock) * 1000, 2)
            field = {}
            methods = {}
            for f in observed:
                field[f["kind"]] = field.get(f["kind"], 0) + 1
                assert get_feature(db, f["uid"])["id"] == f["id"]
            for r in suggested:
                methods[r["method"]] = methods.get(r["method"], 0) + 1
            if name.startswith("Amberley"):
                assert not suggested
            elif name == "Loch Lomond":
                assert field.get("lake", 0) > 0 and methods.get("mapped swing mooring", 0) > 0
            elif name != "Porthmadog and drying flats":
                assert field.get("marina", 0) + field.get("pier", 0) + field.get("pontoon", 0) > 0
            if name in required_craft:
                assert suggested, (name, "no verified craft positions in the expected visual window")
            checked["spot_checks"][name] = {"bbox_bng": box, "observed": field, "candidate_count": len(suggested),
                                            "candidate_methods": methods, "read_ms": elapsed_ms}
    return checked


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("database", nargs="?", type=Path, default=Path("cache/monuments/maritime/maritime.sqlite3"))
    parser.add_argument("--vector", type=Path, default=Path("cache/vector"))
    opts = parser.parse_args()
    smoke()
    digest = file_sha(opts.database)
    expected = json.loads(opts.database.with_suffix(".audit.json").read_text())
    assert digest == expected["sha256"]
    out = results(opts.database, opts.vector)
    out["sha256"] = digest
    dest = opts.database.with_suffix(".validation.json")
    stage = dest.with_suffix(".partial")
    stage.write_text(json.dumps(out, indent=2, sort_keys=True) + "\n")
    stage.replace(dest)
    print(f"Verified {out['feature_total']:,} mapped features, all {out['candidate_total']:,} craft footprints "
          f"and {len(out['spot_checks'])} geographic checks.", flush=True)


if __name__ == "__main__":
    main()
