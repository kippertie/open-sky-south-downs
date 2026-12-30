"""Independently validate every optional marina hull and its clear exit geometry."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
from math import pi
from pathlib import Path

import numpy as np
import shapely as sh

from . import _default, candidates, connect
from .dense import DOMAIN, base_hash, dense_path, extras, load_base, open_dense
from .dense_plan import (
    APPROACH_MARGIN, BERTH_FINGER, BERTH_GAP, BERTH_SIDE, CANDIDATE_FIELDS, HULL_MARGIN,
    MAX_EXTRAS, WATER_MARGIN, DensePlanner, original_booking,
)
from .domain import DANGEROUS_TYPES, GUARDS, LEGACY, STRUCTURES, Feature, measured
from .placement import boat, protected
from .validate import WINDOWS
from .water import Water, Window


def smoke():
    class FixtureWater(Water):
        def __init__(self, upper):
            wet = sh.box(80., 80., 190., upper)
            empty = sh.GeometryCollection()
            self.window = Window(wet, empty, empty, wet, (), (80., 80., 190., upper))

        def local(self, _x, _y):
            return self.window

    def mapped(ident, kind, shape, role, context=None):
        feature = Feature(
            f"w{ident}", "synthetic", shape, kind, role, "mapped", None, None, None, None,
            kind == "pontoon", None, None, None, wet_fraction=1., priority=4, context=context, id=ident,
        )
        values = measured(shape, role)
        feature.easting, feature.northing, feature.axis_rad, feature.geometry_length_m, feature.geometry_width_m = values
        return feature

    site = mapped(1, "marina", sh.box(96., 95., 159., 166.), "area")
    walkway = mapped(2, "pontoon", sh.LineString(((102., 107.), (142., 107.))), "axis", site)
    fingers = [
        mapped(i, "pontoon", sh.LineString(((x, 107.), (x, 119.))), "axis", site)
        for i, x in enumerate((110., 118., 126., 134.), 3)
    ]
    features = [site, walkway, *fingers]
    clear = DensePlanner(features, [], FixtureWater(173.)).plan(cap=60)
    assert sum(r.slot.method == BERTH_GAP for r in clear) >= 2
    blocked = DensePlanner(features, [], FixtureWater(124.)).plan(cap=60)
    assert all(r.slot.method == BERTH_SIDE for r in blocked)


def build_protected(features):
    shapes = [
        g for f in features if f.alias is None and f.status != "inactive" and f.kind in STRUCTURES | GUARDS
        if (g := protected(f)) is not None and not g.is_empty
    ]
    return sh.STRtree(shapes + list(LEGACY.values()))


def refine_check(boats, routes, prior_access, base_features, original, water, sources):
    guard = build_protected(base_features)
    lookup = {f.id: f for f in base_features}
    current = [original_booking(r, lookup) for r in original]
    fixed_boats = sh.STRtree(current)
    occupancies = [r["geometry"].buffer(HULL_MARGIN, quad_segs=3) for r in boats]
    booking = sh.STRtree(occupancies)
    summary = Counter()
    by_id = {r["id"]: i for i, r in enumerate(original)}
    for ident, route in prior_access.items():
        i = by_id[ident]
        assert route.is_valid and route.intersects(original[i]["geometry"])
        assert not guard.query(route, predicate="intersects").size
        assert np.all(fixed_boats.query(route, predicate="intersects") == i)
        assert not booking.query(route, predicate="intersects").size
        wet = water.under(route, guard=APPROACH_MARGIN)
        assert wet is not None and wet.kind == original[i]["water_kind"]
    for i, row in enumerate(boats):
        uid = row["uid"]
        outline, approach = row["geometry"], routes[row["id"]]
        reference = boat(row["easting"], row["northing"], row["heading_rad"], row["length_m"], row["beam_m"])
        assert outline.is_valid and outline.hausdorff_distance(reference) < .004, uid
        assert 0 <= row["heading_rad"] < 2 * pi, uid
        assert 4.20 <= row["length_m"] <= 10.45 and 1.52 <= row["beam_m"] <= 3.08, uid
        assert row["method"] in {BERTH_GAP, BERTH_FINGER, BERTH_SIDE}, uid
        assert row["craft_class"] in {"sailing", "motor"} and row["mooring_class"] in {"finger", "alongside"}, uid
        site = lookup[row["context_id"]]
        anchor = lookup[row["feature_id"]]
        assert site.kind == "marina" and site.geometry_role == "area" and site.status == "mapped", uid
        assert anchor.status == "mapped" and (anchor.context is None or anchor.context.id == site.id), uid
        assert not site.legacy_scene and not anchor.legacy_scene and not site.alias and not anchor.alias, uid
        assert site.craft_class not in DANGEROUS_TYPES and anchor.craft_class not in DANGEROUS_TYPES, uid
        assert site.geometry.buffer(.42, quad_segs=4).covers(outline), uid
        assert approach.geom_type == "Polygon" and approach.is_valid and approach.area > 95., uid
        assert approach.intersects(outline) and approach.difference(outline).area > 70., uid
        assert not guard.query(occupancies[i], predicate="intersects").size, uid
        assert not guard.query(approach, predicate="intersects").size, uid
        assert not fixed_boats.query(occupancies[i], predicate="intersects").size, uid
        assert not fixed_boats.query(approach, predicate="intersects").size, uid
        assert np.all(booking.query(occupancies[i], predicate="intersects") == i), uid
        assert np.all(booking.query(approach, predicate="intersects") == i), uid
        support = water.under(outline, guard=WATER_MARGIN)
        passage = water.under(approach, guard=APPROACH_MARGIN)
        assert support is not None and passage is not None and support.kind == passage.kind, uid
        assert support.kind == row["water_kind"] and sources[row["water_source_id"]] == support.source, uid
        assert abs(support.boundary_clearance_m - row["water_clearance_m"]) < .001, uid
        assert support.foreshore_clearance_m == row["foreshore_clearance_m"], uid
        summary[f"water/{support.kind}"] += 1
        summary[f"method/{row['method']}"] += 1
    return summary


def validate(base, index, vector, report_path):
    smoke()
    with closing(connect(base)) as operating, closing(open_dense(index, base_path=base)) as dense:
        base_count = operating.execute("SELECT count(*) FROM candidate").fetchone()[0]
        sources = dict(operating.execute("SELECT id,identifier FROM source WHERE family='Ordnance Survey OpenMap Local'"))
        assert dense.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
        assert dense.execute("SELECT rtreecheck('candidate_bbox')").fetchone()[0] == "ok"
        assert not dense.execute("PRAGMA foreign_key_check").fetchall()
        fields = tuple(r["name"] for r in dense.execute("PRAGMA table_info(candidate)"))
        assert fields == CANDIDATE_FIELDS
        assert fields == tuple(r["name"] for r in operating.execute("PRAGMA table_info(candidate)"))
        metadata = {k: json.loads(v) for k, v in dense.execute("SELECT key,value FROM metadata")}
        assert base_count == metadata["base_candidate_count"]
        boats = list(extras(path=index, base_path=base))
        assert 0 < len(boats) <= MAX_EXTRAS
        assert len(boats) == metadata["supplementary_count"]
        assert len(boats) == dense.execute("SELECT count(*) FROM candidate_bbox").fetchone()[0]
        routes = {ident: sh.from_wkb(blob) for ident, blob in dense.execute("SELECT * FROM approach")}
        prior_access = {ident: sh.from_wkb(blob) for ident, blob in dense.execute("SELECT * FROM operational_approach")}
        assert len(routes) == len(boats)
        original = list(candidates(operating, DOMAIN))
        assert len(original) == base_count
        old_ids = {row["id"] for row in original}
        old_uids = {row["uid"] for row in original}
        assert len({row["uid"] for row in boats}) == len(boats)
        assert not old_ids.intersection(r["id"] for r in boats)
        assert not old_uids.intersection(r["uid"] for r in boats)
        assert all(tuple(r) == CANDIDATE_FIELDS for r in boats)
        assert not dense.execute("""
            SELECT c.id FROM candidate AS c
            LEFT JOIN candidate_bbox AS b ON b.id=c.id
            WHERE b.id IS NULL OR c.easting*10<b.min_e OR c.easting*10>b.max_e
               OR c.northing*10<b.min_n OR c.northing*10>b.max_n LIMIT 1
        """).fetchall()

        summary = refine_check(boats, routes, prior_access, load_base(operating), original, Water(vector), sources)
    observed = {}
    for name, bounds in WINDOWS.items():
        scene = sh.box(*bounds)
        rows = list(extras(bounds, path=index, base_path=base))
        assert {r["uid"] for r in rows} == {r["uid"] for r in boats if scene.intersects(r["geometry"])}
        assert not any(not scene.intersects(x["geometry"]) for x in rows)
        observed[name] = {
            "supplementary": len(rows),
            "methods": dict(Counter(row["method"] for row in rows)),
            "contexts": len({r["context_id"] for r in rows}),
        }
    assert observed["Amberley legacy waterfront"]["supplementary"] == 0
    assert metadata["base_sha256"] == base_hash(base)
    audit = {
        "bases_unchanged": base_count, "supplementary_validated": len(boats),
        "operational_approaches_reserved": len(prior_access),
        "minimum_open_water_clearance_m": min(r["water_clearance_m"] for r in boats),
        "minimum_foreshore_clearance_m": min(
            (r["foreshore_clearance_m"] for r in boats if r["foreshore_clearance_m"] is not None),
            default=None,
        ),
        "minimum_reserved_exit_area_m2": round(min(g.area for g in routes.values()), 2),
        "counts": dict(summary), "views": observed, "base_sha256": metadata["base_sha256"],
    }
    temp = report_path.with_suffix(".json.partial")
    temp.write_text(json.dumps(audit, indent=2, sort_keys=True) + "\n")
    temp.replace(report_path)
    print(json.dumps(audit, indent=2, sort_keys=True))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--base", type=Path, default=_default())
    cli.add_argument("--index", type=Path, default=dense_path())
    cli.add_argument("--vector", type=Path, required=True)
    cli.add_argument("--audit", type=Path)
    args = cli.parse_args()
    report = args.audit or args.index.with_suffix(".validation.json")
    validate(args.base, args.index, args.vector, report)


if __name__ == "__main__":
    main()
