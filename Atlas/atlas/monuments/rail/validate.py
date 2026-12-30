"""Check the rail spatial index and inspect representative station scenery."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
import math
from pathlib import Path
import sqlite3

from pyproj import Transformer
import shapely as sh

from .reader import RailIndex, database_path
from .tags import classify, metres


# Coordinates locate samples. Every feature and footprint reported comes from
# the database query. The circular radius is in BNG metres.
SAMPLES = {
    "Alton": (-0.967, 51.152, 360, "alton"),
    "Medstead and Four Marks": (-1.0458, 51.1134, 320, "medstead"),
    "Alresford": (-1.1610, 51.0883, 400, "alresford"),
    "Arundel": (-0.5461, 50.8481, 390, "arundel"),
    "Dorchester South and West": (-2.4411, 50.7106, 495, "dorchester"),
    "Eastleigh": (-1.3500, 50.9688, 400, "eastleigh"),
    "Porthmadog Harbour": (-4.1261, 52.9238, 420, "porthmadog"),
    "Glenfinnan": (-5.4490, 56.8727, 600, "glenfinnan"),
    "Dunkeld and Birnam": (-3.5775, 56.5566, 370, "dunkeld"),
}


class Tags(dict):
    """Iterable key/value pairs like the pyosmium tag list."""

    def __iter__(self):
        return iter(self.items())


def check_classifier():
    assert classify(Tags(public_transport="platform", bus="yes"), "line") is None
    assert classify(Tags(public_transport="platform", freight="yes"), "point") is None
    assert classify(Tags(public_transport="platform", train="yes"), "line").kind == "platform"
    assert classify(Tags(railway="platform", area="no"), "line", True).kind == "platform"
    assert classify(Tags(railway="platform"), "area").kind == "platform"
    assert classify(Tags(railway="platform"), "line", True) is None
    assert classify(Tags(railway="rail"), "line", True).kind == "track"
    assert classify(Tags(railway="rail", area="yes"), "area") is None
    assert classify(Tags(railway="construction", construction="narrow_gauge"), "line").mode == "narrow_gauge"
    assert classify(Tags(railway="construction", construction="rail"), "line").state == "construction"
    assert classify(Tags(railway="proposed", proposed="yes"), "line").state == "proposed"
    assert classify(Tags({"disused:railway": "station"}), "point").state == "disused"
    assert classify(Tags({"railway": "rail", "railway:preserved": "yes"}), "line").heritage
    assert classify(Tags(railway="signal"), "point").kind == "signal"
    assert classify(Tags(railway="level_crossing"), "point").kind == "level_crossing"
    assert classify(Tags(amenity="shelter", bus="yes"), "point") is None
    assert classify(Tags(amenity="shelter", train="yes"), "point").kind == "shelter"
    assert classify(Tags(building="roof"), "area").kind == "canopy_candidate"
    assert classify(Tags(building="roof", bus="yes"), "area") is None
    assert abs(metres("4' 10\"") - 1.4732) < 1.0e-8
    assert math.isclose(metres("815 mm"), .815)
    assert metres("6 - 8m") is None


def check_geometry(db):
    assert db.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
    assert db.execute("SELECT rtreecheck('spatial_index')").fetchone()[0] == "ok"
    assert db.execute("""
        SELECT count(*) FROM features AS f LEFT JOIN spatial_index AS i USING (id)
        WHERE i.id IS NULL OR i.min_x > f.min_x OR i.min_y > f.min_y OR
              i.max_x < f.max_x OR i.max_y < f.max_y
    """).fetchone()[0] == 0
    assert db.execute("""
        SELECT count(*) FROM spatial_index AS i LEFT JOIN features AS f USING (id) WHERE f.id IS NULL
    """).fetchone()[0] == 0
    assert db.execute("""
        SELECT count(*) FROM features WHERE
          (kind = 'track' AND (rank <> 2 OR start_node IS NULL OR end_node IS NULL)) OR
          (kind <> 'track' AND (start_node IS NOT NULL OR end_node IS NOT NULL)) OR
          (kind IN ('canopy_candidate', 'shelter_candidate')) OR
          surface <> ((json_extract(attributes, '$.underground') OR json_extract(attributes, '$.tunnel')) = 0)
    """).fetchone()[0] == 0
    assert db.execute("""
        SELECT count(*) FROM features AS f
        LEFT JOIN features AS p ON p.uid = json_extract(f.attributes, '$.related_platform')
        WHERE json_extract(f.attributes, '$.source') = 'platform_overlap'
        AND (p.id IS NULL OR p.kind <> 'platform')
    """).fetchone()[0] == 0
    assert db.execute("""
        SELECT count(*) FROM features, json_each(features.attributes, '$.tags')
        WHERE json_each.key LIKE 'addr:%' OR json_each.key LIKE 'contact:%'
              OR json_each.key IN ('email', 'phone', 'owner', 'user', 'operator')
    """).fetchone()[0] == 0

    shapes = Counter()
    tracks = Counter()
    cursor = db.execute("SELECT kind, state, mode, geometry FROM features")
    while rows := cursor.fetchmany(5000):
        geometries = sh.from_wkb([row[3] for row in rows])
        assert bool(sh.is_valid(geometries).all())
        assert not bool(sh.is_empty(geometries).any())
        for (kind, state, mode, _), geom in zip(rows, geometries):
            shapes[geom.geom_type] += 1
            if kind == "track":
                tracks[state, mode or "unspecified"] += geom.length
    return dict(shapes), {f"{state}/{mode}": round(value / 1000, 1)
                          for (state, mode), value in sorted(tracks.items())}


def sample_station(index, name, info):
    lon, lat, radius, search = info
    transform = Transformer.from_crs(4326, 27700, always_xy=True)
    east, north = transform.transform(lon, lat)
    centre = sh.Point(east, north)
    bounds = east - radius, north - radius, east + radius, north + radius
    features = [f for f in index.query(bounds) if f.geometry.distance(centre) <= radius]
    by_kind = Counter(f.kind for f in features)
    tracks = [f for f in features if f.kind == "track" and f.state == "active"]
    stations = [f for f in features if f.kind == "station" and search in f.tags.get("name", "").lower()]
    assert tracks, f"No active track near {name}"
    assert stations, f"No matching rail station near {name}"
    assert by_kind["platform"] > 0, f"No mapped platform near {name}"
    if name in ("Medstead and Four Marks", "Alresford"):
        assert any(f.heritage for f in tracks), f"No explicit heritage track evidence near {name}"
    if name == "Porthmadog Harbour":
        assert any(f.mode == "narrow_gauge" for f in tracks), "No narrow-gauge track at Porthmadog"
    structures = [f for f in features if f.kind in ("canopy", "shelter", "signal_box", "station_building")]
    if name in ("Eastleigh", "Dunkeld and Birnam"):
        assert any(f.kind == "canopy" and f.geometry.area > 0 and
                   f.attributes["source"] == "platform_overlap" for f in structures), (
            f"No platform canopy footprint matched at {name}"
        )
    return {
        "centre_bng": [round(east, 1), round(north, 1)],
        "radius_m": radius,
        "stations": [{"uid": f.uid, "name": f.tags.get("name"), "status": f.state} for f in stations],
        "by_kind": dict(by_kind),
        "active_track_modes": dict(Counter(f.mode or "unspecified" for f in tracks)),
        "heritage_track_ways": sum(f.heritage for f in tracks),
        "track_gauges_mm": sorted({gauge for f in tracks for gauge in f.dimensions.get("gauge_mm", [])}),
        "electrification_tags": dict(Counter(f.tags["electrified"] for f in tracks if "electrified" in f.tags)),
        "platform_geometry": dict(Counter(f.geometry.geom_type for f in features if f.kind == "platform")),
        "structures": [
            {"uid": f.uid, "kind": f.kind, "geometry": f.geometry.geom_type,
             "source": f.attributes["source"], "related_platform": f.attributes.get("related_platform"),
             "area_m2": round(f.geometry.area, 1)}
            for f in structures
        ],
    }


def validate(db_path):
    check_classifier()
    with closing(sqlite3.connect(db_path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        geometry_types, track_km = check_geometry(db)
        series = dict(db.execute("""
            SELECT json_extract(attributes,'$.tags.electrified'), count(*) FROM features
            WHERE kind = 'track' AND state = 'active' AND json_type(attributes,'$.tags.electrified') IS NOT NULL
            GROUP BY 1
        """))
        active_track = db.execute("""
            SELECT count(*), sum(heritage), sum(surface = 0),
                   sum(json_extract(attributes, '$.bridge')),
                   sum(json_extract(attributes, '$.tunnel')),
                   sum(json_extract(attributes, '$.underground'))
            FROM features WHERE kind = 'track' AND state = 'active'
        """).fetchone()
    with RailIndex(db_path) as index:
        metadata = index.metadata()
        assert metadata["counts"]["features"] == sum(geometry_types.values())
        samples = {name: sample_station(index, name, info) for name, info in SAMPLES.items()}
    return {
        "source_extracts": len(metadata["sources"]),
        "snapshot_min": min(s["snapshot"] for s in metadata["sources"] if s["snapshot"]),
        "snapshot_max": max(s["snapshot"] for s in metadata["sources"] if s["snapshot"]),
        "crs": metadata["crs"],
        "counts": metadata["counts"],
        "by_kind": metadata["by_kind"],
        "by_state": metadata["by_state"],
        "by_mode": metadata["by_mode"],
        "geometry_types": geometry_types,
        "mapped_track_way_km": track_km,
        "active_track_ways": dict(zip(
            ("total", "heritage", "below_surface", "bridge", "tunnel", "underground"), active_track
        )),
        "electrified_active_track_ways_by_tag": series,
        "samples": samples,
        "database_bytes": db_path.stat().st_size,
        "integrity": "passed",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("database", nargs="?", type=Path, default=database_path())
    parser.add_argument("--out", type=Path)
    opts = parser.parse_args()
    report = json.dumps(validate(opts.database), sort_keys=True, indent=2)
    if opts.out:
        opts.out.write_text(report + "\n", encoding="utf-8")
    else:
        print(report)


if __name__ == "__main__":
    main()
