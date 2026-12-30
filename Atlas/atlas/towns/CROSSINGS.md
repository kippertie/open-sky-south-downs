# British bridge geometry and height evidence

`crossings.sqlite3` records mapped landmark crossings from the 49 local Geofabrik extracts. It keeps bridge outlines and road, rail, path and aqueduct ways, including separate parallel axes, OSM source identifiers, layers and width evidence. Major bridges have independent OS OpenMap Local road or rail matches where survey alignment agrees. OS water polygons identify water under the span or on both sides when the deck interrupts a mapped water polygon.

`crossing-profiles.sqlite3` adds ground and deck profiles. `crossing-coverage.json` verifies the named bridges and reports national coverage. The files belong to the same geometry snapshot.

## Read the evidence

```python
from crossing_catalogue import (
    axes, connect, connect_profiles, deck_profile, documentary_stations,
    iter_bbox, mapped_supports, named, os_alignment, support_observations,
    way_parts,
)

db = connect("/path/to/crossings.sqlite3")
heights = connect_profiles("/path/to/crossing-profiles.sqlite3")
crossing = next(named(db, "Humber Bridge"))
for axis in axes(db, crossing.uid):
    for station in deck_profile(heights, crossing.uid, axis["axis"]):
        print(station["east"], station["north"], station["deck_m"], station["deck_evidence"])
```

- The layout is in EPSG:27700 metres. The master axis usually follows a road or rail carriageway. Its mode identifies a marked path or an axis derived from a mapped outline where a fixed transport way is unavailable. `way_parts` preserves individual OSM segments and mapped deck outlines. `os_alignment` returns independent survey linework and cross-track discrepancy.
- `width_m` reflects a tagged structure width, measured cross-sections of the OSM footprint or a class estimate. Individual axes keep separate width evidence, including lane and track counts. `design_source` distinguishes object tags, names and reviewed engineering descriptions.
- `mapped_supports` gives the position and geometry of mapped piers, towers and abutments. `documentary_stations` gives separately labelled pylon placement cues registered from published spans onto the mapped axis, with uncertainty in metres. `support_observations` adds available surface readings and labels elevated returns as candidate features.
- `ground_m` uses the highest-resolution local DTM or OS Terrain 50. `raw_surface_m` and `raw_surface_high_m` preserve observed raster heights. `deck_m` is a filtered deck sample, a short interpolation between evidence or an approach anchor. Each carries its own evidence label and confidence. Missing returns stay absent. Surface scans can record water, cable, traffic or the upper truss, and historic scans can predate a bridge.
- `documentary_deck_m` stores published deck levels projected along the OSM axis where that engineering information is available. Tay Road Bridge is one example. A transporter crossing keeps its structural axis and gantry information without reporting a fixed road deck.
- `priority` is 4 for major or reviewed structures, 3 for other notable long, named or documented crossings, and 2 for the less extensive selected river and transport crossings.

## Rebuild

Use the project Python environment with pyosmium, Pyogrio, NumPy, Shapely, Pyproj and Rasterio. The reader uses SQLite and Shapely.

```sh
python crossings_extract.py "$VECTOR" "$TOWNS/crossing-raw" --jobs 2
python crossings.py "$TOWNS/crossing-raw" "$VECTOR" "$TOWNS/crossings.sqlite3"

python crossing_profiles.py "$TOWNS/crossings.sqlite3" "$TOWNS/crossing-profiles.sqlite3" \
  --ea "$ATLAS_CACHE/elevation" "$PREVIOUS_CACHE/elevation" \
  --ceh "$ATLAS_CACHE/ceh" --wales "$ATLAS_CACHE/wales" --scotland "$ATLAS_CACHE/scotland" \
  --terrain50 "$VECTOR/terr50_gagg_gb.zip" --vector "$VECTOR"
python validate_crossings.py "$TOWNS/crossings.sqlite3" \
  --profiles "$TOWNS/crossing-profiles.sqlite3" --output "$TOWNS/crossing-coverage.json"
```

The database records the geometry SHA-256 and contributing terrain sources. Use `--priority 2` when profiles are also needed for the selected smaller crossings. `--only` accepts bridge IDs or exact names for local checks.

For the additional UKCEH pass, append the reviewed target towers to the existing 420-site request and save a concise landmark summary:

```sh
python crossing_targets.py "$TOWNS/missing.geojson" "$TOWNS/crossings.sqlite3" \
  "$TOWNS/crossing-profiles.sqlite3" "$ATLAS_CACHE/ceh" "$COUNTRIES" \
  "$TOWNS/missing.geojson" "$TOWNS/crossing-landmarks.json"
```

This checks both original UKCEH tile directories and the material already in the local sparse files. The summary records which towers are requested, already covered or outside the available source. Use `--preserve-areas` to refresh the summary after processing new height data while retaining the published request.

## Source checks and attribution

See the [procedural scenery source notes](SCENERY_SOURCES.md) for scene credits and source records to retain with baked deck and support geometry.

The 1966 M48 Severn Bridge is suspension and the M4 Prince of Wales Bridge uses cable stays across its main span. Kessock Bridge is cable-stayed. The raw map tags disagree in these cases. `crossing_references.json` stores verified design and dimensional facts beside their sources. Approximate AOD ranges are controls for filtering terrain returns, with the published height frame preserved separately. [Historic England Severn designation](https://historicengland.org.uk/listing/the-list/list-entry/1119760?section=official-list-entry) · [National Highways M4 crossing](https://nationalhighways.co.uk/roads-and-travel/road-projects/south-west/m4-prince-of-wales-bridge-resurfacing/) · [Transport Scotland Kessock crossing](https://www.transport.gov.scot/projects/a9-kessock-bridge-resurfacing/) · [UNESCO Forth Bridge](https://whc.unesco.org/en/list/1485) · [Network Rail Royal Albert Bridge](https://www.networkrailmediacentre.co.uk/news/thousands-cross-royal-albert-bridge-to-mark-brunels-legacy)

Contains information © OpenStreetMap contributors via Geofabrik. The OpenStreetMap-derived database is available under ODbL 1.0. Source identifiers and map tags are retained. Contains OS data © Crown copyright and database right 2026. Includes public sector information licensed under the Open Government Licence v3.0. The profile database records terrain source and collection metadata. [OpenStreetMap attribution](https://www.openstreetmap.org/copyright) · [Geofabrik](https://download.geofabrik.de/europe/united-kingdom.html) · [ODbL](https://opendatacommons.org/licenses/odbl/1-0/) · [Open Government Licence](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/)
