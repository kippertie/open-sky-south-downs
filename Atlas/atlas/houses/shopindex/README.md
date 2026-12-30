# Mapped commercial fronts

The local index at `$XC_CACHE/roofs/shopindex/shopfronts.sqlite3` locates explicitly mapped shops, hospitality premises and public counter services from the 49 cached Geofabrik extracts covering England, Wales and Scotland.

## Read a window

From `work/atlas` with the existing Python environment:

```python
from atlas.houses.shopindex import KINDS, read

e, n = 396_040, 82_050
fronts = read(e - 450, n - 450, e + 450, n + 450)
pubs = read(e - 450, n - 450, e + 450, n + 450, kinds="pub")
```

Bounds are west, south, east and north in EPSG:27700 metres. The read-only query uses an SQLite R-tree and tests actual geometry intersection. It returns full, unclipped Shapely geometry. Pass `path=` to open a different index.

| Field | Meaning |
| --- | --- |
| `kind` | One of `bakery`, `bank`, `bar`, `butcher`, `cafe`, `convenience`, `grocer`, `hotel`, `kiosk`, `pharmacy`, `post_office`, `pub`, `restaurant`, `retail`, `salon`, `service`, `supermarket` or `takeaway`. |
| `role` | `footprint` for a polygon with an explicit building or building-part tag, `site` for a commercial outline with unclassified building status, and `point` for a mapped position. |
| `anchor_e`, `anchor_n` | The mapped point or a representative position within the area. A corroborating point from a merged node and footprint can supply the anchor. |
| `geometry` | Point, polygon or multipolygon in metres. Site outlines can include parking or other outdoor grounds. |
| `attributes.facade_material` | One controlled cladding material where explicitly tagged. |
| `attributes.facade_colour`, `attributes.facade_colour_name` | A mapped RGB colour as three integers from 0 to 255 or a supported descriptive colour such as `cream`. Facade tags take precedence over general wall tags. Conflicting values in the selected group leave the field empty. |
| `attributes.height_m`, `attributes.storeys` | An explicitly mapped dimension and positive whole number of storeys. |
| `attributes.entrance_e`, `attributes.entrance_n` | A tagged entrance on a business node or on the outer ring of its mapped building. A single main or shop entrance takes precedence over generic entrance nodes. |
| `attributes.entrance_true_deg`, `attributes.entrance_grid_deg` | A tagged entrance bearing, clockwise from true north and converted to clockwise from BNG grid north. |

Only populated physical attributes appear. The index distinguishes mapped customer-facing shop and amenity types from broad retail land use. The filter excludes tagged private access, home businesses, houses, warehouses, industrial premises, mobile traders, online-only shops, indoor units, explicitly elevated or subterranean floors, vacant units and lifecycle tags. An eligible business in a mixed-use terrace can still appear. Ground-floor eligibility follows the level tag when present. The feature catalogue uses mapped survey evidence, including point-only entries where the exact unit and façade are uncertain. It keeps no displayed names, contact information, addresses, operators, branding or free text. Internal OSM object keys are used across overlapping source extracts and are omitted by the reader.

Duplicate OSM objects prefer the newest observed version, then the richer geometry, then the first source alphabetically. Identical normalized geometries of the same controlled OSM subtype collapse to a single record. A point and area pair collapse when they share a subtype and each has a single match by geometric containment. The mapped footprint supersedes its paired point, and a mapped point supersedes its paired site outline. Multiple businesses in a shared footprint and uncertain overlaps remain available.

## Current survey

The 27 December 2026 snapshots contain 418,162 deduplicated frontages, comprising 143,304 mapped building footprints, 263,817 mapped points and 11,041 site outlines. There are 37,164 pubs, 38,800 cafés, 33,814 convenience shops, 9,987 supermarkets and 8,116 post offices. The index carries 11,902 entrance positions, 20,558 tagged storey counts, 605 tagged heights and 4,806 explicit facade materials.

| Sample | BNG centre | Half-width | Frontages | Building footprints |
| --- | --- | ---: | ---: | ---: |
| Alton | 471400, 139300 | 450 m | 120 | 65 |
| Corfe Castle | 396040, 82050 | 450 m | 23 | 6 |
| Stow-on-the-Wold | 419180, 225750 | 500 m | 128 | 108 |
| Talgarth | 315800, 234000 | 1,500 m | 21 | 9 |
| Aboyne | 352650, 798650 | 1,500 m | 30 | 13 |

[Full spatial audit](../../../cache/roofs/shopindex/audit.json)

## Regenerate

Use the project’s existing local extracts and Python environment. The index, regional shards, temporary compilation tables, logs and audit are stored on the backup drive.

```sh
cd work/atlas
export XC_CACHE='/Volumes/Scenery/Atlas/cache'
out="$XC_CACHE/roofs/shopindex"
mkdir -p "$out"
export TMPDIR="$out" PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1

../env/bin/python -m atlas.houses.shopindex.extract --cache "$XC_CACHE" --out "$out" --jobs 2 > "$out/extract.log"
../env/bin/python -m atlas.houses.shopindex.build --cache "$XC_CACHE" --out "$out" > "$out/build.log"
../env/bin/python -m atlas.houses.shopindex.validate "$out/shopfronts.sqlite3" --audit "$out/audit.json" > "$out/validate.log"
../env/bin/python -m unittest atlas.houses.shopindex.test_shopindex
```

Changed input or extraction code invalidates the affected raw shards. Use `--force` on extraction to rebuild every shard. Publication atomically replaces the finished index. The audit checks the SQLite index, geometry and anchor integrity, spatial bounds, attribute allowlists, deduplication totals, regional counts, and local coverage.

© OpenStreetMap contributors. Source snapshots come from the cached Geofabrik regional extracts under the Open Database License 1.0. Retain OpenStreetMap attribution and the applicable ODbL notice when distributing derived data. [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright) · [Geofabrik downloads](https://download.geofabrik.de/)
