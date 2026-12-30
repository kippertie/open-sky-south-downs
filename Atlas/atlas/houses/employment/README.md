# Employment and institution evidence

This is an offline geographic index of mapped non-domestic premises that can
help explain unusually long linear roofs and terraces. It combines 49 cached
regional Geofabrik OSM extracts with OS OpenMap Local `FunctionalSite` and
`ImportantBuilding` layers. Existing extracted layers are read from
`cache/vector`; missing tile layers are read directly from corresponding local
`opmplc_essh_*.zip` archives through GDAL's ZIP reader. Nothing is extracted or
written into the shared vector collection. All indexed geometry is in
EPSG:27700 (British National Grid, metres).

## Use

From `work/atlas`:

```sh
export XC_CACHE='/Volumes/Scenery/Atlas/cache'
PATH=../env/bin:$PATH OPENBLAS_NUM_THREADS=1 \
  python -m atlas.houses.employment.extract --vector cache/vector --out "$XC_CACHE/roofs/employment/raw" --jobs 2
PATH=../env/bin:$PATH OPENBLAS_NUM_THREADS=1 \
  python -m atlas.houses.employment.build --raw "$XC_CACHE/roofs/employment/raw" --vector cache/vector --out "$XC_CACHE/roofs/employment/employment.sqlite3"
```

The raw OSM shards are restartable. They retain OSM object IDs only to resolve
the same object across overlapping regional extracts; the published index
contains no identifiers, names, addresses, contact details, or raw tags. Use
the `ATLAS_EMPLOYMENT_DB` environment variable to select a database outside
the default `cache/roofs/employment/employment.sqlite3` path.

```python
from atlas.houses.employment import read, report

hits = read(465106, 153526, 465306, 153726)
for hit in hits:
    print(hit["category"], hit["evidence"], hit["reason"], hit["geometry"])
print(report())
```

`read(west, south, east, north)` returns BNG Shapely geometries with these
fields: `category`, `evidence`, `reason`, and `geometry`. Optional keyword
filters `categories=` and `evidence=` accept one string or a sequence. Results
are rectangle-intersecting candidates, not a claim that every footprint is a
residence or that the mapped function occupies the whole geometry.

## Evidence classes

| Evidence | Meaning |
| --- | --- |
| `building_type` | OSM has an explicit office, industrial, warehouse, school, university, college, hospital, clinic, or public building type. |
| `explicit_site` | OSM explicitly maps a facility polygon or point such as a school, college, hospital, community centre, or civic building. A point has no inferred footprint. |
| `business_point` | OSM office, craft, or small health facility point. This may be a home business and is intentionally weak evidence. |
| `campus_site` | OSM university or broad institutional/education area. It can include student housing or mixed uses. |
| `os_functional_site` | OS typed education, hospital, hospice, or medical accommodation site. |
| `os_important_building` | OS typed education or health important-building geometry. |

The reason field distinguishes the allowlisted source tag family or broad
purpose (for example `office_business`, `office_building`,
`broad_institutional_area`, `education_site`, or `care_site`). Office and craft
business points use a finite list of common OSM values; unusual values may be
missed. OS `FunctionalSite` and `ImportantBuilding`
names and IDs are deliberately discarded. Existing landuse-area evidence is
not duplicated here; the index favours identifiable premises and mapped
institutional sites.

## Build report and checks

`python -m atlas.houses.employment.check` prints totals grouped by category,
evidence class, and reason; source and selected-evidence counts for each OS
tile and layer (including SU and SP); then evidence intersecting 200 m square windows
around BNG 465206,153626; 451960,206806; and 480347,239833. It prints only
non-identifying fields and geometry types.

The regional OSM PBFs are local cached extracts, © OpenStreetMap contributors,
ODbL 1.0. OS source layers are OS OpenMap Local, Contains OS data © Crown
copyright and database right 2026, under the Open Government Licence v3.0.

## Limitations

OS and OSM coverage and classification are incomplete and may be stale. A
school or hospital site can include housing, and broad campuses can include
student residences. `building=public` and office/craft business points do not
establish actual commercial occupancy. A mapped point is retained as a point;
the index does not manufacture a building outline or assign an entire site to
one roof. Some combined OS classifications are reduced to the first matching
allowlisted education or health class. This is a screening index, not a
property-use register or ground truth.
