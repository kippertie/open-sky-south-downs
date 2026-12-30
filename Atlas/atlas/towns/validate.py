"""Audit catalogue geometry, coverage and reproducible landmark examples."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

import shapely as sh

from catalogue import (components, connect, connect_surveys, descendants, get, height_field, iter_bbox,
                       observation, os_matches, previous_placements)


SAMPLES = {
    # Expected easting, northing anchors are BNG metres, rounded from the
    # mapped envelope. The tolerances allow the interior label to move within it.
    "w143114928": ("Corfe Castle", "England", "boundary", 395948, 82243, 90),
    "r1420592": ("Denbigh Castle", "Wales", "footprint", 305115, 365791, 100),
    "w747923968": ("Lincoln Cathedral", "England", "footprint", 497797, 371806, 35),
    "w41766672": ("Winchester Cathedral", "England", "footprint", 448222, 129268, 35),
    "w4301292": ("Edinburgh Castle", "Scotland", "boundary", 325132, 673500, 100),
    "w42407060": ("St Giles' Cathedral", "Scotland", "footprint", 325729, 673579, 25),
    "w710617370": ("Bell Rock Lighthouse", "Scotland", "footprint", 376215, 726957, 12),
}
MIN_COMPONENT_COUNTS = {
    "w143114928": 18, "w747923968": 12, "w41766672": 5, "w4301292": 30, "w42407060": 15,
}
FULL_SAMPLES = {
    "w117730322": ("Lulworth Castle", "England", "footprint", 385329, 82174, 30),
    "w28750371": ("York Minster", "England", "footprint", 460322, 452197, 35),
    "w369161987": ("St Paul's Cathedral", "England", "footprint", 532046, 181143, 35),
    "r12942436": ("Wembley Stadium", "England", "boundary", 519367, 185534, 120),
}


def summarized_geometry(g):
    return {
        "type": g.geom_type,
        "valid": g.is_valid,
        "area_m2": round(g.area, 2),
        "shape_length_m": round(g.length, 2),
        "interior_rings": sum(len(p.interiors) for p in sh.get_parts(g) if p.geom_type == "Polygon"),
    }


def audit_example(db, surveys, uid, reference, *, previous, os_required):
    name, country, role, east, north, tolerance = reference
    feature = get(db, uid)
    if not feature:
        raise AssertionError(f"Missing source feature {uid} for {name}")
    assert name in (feature.name, feature.tags.get("name:en")), (uid, feature.name)
    assert feature.country == country and feature.geometry_role == role, (uid, feature)
    assert feature.geometry.is_valid and not feature.geometry.is_empty
    assert feature.geometry.distance(sh.Point(east, north)) <= tolerance, (uid, feature.geometry.bounds)
    local = list(iter_bbox(db, (east-tolerance, north-tolerance, east+tolerance, north+tolerance)))
    assert any(item.uid == uid for item in local), f"Missing bbox entry for {uid}"
    parts = {}
    reasons = Counter()
    for reason, _, part in components(db, uid):
        parts[part.uid] = part
        reasons[reason] += 1
    assert len(parts) >= MIN_COMPONENT_COUNTS.get(uid, 0), (uid, len(parts))
    for part in descendants(db, uid):
        parts[part.uid] = part
    if role == "boundary":
        assert feature.footprint is None, f"Site boundary reported as building for {uid}"
    elif role == "footprint":
        assert feature.footprint.is_valid
    geom = summarized_geometry(feature.geometry)
    if uid == "r1420592":
        assert geom["interior_rings"] >= 1 and 2100 <= geom["area_m2"] <= 5700, geom
    if uid == "w710617370":
        assert 34 <= feature.mapped_dimensions["height_m"] <= 37, feature.mapped_dimensions
    if uid == "w28750371":
        assert sum(p.mapped_dimensions.get("height_m", 0) >= 54 for p in parts.values()) >= 3
    if uid == "w369161987":
        assert any(p.tags.get("roof:shape") == "dome" and
                   p.mapped_dimensions.get("height_m", 0) >= 80 for p in parts.values())
    if uid == "r12942436":
        assert any(p.kind == "stadium_arch" and
                   p.mapped_dimensions.get("height_m", 0) >= 120 for p in parts.values())
    previous_items = previous_placements(db, uid)
    if previous and uid in ("w747923968", "w41766672"):
        assert len(previous_items) >= 7, (uid, previous_items)
    matches = list(os_matches(db, uid))
    if os_required and uid in ("w747923968", "w41766672"):
        assert any(item["method"] == "overlap" and item["feature_cover"] > .50 for item in matches), (uid, matches)
    lidar = observation(surveys, uid) if surveys else None
    if lidar:
        field = height_field(surveys, uid)
        if field:
            info, heights = field
            assert 0 < heights.count() <= info["rows"] * info["cols"]
            assert 0 <= float(heights.max()) <= 400
        lidar_summary = {k: lidar[k] for k in ("family", "cell_m", "measured_cells", "raw_max_m",
                                              "supported_top_m", "raw_peak_e", "raw_peak_n", "quality")}
        lidar_summary["field_shape"] = list(field[1].shape) if field else None
        if uid == "r1420592" and lidar["cell_m"] <= 1:
            assert lidar["measured_cells"] > 200 and field is not None
    else:
        lidar_summary = None
    part_surveys = [reading for uid in parts if surveys and (reading := observation(surveys, uid))]
    return {
        "name": name, "country": country, "kind": feature.kind, "geometry_role": role,
        "easting": feature.easting, "northing": feature.northing,
        "geometry": geom, "angle_rad": feature.angle_rad, "mapped_dimensions": feature.mapped_dimensions,
        "components": len(parts), "measured_parts": sum(bool(p.mapped_dimensions) for p in parts.values()),
        "component_types": dict(Counter(p.kind for p in parts.values())),
        "component_evidence": dict(reasons),
        "previous_model_placements": len(previous_items),
        "os_matches": [{k: m[k] for k in ("footprint_uid", "method", "confidence",
                                          "feature_cover", "os_cover")} for m in matches],
        "lidar": lidar_summary,
        "surveyed_parts": len(part_surveys),
        "highest_part_return_m": max((value["raw_max_m"] for value in part_surveys), default=None),
    }


def query_dict(db, sql):
    return {str(key): value for key, value in db.execute(sql)}


def check_geometry(db):
    checks = db.execute("SELECT uid,geom,easting,northing FROM feature ORDER BY id")
    checked = 0
    while rows := checks.fetchmany(12000):
        features = sh.from_wkb([row["geom"] for row in rows])
        anchors = sh.points([(row["easting"], row["northing"]) for row in rows])
        valid = sh.is_valid(features) & ~sh.is_empty(features) & sh.dwithin(features, anchors, .03)
        if not valid.all():
            raise AssertionError(f"Invalid geometry or anchor for {[r['uid'] for r, ok in zip(rows, valid) if not ok][:12]}")
        checked += len(rows)
    return checked


def run(args):
    with connect(args.catalogue) as db:
        h = connect_surveys(args.surveys) if args.surveys else None
        try:
            columns = ("feature", "link", "os_footprint", "os_match", "previous_architecture", "feature_bbox")
            counts = {key: db.execute(f"SELECT count(*) FROM {key}").fetchone()[0] for key in columns}
            counts["usable_os_point_fallbacks"] = db.execute(
                "SELECT count(*) FROM os_match WHERE usable_fallback=1"
            ).fetchone()[0]
            assert counts["feature"] == counts["feature_bbox"]
            checked = check_geometry(db) if args.full else None
            assert db.execute("PRAGMA quick_check").fetchone()[0] == "ok"
            assert db.execute("PRAGMA foreign_key_check").fetchone() is None
            assert db.execute("""
                SELECT count(*) FROM feature WHERE duplicate_of=id
            """).fetchone()[0] == 0
            source = query_dict(db, "SELECT family,count(*) FROM source GROUP BY family")
            role = query_dict(db, "SELECT role,count(*) FROM feature WHERE duplicate_of IS NULL GROUP BY role")
            country = query_dict(db, "SELECT country,count(*) FROM feature WHERE duplicate_of IS NULL GROUP BY country")
            classes = query_dict(db, """SELECT kind,count(*) FROM feature WHERE duplicate_of IS NULL
                                 AND role!='settlement' GROUP BY kind ORDER BY count(*) DESC,kind""")
            tags = query_dict(db, """SELECT country,count(height_m) FROM feature WHERE duplicate_of IS NULL
                              AND role!='settlement' GROUP BY country""")
            if args.full:
                assert source.get("OpenStreetMap", 0) == 49, source
                assert all(country.get(x, 0) > 2500 for x in ("England", "Scotland", "Wales")), country
                assert classes.get("lighthouse", 0) >= 100, classes.get("lighthouse")
                assert classes.get("castle", 0) >= 100, classes.get("castle")
                assert db.execute("SELECT count(*) FROM feature WHERE name='York Minster'").fetchone()[0]
                assert db.execute("SELECT count(*) FROM feature WHERE name='Wembley Stadium'").fetchone()[0]
                assert counts["os_footprint"] > 20000
            samples = SAMPLES | FULL_SAMPLES if args.full else SAMPLES
            checks = {
                uid: audit_example(db, h, uid, ref, previous=counts["previous_architecture"] > 0,
                                   os_required=counts["os_footprint"] > 0)
                for uid, ref in samples.items()
            }
            if h:
                with args.catalogue.open("rb") as file:
                    catalogue_hash = hashlib.file_digest(file, "sha256").hexdigest()
                assert h.execute("""
                    SELECT value FROM metadata WHERE key='catalogue_sha256'
                    """).fetchone()[0] == catalogue_hash, "Survey evidence belongs to a different catalogue"
                assert h.execute("PRAGMA quick_check").fetchone()[0] == "ok"
                assert h.execute("PRAGMA foreign_key_check").fetchone() is None
                for key, interval in {
                    "w747923968": (65, 92), "w41766672": (40, 49), "w148368366": (13, 28),
                }.items():
                    data = observation(h, key)
                    assert data and interval[0] <= data["raw_max_m"] <= interval[1], (key, data)
                by_survey_source = query_dict(h, """
                    SELECT s.family,count(*) FROM survey_pair s JOIN observation o ON s.id=o.survey_id
                    GROUP BY s.family
                    """)
                field_count = h.execute("SELECT count(*) FROM field").fetchone()[0]
            else:
                by_survey_source, field_count = {}, 0
            data = dict(
                catalogue_bytes=args.catalogue.stat().st_size,
                survey_bytes=args.surveys.stat().st_size if args.surveys else None,
                row_counts=counts, source_counts=source, canonical_counts_by_country=country,
                canonical_counts_by_role=role, class_counts=classes, osm_explicit_height_counts_by_country=tags,
                height_observation_sources=by_survey_source, height_field_count=field_count, examples=checks,
                checked_feature_geometries=checked,
            )
        finally:
            if h:
                h.close()
    formatted = json.dumps(data, indent=2, sort_keys=True, ensure_ascii=False) + "\n"
    if args.report:
        temp = args.report.with_suffix(args.report.suffix + ".part")
        temp.write_text(formatted, encoding="utf-8")
        temp.replace(args.report)
    else:
        print(formatted, end="")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalogue", type=Path)
    parser.add_argument("--surveys", type=Path)
    parser.add_argument("--report", type=Path)
    parser.add_argument("--full", action="store_true")
    run(parser.parse_args())


if __name__ == "__main__":
    main()
