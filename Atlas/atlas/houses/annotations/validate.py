"""Verify the full roof annotations index and audit representative local reads."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
from pathlib import Path
from time import perf_counter

import numpy as np
import shapely as sh

from . import HOME_SCOPES, connect, coverage, provenance, read
from .compile import measuring, plan_scope
from .hosts import BLOCK, CODE_SCOPE, match, roof_files, roof_outlines, tile
from .tags import classify, colours, MATERIAL

SPOTS = {
    "Lasham and Alton": (469000, 141000),
    "Challock and the North Downs": (601500, 150500),
    "Corfe and Purbeck": (396000, 82500),
    "Central London": (531000, 180000),
    "Cardiff": (318200, 176700),
    "West Wales coastal plain": (196000, 216000),
    "Edinburgh": (326000, 673000),
    "Inverness": (267000, 845000),
}
VALUES = {"hex", "rgb", "descriptive", "palette", "ral"}
DATA_KEYS = {"colours", "materials", "host_materials", "scope_basis", "solar_technology"}


def smoke_test():
    values, skipped = colours({
        "building:color": "#ab0", "wall:colour": "rgb(170,187,0)", "roof:color": "dark grey",
        "color": "arbitrary tag text",
    })
    assert values["wall"]["status"] == "single" and len(values["wall"]["options"]) == 2
    assert values["roof"]["options"] == [{"format": "descriptive", "label": "dark grey"}]
    assert skipped == 1 and "general" not in values
    conflict = colours({"building:colour": "red", "building:color": "blue"})[0]
    assert conflict["wall"]["status"] == "conflicting"
    multis = colours({"roof:colour": "white;grey", "roof:color": "white;gray"})[0]
    assert multis["roof"]["status"] == "multiple"
    evidence, _ = classify({"building": "house", "roof:solar_panels": "yes",
                            "building:material": "half-timbered", "roof:material": "slate"})
    assert evidence["scope"] == "home"
    assert evidence["materials"] == {"wall": ["half_timbered"], "roof": ["slate"]}
    assert evidence["solar"]["presence"] and not evidence["solar"]["direct"]
    ground, _ = classify({"power": "generator", "generator:source": "solar", "location": "ground"})
    assert ground["solar"]["mount"] == "non_roof"
    facility, _ = classify({"power": "plant", "plant:source": "solar", "location": "roof"})
    assert facility["solar"]["mount"] == "roof" and facility["solar"]["facility"]
    roofs = np.array([sh.box(0, 0, 20, 16), sh.box(30, 0, 40, 16)], dtype=object)
    candidates = np.array([
        sh.Point(10, 10), sh.Point(20.1, 10), sh.Point(39.9, 10), sh.box(5, 5, 12, 8),
        sh.box(20, 4, 34, 7),
    ], dtype=object)
    fits = match(candidates, [None] * 5, roofs, [("w1", 2, "one"), ("w2", 2, "one")])
    assert set(fits) == {0, 3}
    assert measuring(sh.MultiPolygon([sh.box(0, 0, 3, 6)])) == (18., 6., 3., 90.)
    assert measuring(sh.MultiPolygon([sh.box(0, 0, 3, 6), sh.box(5, 0, 8, 6)])) == (36., None, None, None)
    assert plan_scope("unclassified", None, "w1", 64, {}, 100, True)[0] == "residential_context"
    assert plan_scope("unclassified", None, None, 64, {}, 100, False)[0] == "unclassified"


def inspect_attributes(row):
    info = json.loads(row["annotations"])
    assert set(info) <= DATA_KEYS
    for key in ("materials", "host_materials"):
        if key in info:
            assert set(info[key]) <= {"wall", "roof"}
            for materials in info[key].values():
                assert set(materials) <= MATERIAL
    if row["feature_type"] == "colour":
        assert "colours" in info and set(info["colours"]) <= {"wall", "roof", "general"}
    else:
        assert "colours" not in info
    for colour in info.get("colours", {}).values():
        assert colour["status"] in {"single", "multiple", "partial", "conflicting"}
        assert colour["options"]
        for option in colour["options"]:
            assert set(option) <= {"format", "label", "rgb"} and option["format"] in VALUES
            if "rgb" in option:
                assert len(option["rgb"]) == 3
                assert all(isinstance(v, int) and 0 <= v <= 255 for v in option["rgb"])
    return info


def full_check(db):
    assert db.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
    assert db.execute("SELECT rtreecheck('feature_bbox')").fetchone()[0] == "ok"
    assert not db.execute("PRAGMA foreign_key_check").fetchall()
    assert db.execute("SELECT count(*) FROM source").fetchone()[0] == 49
    row_count = db.execute("SELECT count(*) FROM feature").fetchone()[0]
    assert db.execute("SELECT count(*) FROM feature_bbox").fetchone()[0] == row_count
    assert db.execute("SELECT sum(observations) FROM region_coverage").fetchone()[0] == row_count
    assert not db.execute("""
        SELECT f.id FROM feature AS f LEFT JOIN feature_bbox AS b ON b.id=f.id
        WHERE b.id IS NULL OR f.easting < b.min_e OR f.easting > b.max_e
           OR f.northing < b.min_n OR f.northing > b.max_n LIMIT 1
    """).fetchall()
    counts = Counter()
    cursor = db.execute("SELECT * FROM feature ORDER BY id")
    while batch := cursor.fetchmany(4000):
        geoms = sh.from_wkb([row["geometry"] for row in batch])
        assert sh.is_valid(geoms).all() and not sh.is_empty(geoms).any()
        types = sh.get_type_id(geoms)
        assert np.isin(types, (0, 3, 6)).all()
        assert np.isfinite(sh.bounds(geoms)).all()
        for row, shape in zip(batch, types, strict=True):
            uid, role, evidence = row["uid"], row["role"], row["evidence"]
            assert uid[0] in "nwr" and uid[1:].isdigit()
            assert (shape == 0) == (uid[0] == "n")
            if row["host_uid"]:
                assert row["host_uid"][0] in "wr" and row["host_uid"][1:].isdigit()
                assert row["host_region"]
            if evidence == "roof_geometry_match":
                assert row["host_uid"] and row["roof_cover"] >= .94
            if role in {"array_marker", "roof_presence"}:
                assert all(row[key] is None for key in ("area_m2", "length_m", "width_m", "axis_deg"))
            if role == "array_outline":
                assert row["area_m2"] > 0 and shape in {3, 6}
            if row["length_m"] is not None:
                assert row["length_m"] >= row["width_m"] > 0
            if role.endswith("_marker"):
                assert shape == 0
            info = inspect_attributes(row)
            counts[f"{row['feature_type']}/{row['scope']}"] += 1
            counts[f"{role}/{evidence}"] += 1
            counts["rows_with_host_material"] += "host_materials" in info
            counts["rows_with_direct_material"] += "materials" in info
            counts["rows_with_colour_and_exact_rgb"] += any(
                option["format"] in {"hex", "rgb"} for surface in info.get("colours", {}).values()
                for option in surface["options"]
            )
            counts["array_outlines_with_plan_dimensions"] += role == "array_outline" and row["width_m"] is not None
    assert counts["array_outlines_with_plan_dimensions"] > 0
    return counts


def spot_checks(path, roof_index=None):
    result = {}
    for area, (x, y) in SPOTS.items():
        bounds = (x - 6000, y - 6000, x + 6000, y + 6000)
        clock = perf_counter()
        values = read(*bounds, path=path)
        elapsed = round((perf_counter() - clock) * 1000, 1)
        assert values, area
        assert all(row["scope"] in HOME_SCOPES for row in values)
        counts = Counter(row["feature_type"] for row in values)
        counts["solar_measured_outline"] = sum(row["role"] == "array_outline" for row in values)
        counts["solar_with_roof_footprint"] = sum(
            bool(row["host_uid"]) for row in values if row["feature_type"] == "solar"
        )
        if roof_index:
            west, south = tile(*bounds[:2])
            east, north = tile(*bounds[2:])
            target = sh.box(*bounds)
            explicit_homes = set()
            for tx in range(west, east + 1, BLOCK):
                for ty in range(south, north + 1, BLOCK):
                    outlines, records = roof_outlines(roof_index.get((tx, ty), ()))
                    inside = sh.intersects(outlines, target)
                    explicit_homes.update(
                        uid for (uid, category, _), included in zip(records, inside, strict=True)
                        if included and CODE_SCOPE.get(category) == "home"
                    )
            counts["explicit_dwelling_ways_in_roof_index"] = len(explicit_homes)
            counts["explicit_dwelling_ways_with_surface_colour"] = len({
                row["uid"] for row in values if row["feature_type"] == "colour"
                and row["role"] == "building" and row["uid"] in explicit_homes
                and any(data["status"] == "single"
                        for surface, data in row["annotations"]["colours"].items()
                        if surface in {"wall", "roof"})
            })
            counts["explicit_dwelling_ways_with_solar_observation"] = len({
                row["host_uid"] for row in values if row["feature_type"] == "solar"
                and row["host_uid"] in explicit_homes
            })
        examples = {}
        for row in values:
            if row["role"] == "array_outline" and row["width_m"] is not None and row["scope"] == "home":
                examples.setdefault("solar_outline", example(row))
            if row["feature_type"] == "colour" and row["role"] == "building":
                # Prefixes are OSM object kinds and no household identifiers are exported.
                examples.setdefault("colour", example(row))
        result[area] = {"bounds_bng_m": bounds, "counts": dict(counts), "examples": examples,
                        "query_ms": elapsed}
    return result


def example(row):
    return {key: row[key] for key in (
        "uid", "role", "scope", "evidence", "easting", "northing", "host_uid", "area_m2", "length_m",
        "width_m", "axis_deg", "annotations",
    )}


def validate(path, audit, cache=None):
    smoke_test()
    with closing(connect(path)) as db:
        counts = full_check(db)
        grouped = db.execute("""
            SELECT region,feature_type,count(*) AS observations,count(DISTINCT host_uid) AS roofs
            FROM feature WHERE scope IN ('home','residential_context') GROUP BY region,feature_type
        """)
        regions = [dict(row) for row in grouped]
        evidence = [dict(row) for row in db.execute("""
            SELECT scope, role,evidence,count(*) AS observations,count(DISTINCT host_uid) AS roofs
            FROM feature WHERE feature_type='solar' GROUP BY scope,role,evidence
        """)]
    meta = provenance(path)
    outlines = Path(cache) / "roofs" / "osm" if cache else path.parents[2] / "roofs" / "osm"
    roof_index = roof_files(outlines) if outlines.is_dir() else None
    result = {
        "bytes": path.stat().st_size, "counts": dict(counts),
        "catalogue_metadata": meta,
        "solar_by_role_and_scope": evidence,
        "regional_housing_counts": regions, "coverage": coverage(path),
        "spatial_checks": spot_checks(path, roof_index),
    }
    temp = audit.with_suffix(".partial")
    temp.write_text(json.dumps(result, ensure_ascii=False, sort_keys=True, indent=2) + "\n")
    temp.replace(audit)
    print(json.dumps({"bytes": result["bytes"], "counts": result["counts"],
                      "query_spots": {k: v["counts"] for k, v in result["spatial_checks"].items()}},
                     indent=2, sort_keys=True))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalogue", type=Path)
    parser.add_argument("--audit", required=True, type=Path)
    parser.add_argument("--cache", type=Path)
    opt = parser.parse_args()
    validate(opt.catalogue.resolve(), opt.audit, opt.cache)


if __name__ == "__main__":
    main()
