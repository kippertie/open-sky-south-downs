# Railway scenery evidence

The local index contains mapped railway tracks, railway stations and station buildings, platform lines and outlines, canopy and shelter footprints, signal boxes, signals, crossings, switches, turntables and other lineside structures. Geometry is British National Grid (EPSG:27700) with 0.1 m coordinate precision. Geometry represents the cached map evidence. A platform line still needs a width choice if rendered as a surface.

## Query

```python
from atlas.monuments.rail import RailIndex

with RailIndex() as rail:
    for feature in rail.query(
        (466000, 133700, 478000, 145700),
        kinds=("platform", "canopy", "shelter", "signal_box", "track"),
        states="active",
        surface_only=True,
    ):
        geometry = feature.geometry
        attributes = feature.attributes
```

`RailIndex()` opens `$XC_CACHE/monuments/rail/britain.sqlite3` or `cache/monuments/rail/britain.sqlite3`. Pass a database path directly for other indexes. Bounds are west, south, east, north in metres. Queries yield intersecting geometries with a stable OSM ID. `exact=False` uses bounding boxes alone. With no filters, results include inactive, tunnelled and underground evidence.

- `kind` identifies the object. `mode` distinguishes mapped rail, narrow gauge, miniature, light rail, tram, subway, monorail and funicular where recorded. `state` reflects mapped lifecycle tags. `heritage` records explicit preserved or tourism use. Track endpoint OSM node IDs and line orientation are preserved.
- `tags` holds selected source values, including electrification, gauge, service, bridge, tunnel, cover, cutting, embankment, layer, platform side, surface, dimensions, materials and roof cues. `dimensions` adds parsed metre dimensions, integer layers and gauge in millimetres where unambiguous.
- `attributes` provides separately recorded `bridge`, `covered`, `tunnel` and `underground` flags. A building canopy can cover rail at a station. Track visibility filtering uses tunnel and underground evidence. Layer and electrification tags retain their mapped values.
- Explicit rail features use `attributes["source"] == "osm_tags"`. Generic shelter and canopy features need measured platform overlap. They carry `source == "platform_overlap"` and a `related_platform` ID. Only features with rail tags or a rail mode enter the station/platform set. Station canopies with no mapped footprint will be absent.

## Build and verify

Run from `work/atlas` using the existing Python environment. The build reads the 49 existing regional PBFs offline and uses up to two extraction workers. It coalesces overlapping PBF records by OSM element ID, retaining the newest and fullest geometry, and coalesces identical area ways and relations with the same retained attributes. It publishes a SQLite R-tree and recorded source timestamps.

```sh
export XC_CACHE="$PWD/cache"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
../env/bin/python -m atlas.monuments.rail.build --jobs 2 --prune-raw
../env/bin/python -m atlas.monuments.rail.validate \
  --out "$XC_CACHE/monuments/rail/validation.json"
```

Validation checks the SQLite and R-tree integrity, geometries, provenance links, lifecycle and bus tagging rules, and samples at Alton, Medstead and Four Marks, Alresford, Arundel, Dorchester South and West, Eastleigh, Porthmadog Harbour, Glenfinnan, and Dunkeld and Birnam. The report records track modes and lengths, bridge/tunnel counts, measured platform geometry types, and tagged or platform-associated structures. There are two mapped Alton platform polygons and a signal-box footprint. Eastleigh includes a mapped multipolygon relation for a platform canopy. Porthmadog Harbour includes tagged 597 mm narrow-gauge track.

The verified 27 December 2026 snapshot contains 221,644 features, including 102,686 active track ways, 8,735 platforms, 855 canopies, 1,138 shelters, 520 signal boxes, and 8,702 level crossings. The SQLite index occupies 120 MiB. One Greater London platform relation, `r8081587`, has invalid source geometry and was skipped.

Source data © OpenStreetMap contributors, licensed under the Open Database License. Regional extracts were provided by Geofabrik. The cache keeps public railway feature names and references plus physical and transport attributes. [OpenStreetMap attribution and licence](https://www.openstreetmap.org/copyright) · [Geofabrik extracts](https://download.geofabrik.de/)
