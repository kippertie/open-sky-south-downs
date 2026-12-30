# Holiday structures and camping places

Compact, restartable local spatial index for explicitly mapped holiday chalets, beach huts, static caravans/mobile homes, caravan sites, campsites, holiday parks and pitches. It reads only the 49 cached regional OSM extracts and stores EPSG:27700 geometry in `cache/roofs/holiday/holiday.sqlite3` on the backup drive. No names, addresses, contact details, raw tags or OSM IDs are exposed.

`kind='structure'` means a mapped `building=chalet|beach_hut|static_caravan|mobile_home|cabin` (or polygon `tourism=chalet`). These are the explicit physical building types only; generic residential houses and live transport features are excluded. `kind='park'` means a site/park extent (`tourism=caravan_site|camp_site|holiday_park` or `landuse=caravan_site`). `kind='pitch'` means an explicitly mapped camp pitch. Site polygons are context and are not counted as structures. Nodes remain points; footprints are never invented. Same OSM feature across regions is reconciled by identity/version, then exact same kind/subtype/geometry duplicates are collapsed.

Each record has `kind`, `subtype`, full Shapely `geometry` and allowlisted `attributes` (optional capacity counts or basic physical dimensions). Query in British National Grid metres:

```python
import os
os.environ['ATLAS_HOLIDAY_DB'] = '/Volumes/Scenery/Atlas/cache/roofs/holiday/holiday.sqlite3'
from atlas.houses.holiday import read
places = read(430000, 80000, 440000, 90000)
structures = read(430000, 80000, 440000, 90000, kinds='structure')
parks_and_pitches = read(430000, 80000, 440000, 90000, kinds=('park', 'pitch'))
```

The build writes counts to the database metadata and prints them on completion. Run from `work/atlas`:

```sh
../env/bin/python -m atlas.houses.holiday.extract --vector cache/vector --out "$XC_CACHE/roofs/holiday/raw" --jobs 2
../env/bin/python -m atlas.houses.holiday.build --raw "$XC_CACHE/roofs/holiday/raw" --out "$XC_CACHE/roofs/holiday/holiday.sqlite3"
```

The raw per-region shards are restartable and reused when source size, modification time and extractor fingerprint match. OSM source data: © OpenStreetMap contributors, ODbL 1.0.
