"""Validate all civic geometry, privacy controls and representative flight regions."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
from pathlib import Path
from time import perf_counter

import numpy as np
import shapely as sh

from ... import landuse
from . import KINDS, connect, coverage, provenance, read
from .build import measure, peers
from .tags import ACCESS, BOX, FORMS, GRADE, KIOSK, MATERIALS, REGISTRATION, ROOFS, SAFE_REF, SURFACES
from .tags import fields, kind

SPOTS = {
    "Corfe village and square": (396040, 82060, 500),
    "East Meon": (468075, 122120, 650),
    "Lasham village": (467605, 142525, 600),
    "South Downs near Butser and Petersfield": (471800, 120900, 6000),
    "North Downs near Challock": (601700, 150700, 6000),
    "Cotswolds around Painswick": (386600, 209600, 2800),
    "Cotswold market towns around Stow": (418900, 225800, 5300),
    "Talgarth and the Black Mountains": (315800, 234000, 6000),
    "Sutton Bank and Thirsk": (450300, 482200, 6000),
    "Aboyne and Deeside": (353000, 798800, 6500),
    "Central London": (530500, 180100, 6000),
}
FIELDS = {
    "access", "colour", "direction_grid_deg", "direction_true_deg", "form", "kiosk_model",
    "landuse_classes_expected", "material", "post_box_type", "registration", "roof_material",
    "roof_shape", "square_type", "surface", "tagged_dimensions_m",
}


def smoke():
    assert kind({"place": "square", "access": "private"}, "area") is None
    assert kind({"highway": "pedestrian"}, "line") is None
    assert kind({"highway": "pedestrian"}, "area") is None
    assert kind({"highway": "pedestrian", "area": "yes"}, "area") == "pedestrian_area"
    assert kind({"barrier": "gate", "gate:type": "lychgate"}, "line") == "lychgate"
    assert kind({"historic": "memorial", "memorial": "war_memorial"}, "point") == "war_memorial"
    assert kind({"historic": "memorial", "memorial": "memorial_plaque"}, "point") is None
    assert kind({"historic": "monument", "memorial": "plaque;stone"}, "point") is None
    assert kind({"historic": "monument", "tomb": "yes"}, "area") is None
    assert kind({"historic": "grave", "material": "stone"}, "point") is None
    assert kind({"historic": "memorial", "memorial": "statue"}, "point") == "monument"
    assert kind({"tower:type": "clock"}, "area") == "clock_tower"
    assert kind({"amenity": "telephone", "booth": "K6"}, "point") == "telephone_kiosk"
    values = fields({"amenity": "telephone", "booth": "K6", "height": "92 cm",
                     "direction": "NW", "listed_status": "Grade II",
                     "ref:nhle": "1234567", "name": "example", "inscription": "example",
                     "addr:street": "example", "colour": "red", "material": "cast iron"},
                    "telephone_kiosk", "point", False)
    assert values == {
        "material": ["cast_iron"], "colour": ["red"], "tagged_dimensions_m": {"height": .92},
        "direction_true_deg": 315., "kiosk_model": ["K6"],
        "registration": {"grade": "II", "register_refs": {"nhle": "1234567"}},
    }
    assert measure(sh.box(0, 0, 8, 3), "area") == (24., 8., 3., 0., "rectilinear")
    assert measure(sh.Point(1, 1), "point") == (None,) * 5
    rows = [
        ("n1", 1, 1, "test", "public_square", "point"),
        ("w2", 1, 3, "test", "public_square", "area"),
        ("n3", 1, 1, "test", "public_square", "point"),
        ("w4", 1, 3, "test", "pedestrian_area", "area"),
    ]
    geoms = np.array([sh.Point(1, 1), sh.box(0, 0, 4, 4), sh.Point(7, 7), sh.box(5, 5, 9, 9)], dtype=object)
    assert peers(rows, geoms) == {0: ("w2", "same_kind_contains"), 2: ("w4", "square_in_pedestrian_area")}


def check_fields(info):
    assert set(info) <= FIELDS
    sets = {
        "form": FORMS, "surface": SURFACES, "material": MATERIALS,
        "roof_material": MATERIALS | {"tile", "tiles", "thatch", "lead", "shingle"},
        "roof_shape": ROOFS, "kiosk_model": {model.upper() for model in KIOSK},
        "post_box_type": set(BOX.values()),
        "landuse_classes_expected": {"recreation", "cemetery", "footway", "paved", "grass", "gravel"},
    }
    for key, allowed in sets.items():
        if values := info.get(key):
            assert set(values) <= allowed
    if "access" in info:
        assert info["access"] in ACCESS
    if "registration" in info:
        reg = info["registration"]
        assert set(reg) <= {"designation", "heritage_level", "grade", "register_refs"}
        assert "designation" not in reg or reg["designation"] in REGISTRATION
        assert "grade" not in reg or reg["grade"] in GRADE.values()
        assert "heritage_level" not in reg or 1 <= reg["heritage_level"] <= 9
        for key, value in reg.get("register_refs", {}).items():
            assert key in {"nhle", "cadw", "hes", "scheduled_monument"}
            assert SAFE_REF.fullmatch(value)
    for d in info.get("tagged_dimensions_m", {}).values():
        assert 0. < d <= 1500.
    if "direction_grid_deg" in info:
        assert 0. <= info["direction_grid_deg"] < 360. and 0. <= info["direction_true_deg"] < 360.


def check(db):
    assert db.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
    assert db.execute("SELECT rtreecheck('feature_bbox')").fetchone()[0] == "ok"
    assert not db.execute("PRAGMA foreign_key_check").fetchall()
    count = db.execute("SELECT count(*) FROM feature").fetchone()[0]
    assert count > 1000
    assert db.execute("SELECT count(*) FROM source").fetchone()[0] == 49
    assert db.execute("SELECT count(*) FROM feature_bbox").fetchone()[0] == count
    assert db.execute("SELECT sum(features) FROM region_coverage").fetchone()[0] == count
    breakdown = Counter()
    source = db.execute("""
        SELECT f.*,b.min_e,b.max_e,b.min_n,b.max_n
        FROM feature AS f JOIN feature_bbox AS b ON f.id=b.id ORDER BY f.id
    """)
    while batch := source.fetchmany(4000):
        shapes = sh.from_wkb([row["geometry"] for row in batch])
        assert sh.is_valid(shapes).all() and not sh.is_empty(shapes).any()
        anchors = sh.points([row["anchor_e"] for row in batch], [row["anchor_n"] for row in batch])
        assert np.max(sh.distance(shapes, anchors), initial=0) < 0.001
        coordinates = sh.get_coordinates(shapes)
        assert np.isfinite(coordinates).all()
        for row, bounds, shape in zip(batch, sh.bounds(shapes), sh.get_type_id(shapes), strict=True):
            uid, role, selected = row["uid"], row["role"], row["kind"]
            assert uid[0] in "nwr" and uid[1:].isdigit() and selected in KINDS
            assert (shape == 0) == (role == "point") == (uid[0] == "n")
            assert (shape in {3, 6}) == (role == "area")
            assert row["min_e"] <= bounds[0] <= bounds[2] <= row["max_e"]
            assert row["min_n"] <= bounds[1] <= bounds[3] <= row["max_n"]
            if role == "point":
                assert all(row[k] is None for k in ("area_m2", "length_m", "width_m", "axis_deg"))
            if role == "line":
                assert selected == "lychgate" and row["length_m"] > 0
            if role == "area":
                assert row["area_m2"] > 0.
            if row["width_m"] is not None:
                assert 0. < row["width_m"] <= row["length_m"]
            attributes = json.loads(row["attributes"])
            check_fields(attributes)
            breakdown[f"{selected}/{role}"] += 1
    assert sum(breakdown.values()) == count
    return dict(sorted(breakdown.items()))


def area_environment(path, examples):
    found = []
    for row in examples:
        expected = row["attributes"].get("landuse_classes_expected", ())
        if not expected:
            continue
        g = row["geometry"]
        w, s, e, n = g.bounds
        nearby = landuse._read(path, w - 1, s - 1, e + 1, n + 1)
        overlap = {}
        for category in expected:
            layers = nearby.get(category, ())
            if len(layers):
                equivalent = sh.intersection(g, sh.union_all(layers))
                overlap[category] = round(min(equivalent.area / g.area, 1.), 3)
            else:
                overlap[category] = 0.
        found.append({"uid": row["uid"], "kind": row["kind"], "area_cover_by_landuse_class": overlap})
    return found


def compact_example(row):
    keys = (
        "uid", "kind", "role", "anchor_e", "anchor_n", "area_m2", "length_m", "width_m",
        "axis_deg", "geometry_form", "town_kind", "town_geometry_role", "area_peer_uid", "attributes",
    )
    return {key: row[key] for key in keys}


def inspect_spots(path, landuse_path):
    result = {}
    for key, (x, y, half) in SPOTS.items():
        window = (x - half, y - half, x + half, y + half)
        start = perf_counter()
        rows = read(*window, path=path)
        query_ms = round((perf_counter() - start) * 1000, 2)
        assert rows, key
        examples = {}
        for row in rows:
            selected = row["kind"]
            current = examples.get(selected)
            if not current or (current["role"] != "area" and row["role"] == "area"):
                examples[selected] = row
        counts = Counter(row["kind"] for row in rows)
        clean = read(*window, path=path, include_overlaps=False)
        assert all(row["town_kind"] is None and row["area_peer_basis"] != "same_kind_contains" for row in clean)
        assert len(clean) <= len(rows)
        result[key] = {
            "bounds_bng": window, "counts": dict(sorted(counts.items())), "read_ms": query_ms,
            "exact_town_overlaps": sum(row["town_kind"] is not None for row in rows),
            "examples": {kind: compact_example(row) for kind, row in examples.items()},
            "landuse_area_sample": area_environment(landuse_path, examples.values()),
        }
    return result


def validate(path, target, cache=None):
    smoke()
    with closing(connect(path)) as db:
        breakdown = check(db)
    land_path = (cache or path.parents[2]) / "landuse" / landuse.FILENAME
    meta = provenance(path)
    result = {
        "sqlite_bytes": path.stat().st_size, "catalogue": meta,
        "kind_roles": breakdown, "coverage": coverage(path),
        "spot_checks": inspect_spots(path, land_path),
    }
    temp = target.with_suffix(".partial")
    temp.write_text(json.dumps(result, indent=2, ensure_ascii=False, sort_keys=True) + "\n")
    temp.replace(target)
    print(json.dumps({"sqlite_bytes": result["sqlite_bytes"], "kind_roles": breakdown,
                      "spot_counts": {key: row["counts"] for key, row in result["spot_checks"].items()}},
                     indent=2, sort_keys=True))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("catalogue", type=Path)
    cli.add_argument("--audit", required=True, type=Path)
    cli.add_argument("--cache", type=Path)
    args = cli.parse_args()
    validate(args.catalogue.resolve(strict=True), args.audit, args.cache)


if __name__ == "__main__":
    main()
