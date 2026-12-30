# Agricultural scene detail

This is a restartable, deduplicated local spatial index for explicitly mapped farmyards, selected farmland/vineyard extents, physical farm buildings and agricultural installations. It uses only the 49 cached regional GB OSM extracts and publishes `cache/roofs/agriculture/agriculture.sqlite3` under the backup-drive cache. Geometry and bounds are EPSG:27700 metres; queries return full, uncut Shapely geometry.

```python
from atlas.houses.agriculture import read
farm = read(466000, 138000, 473000, 145000, kinds='farmyard')
structures = read(466000, 138000, 473000, 145000, kinds=('building','installation'))
```

Each result has `kind`, `subtype`, `geometry` and an allowlisted `attributes` mapping. Kinds distinguish `farmyard`, `farmland`, `vineyard`, `building` and `installation`. Building subtypes include barn, farm auxiliary, stable, cowshed, pigsty, poultry house, farm, farmhouse, oast house, livestock building, sheepfold, greenhouse and silo. Installations include mapped silo and slurry-tank points or areas, bunker silos and greenhouse horticulture extents; point installations preserve their mapped position without inventing a footprint. Farmhouse footprints are included only when `building=farm` is explicitly mapped. Polygon geometry is capped at 1.5 km² and 5 km on its longest span to screen implausible mega-polygons. This can omit very large mapped agricultural extents. There is no broad building scan and no owner names, addresses, raw tags or object IDs in the published index. Stored optional physical attributes include selected roof/wall material or colour, roof shape, height, roof height, storeys, condition and building use.

The layer adds agricultural classification/detail to general building-footprint and land-use layers. `atlas.landuse.read` already includes `farmyard` and `farmland` context polygons, including greenhouse horticulture and vineyards under its farmland category. Those mapped extents can be represented in both layers. General building footprints also contain barns, farm auxiliaries, cowsheds, stables, farmhouses and greenhouses (roof/height codes are available through `atlas.houses.read_roofs`), so exact agricultural buildings overlap that catalogue too. This index retains explicit agricultural subtype plus richer selected physical attributes; it is complementary and does not replace those layers. Farmyard areas can also overlap buildings by design. Rendering code can use kind and subtype to avoid duplicate broad extents and to select structures.

## Survey snapshot and overlap

The full index contains 729,379 unique features from 49 regional extracts: 164,632 agricultural buildings, 23,667 installations, 126,122 farmyard polygons, 413,876 farmland polygons and 1,082 vineyard polygons. Repeated object evidence across regional extracts is reconciled by OSM identity and newest version. On seven 6 km square sample windows, the API returned the counts below. Exact-geometry comparisons confirm the farmyard and farmland extents largely duplicate `atlas.landuse` evidence by design; use that established layer for broad context unless subtype separation is needed.

| 6 km sample | Farmyards | Farmland | Vineyards | Buildings | Installations |
| --- | ---: | ---: | ---: | ---: | ---: |
| Lasham | 24 | 219 | 0 | 104 | 3 |
| Downs / Alfriston | 27 | 121 | 4 | 17 | 0 |
| Purbeck / Corfe Castle | 32 | 31 | 0 | 21 | 0 |
| Cotswolds / Stow-on-the-Wold | 12 | 141 | 0 | 36 | 0 |
| Welsh hills / Talgarth | 28 | 43 | 0 | 13 | 0 |
| North Yorkshire | 26 | 4 | 0 | 10 | 16 |
| Scotland / Aboyne | 14 | 216 | 0 | 32 | 2 |

[Spatial audit and exact land-use overlap counts](../../../cache/roofs/agriculture/audit.json)

## Build and provenance

From `work/atlas`, using the supplied environment:

```sh
../env/bin/python -m atlas.houses.agriculture.extract --vector cache/vector --out cache/roofs/agriculture/raw --jobs 2
../env/bin/python -m atlas.houses.agriculture.build --raw cache/roofs/agriculture/raw --out cache/roofs/agriculture/agriculture.sqlite3
```

Regional raw SQLite shards are reused when source size, modification time and extractor fingerprint match. Remove a shard or use `--force` to rebuild input evidence. The final database is atomically replaced. Extraction uses one libosmium worker per process; run with one or two Python workers to keep memory within the project limit.

Source data: © OpenStreetMap contributors, the locally cached Geofabrik regional extracts, Open Database License 1.0. Keep attribution and the applicable ODbL notice when redistributing derived data. See [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright) and [Geofabrik Great Britain extracts](https://download.geofabrik.de/europe/great-britain.html).
