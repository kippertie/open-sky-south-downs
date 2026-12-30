# Gliding-field scenery plans

The catalogue follows the club codes and positions in `cache/sites/matches.json`. Each directory record has a corresponding plan, including rows for historical records and unresolved identities. One directory record may point to several physical locations. Culdrose and Predannack are distinct examples.

All coordinates and geometries use British National Grid, EPSG:27700. Geometry units and widths are metres. Ground heights are metres relative to Ordnance Datum. Roof values are metres above the local bare-earth raster. This is a visual scenery dataset.

## Files and reader

| Cache file | Contents |
| --- | --- |
| `clubs.sqlite3` | Directory, location bounds, mapped aviation features, real building outlines, facility associations and provenance |
| `club-heights.sqlite3` | Paired surface/ground measurements of roof footprints, optional roof grids and strip terrain samples |
| `club-coverage.json` | Counts, verification results and coverage by directory code |
| `raw/*.json.gz` | Filtered regional OSM evidence used when rebuilding the catalogue |

`club_catalogue.py` exposes read-only access by directory code or site name. Shapely geometries and plain dictionaries are returned.

```python
from pathlib import Path
import club_catalogue as clubs

cache = Path("work/atlas/cache/clubs")
with clubs.connect(cache / "clubs.sqlite3") as plan:
    with clubs.connect_heights(cache / "club-heights.sqlite3") as lidar:
        for location in clubs.locations(plan, "Lasham"):
            for strip in clubs.strips(plan, location["id"]):
                stations = list(clubs.runway_ground(lidar, strip["uid"]))
                # strip["geometry"] is the axis, and strip["strip_geometry"] is optional.
            for feature in clubs.features(plan, location["id"]):
                if feature["site_role"] in {"hangar", "clubhouse"}:
                    roof = clubs.roof(lidar, feature["uid"])
                    alternatives = list(clubs.os_alternatives(plan, feature["uid"]))
```

`site_list` enumerates the directory, `site` looks up one entry, and `iter_bbox(db, (west, south, east, north))` searches the location extents. `source` and `height_source` resolve provenance keys, and `site_documentation` accesses supplemental public evidence by directory code. `roof_field` returns a north-first raster and its outer top-left coordinate and resolution. Its array has `NaN` for cells without valid returns. Roof sample rows carry the source, point count, valid fraction, percentiles, quality flags, and a supported upper height where the evidence passes the return filters. Fine roof grids can also carry a derived cross-section.

## Choosing geometry for scenery

- `geometry_role` identifies a boundary, footprint, marker, alignment or surface. `site_role` identifies how that feature is associated with this specific location. `source_uid`, `family`, `evidence` and `confidence` identify the basis of the geometry and association. Confidence is a reproducible heuristic.
- `hangar` and `clubhouse` indicate specific evidence for the function. `candidate_hangar` and `candidate_clubhouse` are inferred uses assigned to surveyed or mapped shapes. A `club_facility_marker` is only a point.
- `aeronautical_parking`, `aircraft_parking`, `vehicle_parking` and `trailer_parking` preserve distinctions when mapped text and tags support them. Windsocks are preserved where mapped. Parking features describe places and positions.
- An OSM runway centreline is preserved where mapped. An alignment derived from an individually mapped strip outline is labeled accordingly. A physical airport boundary alone supplies no strip. Widths carry their own evidence labels. `state` preserves explicit disused or abandoned OSM indications.
- `location.search_extent` represents the selection window used to associate local mapped features. A resolved `location.geometry` is the identified boundary or marker. Nearby surveyed outlines are matched to OSM by overlap, so the OS and OSM copies of the same building can be recognized through `os_alternatives`.
- Use `roof.supported_top_m` alongside `quality`, tagged dimensions and the optional field. Sparse, partial and adjacent returns can represent a finer local uncertainty than the nominal raster resolution. Centreline ground stations have explicit raster, coarse terrain or missing evidence.
- Dunstable's independently identified combined clubhouse and hangar uses the OSM footprint at Historic England's grid reference. The club describes an open grass field. Waldershare's independent documentary metre-grid position and converted approximate strip endpoints are marked as public documentary data. The sources and links for independent checks are in `club_references.json`.

## Rebuild

In the workspace directory, use the atlas Python environment and the completed source caches.

```sh
PY=work/env/bin/python
A=work/atlas/cache
C=work/atlas/atlas/clubs
"$PY" "$C/collect_clubs.py" "$A/vector" "$A/sites/matches.json" "$A/sites/osm.json" "$A/clubs/raw" --jobs 2
"$PY" "$C/build_clubs.py" "$A/clubs/raw" "$A/vector" "$A/sites/matches.json" "$A/sites/osm.json" "$A/clubs/clubs.sqlite3"
"$PY" "$C/club_heights.py" "$A/clubs/clubs.sqlite3" "$A/clubs/club-heights.sqlite3" \
    --ea "$A/elevation" --ceh "$A/ceh" --wales "$A/wales" --scotland "$A/scotland" \
    --terrain50 "$A/vector/terr50_gagg_gb.zip"
"$PY" "$C/validate_clubs.py" "$A/clubs/clubs.sqlite3" "$A/clubs/club-heights.sqlite3" \
    "$A/sites/matches.json" "$A/clubs/club-coverage.json"
```

The two databases are replaced atomically. The elevation database records the geometry file's SHA-256 so consumers can verify the pair. The elevation command reads locally available paired rasters for England, Scotland and Wales. Its station samples can also use separately available terrain and OS Terrain 50.

## Sources and attribution

See the [procedural scenery source notes](../towns/SCENERY_SOURCES.md) for scene credits and the source records to retain when a baked feature uses surveyed geometry, paired LiDAR or a direct public document.

- OpenStreetMap contributors via Geofabrik. Map geometries and derived data carry the Open Database License 1.0. [OpenStreetMap attribution and licence](https://www.openstreetmap.org/copyright)
- Contains OS data © Crown copyright and database right 2026. OpenMap Local and Terrain 50 are made available under the Open Government Licence v3.0. [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/)
- Environment Agency, UKCEH, Welsh Government and Scottish LiDAR survey provenance and dataset-specific attributions are embedded in the elevation database. Retain dataset source labels and attributions if exporting observations.
