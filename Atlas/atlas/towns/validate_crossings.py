"""Verify bridge evidence and named landmark profiles across Great Britain."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

import numpy as np
import shapely as sh

from crossing_catalogue import (axes, connect, connect_profiles, deck_profile, documentary_stations, iter_bbox,
                                mapped_supports, named, os_alignment, profile_summary, support_observations,
                                way_parts)


CASES = {
    "Severn Bridge": ("suspension", 1500, 1900),
    "Prince of Wales Bridge": ("cable_stayed", 4850, 5250),
    "Humber Bridge": ("suspension", 2150, 2350),
    "Clifton Suspension Bridge": ("suspension", 205, 235),
    "Menai Bridge": ("suspension", 310, 400),
    "Britannia Bridge": ("arch", 410, 565),
    "Forth Bridge": ("cantilever", 2450, 2900),
    "Forth Road Bridge": ("suspension", 2420, 2630),
    "Queensferry Crossing": ("cable_stayed", 2550, 2800),
    "Tay Bridge": ("beam", 3160, 3750),
    "Tay Road Bridge": ("box_girder", 2190, 2550),
    "Tamar Bridge": ("suspension", 585, 690),
    "Royal Albert Bridge": ("bowstring", 590, 715),
    "Kessock Bridge": ("cable_stayed", 995, 1120),
    "Ouse Valley Viaduct": ("arch", 410, 475),
    "Ribblehead Viaduct": ("arch", 375, 460),
    "Tees Transporter Bridge": ("transporter", 165, 230),
}
MAPPED_PYLONS = {
    "Menai Bridge": 2, "Britannia Bridge": 3, "Forth Bridge": 10,
    "Forth Road Bridge": 2, "Queensferry Crossing": 3,
}
DOCUMENTARY_STATIONS = {"Prince of Wales Bridge", "Humber Bridge", "Clifton Suspension Bridge"}
ESTUARY = {
    "Severn Bridge", "Prince of Wales Bridge", "Humber Bridge", "Menai Bridge",
    "Britannia Bridge", "Forth Bridge", "Forth Road Bridge", "Queensferry Crossing",
    "Tay Bridge", "Tay Road Bridge", "Tamar Bridge", "Kessock Bridge",
}


def sample_bridge(db, profiles, name, limits):
    expected_type, low, high = limits
    options = list(named(db, name))
    bridge = next((b for b in options if low <= b.length_m <= high), None)
    assert bridge is not None, (name, [(b.uid, b.length_m) for b in options])
    assert bridge.design == expected_type, (name, bridge.design, bridge.design_source)
    assert bridge.main_axis.is_valid and bridge.main_axis.length > 0
    assert bridge.width_m > 1 and len(list(way_parts(db, bridge.uid))) >= 1
    e, n = bridge.easting, bridge.northing
    assert any(b.uid == bridge.uid for b in iter_bbox(db, (e-15, n-15, e+15, n+15)))
    supports = list(mapped_supports(db, bridge.uid))
    hints = list(documentary_stations(db, bridge.uid))
    assert len(supports) >= MAPPED_PYLONS.get(name, 0), (name, len(supports))
    if name in DOCUMENTARY_STATIONS:
        # Preserve mapped piers when their source has them; otherwise the
        # published spans produce position cues with explicit uncertainty.
        assert len(hints) + len(supports) >= 2, (name, hints, supports)
    if name == "Severn Bridge" and (bridge.reviewed_reference or {}).get("east_approach_m"):
        assert len(hints) == 2 and 975 <= hints[1]["station_m"] - hints[0]["station_m"] <= 1030
    if name in ESTUARY:
        assert max(bridge.os_water.values(), default=0) >= bridge.length_m * .25, (name, bridge.os_water)
    modes = list(axes(db, bridge.uid))
    if name in ("Severn Bridge", "Humber Bridge", "Forth Road Bridge", "Kessock Bridge", "Tamar Bridge"):
        assert modes[0]["mode"] == "road", (name, modes[0]["mode"])
    if name == "Forth Bridge":
        assert modes[0]["mode"] == "rail"
    if name == "Forth Road Bridge":
        assert len([b for b in options if low <= b.length_m <= high]) == 1
        towers = sorted(p["station_m"] for p in supports if p["kind"] == "pylon")
        assert len(towers) == 2 and 1002 <= towers[1] - towers[0] <= 1010, towers
    if name == "Queensferry Crossing":
        towers = sorted(p["station_m"] for p in supports if p["kind"] == "pylon")
        assert len(towers) == 3 and all(630 <= b - a <= 670 for a, b in zip(towers, towers[1:])), towers
    os_segments = list(os_alignment(db, bridge.uid))
    survey = profile_summary(profiles, bridge.uid) if profiles else None
    observations = None
    if survey is not None:
        marks = list(deck_profile(profiles, bridge.uid))
        assert len(marks) == survey["n_samples"]
        assert len(marks) >= 8 and abs(marks[-1]["station_m"] - bridge.length_m) <= .05
        assert all(a["station_m"] < b["station_m"] for a, b in zip(marks[:-1], marks[1:]))
        assert all((m["deck_m"] is not None) == (m["deck_evidence"] not in ("missing", "no_fixed_deck")) for m in marks)
        if name == "Tay Road Bridge":
            assert all(m["documentary_deck_m"] is not None for m in marks)
            assert {marks[0]["documentary_deck_m"], marks[-1]["documentary_deck_m"]} == {9.7, 38.}
        if name == "Tees Transporter Bridge":
            assert all(m["deck_m"] is None for m in marks)
        if name in ("Humber Bridge", "Severn Bridge", "Prince of Wales Bridge",
                    "Forth Bridge", "Forth Road Bridge", "Queensferry Crossing"):
            assert survey["deck_measured"] >= 10, (name, survey)
        for m in marks:
            if m["water_type"] == "tidal" and m["deck_evidence"] == "filtered_surface" and (
                    bridge.design in ("suspension", "cable_stayed", "cantilever")):
                if .10 * bridge.length_m < m["station_m"] < .90 * bridge.length_m:
                    assert m["deck_m"] > 7, (name, m)
        observations = list(support_observations(profiles, bridge.uid))
        survey["documentary_deck_samples"] = sum(m["documentary_deck_m"] is not None for m in marks)
        survey["water_evidence_counts"] = dict(Counter(
            m["water_evidence"] for m in marks if m["water_evidence"] is not None
        ))
    return {
        "uid": bridge.uid, "design": bridge.design, "design_source": bridge.design_source,
        "structural_material": bridge.material, "length_m": bridge.length_m, "width_m": bridge.width_m,
        "modes": bridge.modes, "width_source": bridge.width_source, "easting": bridge.easting,
        "northing": bridge.northing, "water": bridge.os_water, "mapped_supports": len(supports),
        "documentary_stations": len(hints), "sampled_supports": len(observations or []),
        "os_alignment_segments": len(os_segments), "transport_axes": len(modes),
        "reviewed_reference": bridge.reviewed_reference, "survey": survey,
    }


def run(args):
    with connect(args.crossings) as db:
        heights = connect_profiles(args.profiles) if args.profiles else None
        try:
            assert db.execute("PRAGMA quick_check").fetchone()[0] == "ok"
            assert db.execute("PRAGMA foreign_key_check").fetchone() is None
            counts = {k: db.execute(f"SELECT count(*) FROM {k}").fetchone()[0] for k in (
                "bridge", "bounds", "axis", "part", "support", "layout_hint", "os_axis_part", "source"
            )}
            assert counts["bridge"] == counts["bounds"]
            assert counts["source"] == 49 and counts["support"] > 50 and counts["os_axis_part"] > 0
            for table in ("axis", "support"):
                cursor = db.execute(f"""
                    SELECT p.geom,b.min_e,b.min_n,b.max_e,b.max_n
                    FROM {table} p JOIN bounds b ON b.id=p.bridge_id
                """)
                while rows := cursor.fetchmany(3000):
                    shapes = sh.from_wkb([row[0] for row in rows])
                    actual = sh.bounds(shapes)
                    indexed = np.array([tuple(row)[1:] for row in rows])
                    assert sh.is_valid(shapes).all() and np.isfinite(actual).all(), table
                    assert np.all(actual[:, :2] >= indexed[:, :2] - .01), table
                    assert np.all(actual[:, 2:] <= indexed[:, 2:] + .01), table
            types = dict(db.execute("""
                SELECT design,count(*) FROM bridge GROUP BY design ORDER BY count(*) DESC
            """).fetchall())
            mode = dict(db.execute("SELECT mode,count(*) FROM axis GROUP BY mode").fetchall())
            priorities = dict(db.execute("SELECT priority,count(*) FROM bridge GROUP BY priority").fetchall())
            samples = {name: sample_bridge(db, heights, name, limits) for name, limits in CASES.items()}
            if heights:
                assert heights.execute("PRAGMA quick_check").fetchone()[0] == "ok"
                assert heights.execute("PRAGMA foreign_key_check").fetchone() is None
                with args.crossings.open("rb") as f:
                    sha = hashlib.file_digest(f, "sha256").hexdigest()
                assert heights.execute("""
                    SELECT value FROM meta WHERE key='crossing_catalogue_sha256'
                """).fetchone()[0] == sha
                sources = dict(heights.execute("""
                    SELECT deck_evidence,count(*) FROM sample GROUP BY deck_evidence
                """).fetchall())
                counts["profiled_crossings"] = heights.execute("SELECT count(DISTINCT uid) FROM profile").fetchone()[0]
                counts["profile_axes"] = heights.execute("SELECT count(*) FROM profile").fetchone()[0]
                counts["profile_stations"] = heights.execute("SELECT count(*) FROM sample").fetchone()[0]
                counts["profiled_supports"] = heights.execute("SELECT count(*) FROM support_profile").fetchone()[0]
            else:
                sources = {}
            outcome = {
                "crossings_bytes": args.crossings.stat().st_size,
                "profile_bytes": args.profiles.stat().st_size if args.profiles else None,
                "counts": counts, "designs": types, "axis_modes": mode,
                "priorities": priorities, "height_evidence_counts": sources, "examples": samples,
            }
        finally:
            if heights is not None:
                heights.close()
    content = json.dumps(outcome, indent=2, ensure_ascii=False, sort_keys=True) + "\n"
    if args.output:
        file = args.output.with_suffix(args.output.suffix + ".part")
        file.write_text(content, encoding="utf-8")
        file.replace(args.output)
    else:
        print(content, end="")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("crossings", type=Path)
    parser.add_argument("--profiles", type=Path)
    parser.add_argument("--output", type=Path)
    run(parser.parse_args())


if __name__ == "__main__":
    main()
