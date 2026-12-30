# Village greens, civic spaces and street furniture

`cache/monuments/greens/greens.sqlite3` indexes physical features from the 49 cached British Geofabrik OpenStreetMap extracts. It records mapped civic spaces and distinctive furniture at their source locations in British National Grid metres. The extraction uses explicit structured tags and preserves source uncertainty.

## Read a local area

From `work/atlas`, with the existing Python environment:

```python
from atlas.monuments.greens import KINDS, coverage, provenance, read

e, n = 396_040, 82_060
window = (e - 500, n - 500, e + 500, n + 500)
all_features = read(*window)
village_spaces = read(*window, kinds=("village_green", "public_square", "pedestrian_area"))
furniture = read(*window, kinds=("market_cross", "wayside_cross", "monument", "telephone_kiosk", "post_box"))
counts_by_extract = coverage()
sources = provenance()
```

The reader returns dictionaries with full intersecting Shapely geometries and opens the SQLite index read-only. Bounds are west, south, east, north in EPSG:27700. Polygonal areas and footprints retain their holes and separate parts. Individual points are returned when the map gives a position alone. Qualifying mapped lychgate ways can be lines. Pass `path=` to read a database at another location.

The `kind` field distinguishes village greens, market and general squares, pedestrian area polygons, churchyards, cemeteries, lychgates, market and wayside crosses, war memorials, monuments, clock towers, bandstands, fountains, telephone kiosks, post boxes, village pumps, public wells, maypoles, village signs, stocks, milestones and wayside shrines. A mapped market cross requires a structured subtype tag. A stone cross with generic monument tags remains a stone-cross-form monument.

## Geometry and physical evidence

| Fields | Use |
| --- | --- |
| `role`, `geometry` | A point, measured area or footprint, or lychgate line. Use a source point for placement and an explicit tagged dimension when available. |
| `centroid_e`, `centroid_n`, `anchor_e`, `anchor_n` | Geometric centroid and a point on the actual geometry, respectively. Choose the anchor when geometry is concave or has holes. |
| `area_m2`, `length_m`, `width_m`, `axis_deg` | Mapped horizontal geometry measurements. An elongated single-component footprint supplies a long axis anticlockwise from grid east modulo 180. A straight lychgate line provides its mapped span and axis. |
| `geometry_form` | Broad horizontal shape inferred from mapped plan shape. The values are `roundish`, `rectilinear`, `irregular` and `multipart`. This field describes geometry, separate from an explicitly tagged form. |
| `attributes["tagged_dimensions_m"]` | Explicit height, width, length, diameter or roof height, parsed from metric or simple feet notation. These are source tag values and can differ from horizontal geometry. |
| `attributes["surface"]`, `material`, `roof_material`, `roof_shape`, `form`, `colour` | Controlled source values. An untagged colour, paving, roof or material has no value. |
| `attributes["direction_true_deg"]`, `direction_grid_deg` | Explicit map direction clockwise from true north and its conversion to clockwise from BNG grid north. These are directional bearings, distinct from the undirected plan axis. |
| `attributes["kiosk_model"]`, `post_box_type`, `square_type` | Distinguish mapped kiosk model such as K6, pillar/wall/lamp postal mounts, and marketplace or mapped square. A kiosk model indicates a shape family. Use explicitly mapped colour as its colour evidence. |
| `attributes["registration"]`, `access` | Controlled designation, grade, numeric heritage level or structured register reference when mapped, plus an explicit access class when present. Use the separate registration fields for the statutory designations mapped in the source snapshot. |

The layer includes the public-facing location and form of collective memorials. Individual grave, tomb and plaque tags, names, inscriptions, addresses, operators and personal tags are excluded. A generic monument inside a mapped churchyard or cemetery is conservatively excluded because it can be an individual burial feature. Tagged wayside crosses and war memorials are retained as independently typed objects. Pedestrian streets and paths are kept only as explicitly tagged area features. Use a square point for placement. Shape and surface evidence come from the associated geometry and explicit tags.

## Overlap and coverage

`town_kind` and `town_geometry_role` flag exact OSM object identifiers already present in `towns.sqlite3`. An exact source match may still be represented differently by different render layers. Apply suppression only when a corresponding town object is being rendered. `area_peer_uid` links a point to a single covering source area. `same_kind_contains` often indicates a redundant point and area. `square_in_pedestrian_area` records containment of a square point in a pedestrian polygon without adopting that polygon as the square's boundary. By default the reader includes these rows. `include_overlaps=False` omits exact towns matches and same-kind covered points.

Ground attributes include `landuse_classes_expected` where the same OSM area and tags also qualify under the existing Atlas land-use classification. Village greens commonly overlap `recreation`, graveyards and cemeteries overlap `cemetery`, and pedestrian areas often overlap `footway` and a surface class. Reuse the same ground polygon or combine its surface treatment once. The audit independently intersects example polygons with the indexed land-use data and records their overlap fractions.

Coverage is grouped by kind, geometry role and deduplicated source extract. These are the 47 English extract partitions plus Wales and Scotland. Where source extracts overlap, the newest OSM version is preferred, then the higher geometry role and richer geometry, then alphabetical source order. The audit includes local reads around Corfe, East Meon, Lasham, the Downs, the Cotswolds, Talgarth, Sutton Bank and Deeside.

### Current survey

The 49-extract build contains 164,663 records, including 42,880 polygons and 4,161 records with mapped designation, grade or register evidence. Of the polygons, 2,190 are village greens, 855 are public squares, 15,712 are pedestrian areas, 14,223 are churchyards and 7,511 are cemeteries. There are 301 lychgates, 4,159 war memorials, 148 clock towers, 580 bandstands, 2,784 fountains and 16,799 telephone kiosks. The catalogue identifies 3,159 exact towns matches and 39,503 expected land-use overlaps. All 33 sampled land-use category matches covered at least 90% of the corresponding footprint.

| Local example | Evidence |
| --- | --- |
| Corfe Castle square | Stone cross `n1601778753` at BNG 396026.1, 82082.3, Grade II K6 kiosk `n4595547443`, pillar post box and a 2,127 m² churchyard. The square itself is available through its mapped furniture and adjoining grounds. |
| East Meon | Grade II K6 kiosk `n10616921295`, war memorial `n3422433120`, a wall and a lamp post box, and a 9,508 m² churchyard. |
| Lasham | Pillar post box `n3466305195` and the 2,430 m² churchyard `w676022406`. |
| Stow-on-the-Wold | The mapped square `w4305098` covers 2,630 m². Nearby mapped detail includes a Grade II K6 kiosk, greens and war memorials. |
| Painswick | Churchyard `w181607060` covers 8,853 m². The 5.6 km sample includes seven mapped village greens. |

The full audit includes geometry-role counts by extract, overlap checks and example fields. [Build audit](../../../cache/monuments/greens/audit.json)

## Regenerate

Use the existing vector, towns and land-use caches. Backup storage holds persistent outputs and temporary files. The input data and other Atlas layers are opened read-only.

```sh
cd work/atlas
cache='/Volumes/Scenery/Atlas/cache'
out="$cache/monuments/greens"
mkdir -p "$out"
export TMPDIR="$out"
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
nice -n 12 ../env/bin/python -m atlas.monuments.greens.extract --cache "$cache" --out "$out" --jobs 3
nice -n 12 ../env/bin/python -m atlas.monuments.greens.build --cache "$cache" --out "$out"
nice -n 12 ../env/bin/python -m atlas.monuments.greens.validate "$out/greens.sqlite3" --audit "$out/audit.json"
```

The extractor reuses each finished source shard when its input and extractor fingerprint match. `--force` rebuilds every shard. Index and audit publication use atomic replacement. Validation checks every geometry, the SQLite R-tree, source and area references, physical and registration fields, privacy exclusions and representative 1–13 km local queries.

## Provenance

© OpenStreetMap contributors. The source is the project's cached Geofabrik UK extracts under the Open Database License 1.0. The index preserves source snapshot timestamps and object IDs. Retain OpenStreetMap attribution in derived scenery and the applicable ODbL notice when redistributing the data. [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright) · [Geofabrik downloads](https://download.geofabrik.de/)
