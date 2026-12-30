# Great Britain town and landmark evidence

The catalogue supplies British National Grid positions, building outlines and orientation for landmark scenery. It covers the 49 available Geofabrik extracts for England, Scotland and Wales. Buildings, building parts, mapped walls, named settlements, site boundaries and point markers retain distinct geometry roles. Individual roof and wall polygons remain available, including interior rings at places such as Denbigh Castle. An optional survey sidecar adds sampled height above ground where paired LiDAR rasters cover the mapped fabric.

## Read the catalogue

The cache contains `towns.sqlite3`, `heights.sqlite3` and `coverage.json` after the national build. The source tools remain in this directory. Import `catalogue.py` from this directory in a Python environment with Shapely.

```python
from catalogue import (
    components, connect, connect_surveys, descendants, get, height_field, iter_bbox,
    observation, os_matches, previous_parents, previous_placements,
)

db = connect("/path/to/towns.sqlite3")
surveys = connect_surveys("/path/to/heights.sqlite3")
bbox = (395700, 82000, 396200, 82450)
for item in iter_bbox(db, bbox, include_settlements=False):
    if item.footprint is not None:
        print(item.uid, item.kind, item.angle_rad, item.footprint_source, item.mapped_dimensions)

corfe = get(db, "w143114928")
for reason, score, element in components(db, corfe.uid):
    measurements = observation(surveys, element.uid)
    if measurements:
        print(element.uid, reason, measurements["cell_m"], measurements["supported_top_m"])
        patch = height_field(surveys, element.uid)
```

Each query returns full geometries. A building can appear in multiple block queries because its bounds cross a seam. Use the OSM or OS `uid` as the identity across blocks. `easting` and `northing` identify a point on the mapped geometry. The footprint axes describe the largest polygon's minimum-area rectangle. `angle_rad` is counterclockwise from grid east modulo π, with square axes treated as equivalent under a quarter-turn. The `roof_direction_grid` field translates an explicit OSM roof bearing to clockwise degrees from grid north. Roof material, shape, colour, architecture and construction tags remain in `tags` when supplied by the mapper.

### Geometry and ownership

| Field or query | Meaning |
| --- | --- |
| `geometry` and `geometry_role` | Mapped footprint, boundary, alignment or marker. A `members` geometry assembles evidence from a site relation that has no mapped outer boundary. |
| `footprint` | Mapped OSM footprint or a separately identified point-to-footprint fit. A broad site boundary remains a boundary. |
| `footprint_source` and `footprint_uid` | `osm`, `osm_point_fit` or `os_point_fit`. Compare the point's original `geometry` with any substitute shape. |
| `components(db, uid)` | Direct member, contained fabric, roof component and OSM point-fit links. More than one type of evidence can link the same pair. `point_fit` selection becomes an `osm_footprint` link whose score is distance in metres. Other spatial link scores express covered fraction. |
| `descendants(db, uid)` | The same physical assemblies traversed through their nested structures. For example, the mapped York Minster towers own smaller pinnacle footprints. |
| `os_matches(db, uid)` | Separate OS geometries ranked by area overlap or point fit. Overlapping polygons carry both coverage fractions. Only one unambiguous point fit can have `usable_fallback` set. |
| `prior_placements`, `previous_placements(db, uid)`, `previous_parents(db, uid)` | Exact imported XC architecture placements and their owner IDs. This permits existing authored or locally surveyed structures to take precedence. Linked mapped parts remain available for inspection. |
| `alias_of` | A more suitable feature represents the same mapped entity. The default bbox query omits aliases. Enable `include_aliases` for source inspection. |
| `priority` | Broad selection aid based on class and tagging. Level 4 includes major features. Level 1 includes contextual parts and fragments. Optional `min_priority` can skip these during a coarse pass. |

`mapped_dimensions` preserves parsed tags, including metre and imperial lengths, building levels, base heights, roof heights and derived eaves when both height tags are consistent. These tags reflect mapper observations. Unknown fields stay absent. Point tangencies, inconsistent roofs, very large footprints and overlapping contexts call for inspecting the evidence before using it as a model replacement.

### LiDAR observations

The separate height database checks available raster pairs over mapped building footprints. Fine surveys also sample a 2.5 m wide diagnostic strip along selected castle wall alignments. The strip records elevations around the mapped trace in a window of fixed width. OSM and OS footprints can both support sampling, with their sources carried in the result.

- `median_m`, `p90_m` and `p95_m` summarize valid DSM minus DTM cells. `raw_max_m` preserves the highest valid return. `supported_top_m` is present when there are enough samples to support a robust high estimate.
- Each candidate peak carries an east/north position, height, contributing cells, neighbouring high returns outside the footprint, and confidence. The prominence value is measured relative to the footprint median. These surface observations can include roof ridges, masonry or vegetation.
- `height_field` returns a transform and a NumPy masked array in metres. Row zero is the north edge. Cell centres sit half a cell from the west and north edges. Canonical storage is row-major, little-endian uint16 decimetres, compressed with zlib. Sentinel 65535 means no observation. These fields cover selected footprints and fine wall traces.
- The underlying sampling, acquisition date, building delineation and possible vegetation affect the interpretation. A narrow spire can be higher than the strongest return. The quality field identifies sparse or partial coverage, nearby high returns, low returns and major disagreement with a tagged height.
- Pairing requires matched Environment Agency tiles, both Welsh mosaics, or Scottish DTM and DSM from the same acquisition collection, source grid and native cell size. The UKCEH reader converts the local signed millimetre rasters to metres and checks the sparse tile tables on each layer. The builder can refresh observations while acquisition progresses.

The observation database identifies its companion catalogue by SHA-256. Use the same catalogue snapshot for both databases.

## Rebuild

Set `VECTOR` to the local Geofabrik PBF and OS OpenMap Local shapefile directory, `TOWNS` to this task's processed cache, and `SOURCE` to the Atlas source root. Set `COUNTRIES` to the project's BNG national boundary GeoJSON. The processed cache can live on a separate drive.

```sh
python extract.py "$VECTOR" "$TOWNS/raw" --jobs 2
python build.py "$TOWNS/raw" "$TOWNS/towns.sqlite3" \
  --vector "$VECTOR" --countries "$COUNTRIES" \
  --previous "$SOURCE/preview1-checks/architecture/architecture.csv"
python survey.py "$TOWNS/towns.sqlite3" "$TOWNS/heights.sqlite3" \
  --ea "$ATLAS_CACHE/elevation" "$PREVIOUS_CACHE/elevation" \
  --ceh "$ATLAS_CACHE/ceh" --wales "$ATLAS_CACHE/wales" --scotland "$ATLAS_CACHE/scotland"
python validate.py "$TOWNS/towns.sqlite3" --surveys "$TOWNS/heights.sqlite3" \
  --report "$TOWNS/coverage.json" --full
```

Extraction uses pyosmium, pyproj and Shapely. Assembly adds NumPy and Pyogrio. The survey sidecar additionally uses Rasterio. Use a Python SQLite build with R-tree support. The renderer-facing catalogue module uses SQLite and Shapely. NumPy is only needed when reading a height field. Each staged region and database is written to a temporary file and moved into place after successful processing. Re-running extraction reuses regional caches whose source metadata and extraction revision match. Assembly retains one canonical record per source feature and one alias per equivalent mapped entity. OS matches preserve separate geometries with their original coordinates.

The validation command checks SQLite integrity and referential consistency, source and class coverage, actual bounds, footprints, region assignment, major site outlines, walls and component links. It exercises Corfe Castle, Denbigh Castle, Lincoln and Winchester cathedrals, Edinburgh Castle, St Giles’ Cathedral and Bell Rock Lighthouse. In the full index it also checks York Minster and Wembley Stadium. When the height database is supplied it checks available surface results against broad expected bounds and verifies decoded raster fields.

Use the [paired elevation refresh commands](REFRESH.md) for a later LiDAR coverage snapshot.

## Follow-up one-metre LiDAR areas

`missing.geojson` starts with 420 proposed England areas at priority 5 for the existing Atlas CEH collector's `--extra` argument. It includes mapped outlines of major buildings and named bridges, each surrounded by 240 m. The selection omits buildings covered by the first pass, includes the discussed Wight, Kent and Cotswold gaps, and spreads the remaining space across religious, defensive, civic, coastal, industrial and transport landmarks. Each feature records its source ID, label, class, BNG anchor and the evidence used to draw its outline. The bridge catalogue adds priority tower patches where the UKCEH tile directory confirms a source surface and the area still needs coverage.

```sh
python bridges.py "$VECTOR" "$TOWNS/bridges.json.gz"
python missing.py "$TOWNS/towns.sqlite3" "$TOWNS/bridges.json.gz" \
  "$SOURCE" "$COUNTRIES" "$TOWNS/missing.geojson"
```

The named bridge scan is a separate input to the additional elevation request. The national town catalogue keeps the focus on buildings and mapped site fabric.

The companion [bridge catalogue](CROSSINGS.md) supplies transport axes, span geometry, source-tagged support footprints and terrain profiles for major crossings.

## Attribution

See the [procedural scenery source notes](SCENERY_SOURCES.md) for scene credits and the evidence to retain with baked features.

The geographical catalogue contains information © OpenStreetMap contributors, via Geofabrik. The derived OpenStreetMap database is available under the Open Database Licence 1.0. The catalogue retains OSM object identifiers and the relevant source-extract provenance. [OpenStreetMap attribution and licence](https://www.openstreetmap.org/copyright) · [Geofabrik extracts](https://download.geofabrik.de/europe/united-kingdom.html) · [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/)

Contains OS data © Crown copyright and database right 2026. OS OpenMap Local contributes independently surveyed footprints and important-building point markers. Contains public sector information licensed under the Open Government Licence v3.0. [OS OpenMap Local](https://www.ordnancesurvey.co.uk/products/os-open-map-local) · [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/)

Height provenance names the contributing rasters and collection. Environment Agency copyright and/or database right 2022. Welsh Government and NRW via DataMapWales. Scottish source collection credits appear in the adjoining Scottish cache documentation. UKCEH provenance refers to its merged 1 m England and Wales rasters. [Environment Agency survey catalogue](https://environment.data.gov.uk/DefraDataDownload/?Mode=survey) · [DataMapWales LiDAR](https://datamap.gov.wales/maps/lidar-data-download/) · [Scottish Public Sector LiDAR Dataset](https://registry.opendata.aws/scottish-lidar/) · [UKCEH survey record](https://catalogue.ceh.ac.uk/id/34443359-64c0-4909-9f27-bb5d47f1153f)
