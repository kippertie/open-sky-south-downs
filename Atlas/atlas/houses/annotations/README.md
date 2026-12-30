# Mapped building colours and rooftop solar

`cache/roofs/annotations/annotations.sqlite3` is a British National Grid catalogue of explicit OpenStreetMap building colours and rooftop solar evidence from the 49 cached Geofabrik extracts. Geometry uses EPSG:27700, with vertices rounded to 0.1 m. This is a record of the mapping in those snapshots, with differing coverage and survey dates.

## Read a local rectangle

From `work/atlas`, with the existing Atlas Python environment:

```python
from atlas.houses.annotations import coverage, provenance, read

e, n = 469_000, 141_000
bounds = (e - 6_000, n - 6_000, e + 6_000, n + 6_000)
homes = read(*bounds, scopes=("home",))
solar_in_all_scopes = read(*bounds, scopes=None, kinds=("solar",))
region_counts = coverage()
source_notes = provenance()
```

The default rectangle reader includes `home` and `residential_context`. The latter describes a building footprint of plausible dwelling size in mapped residential land use with no stronger evidence of another use. The other scopes are `civic_commercial`, `airport_industrial`, `auxiliary` and `unclassified`. Known city and Atlas landmark footprints are identified by OSM object ID. Residential buildings in cities can still belong to the home scope. The reader returns whole Shapely geometries that intersect the requested rectangle, plus source IDs, centroid, scope, evidence and dimensions where supported. It uses the read-only SQLite R-tree and opens an independent connection per query. Every query function accepts `path=` for a different database.

Coverage groups observations by source extract, type, scope, geometry role and evidence. The 47 English extract labels, Wales and Scotland are source partitions. Administrative boundaries and regional extract footprints can differ. Where an object is present in two extracts, the compiler keeps the newest version, then the richer geometry for an equal version, then the first source in alphabetical order. Host counts are distinct within a reported group. Several observations can refer to the same host, and a marker and outline can coexist on one physical installation.

## Coverage in the current build

The 27 December 2026, 21:21:36 UTC snapshot produced 147,382 colour observations, including 82,850 explicitly typed dwelling objects and 12,074 observations in residential context. There are 563,173 rooftop solar observations, including 532,135 with explicit rooftop or presence tags and 31,038 from unique roof fits. The housing scopes contain 333,745 solar observations, including 38,380 mapped array outlines. All 419,678 linked host building IDs were checked against the source extracts.

| 12 km square | Explicit dwelling ways in the existing roof index | Ways with a consistent mapped roof or wall colour | Ways with associated solar evidence | Housing-scope array outlines |
| --- | ---: | ---: | ---: | ---: |
| Lasham and Alton | 4,654 | 228 | 198 | 0 |
| Challock and the North Downs | 1,864 | 0 | 56 | 2 |
| Corfe and Purbeck | 1,400 | 0 | 54 | 12 |
| Central London | 95,149 | 5,286 | 444 | 653 |
| Cardiff | 36,142 | 158 | 904 | 126 |
| West Wales coastal plain | 1,132 | 0 | 72 | 3 |
| Edinburgh | 92,655 | 94 | 1,850 | 2,214 |
| Inverness | 21,328 | 41 | 113 | 0 |

The colour query around Alton returns, for example, OSM way `w330636828` at BNG 471838.9, 139454.2 with a declared white wall colour and plaster material. Purbeck solar way `w1060884615` at 397471.7, 77342.2 has a 4.46 × 1.43 m plan outline with a 9.04° axis from BNG east. The audit records the rectangle bounds, examples, geometry checks and full extract breakdown. [Build audit](../../../cache/roofs/annotations/audit.json)

## Colour observations

| Field | Interpretation |
| --- | --- |
| `role` | `building` is a mapped footprint, `building_part` is a mapped part, and `building_marker` is a point. |
| `annotations["colours"]` | Colour keys are `wall`, `roof` and `general`. Unqualified colour tags go in `general`. |
| Surface status | `single` has one consistent declared colour, `multiple` has a declared list, `conflicting` has incompatible tag values, and `partial` combines interpretable and unknown values. |
| Option format | `hex` and `rgb` preserve numerical colours. `palette` gives the standard CSS example of a mapped colour name. `descriptive` and `ral` retain mapped labels or codes. |
| Materials | `materials` records explicit wall or roof terms on the observed object, such as `flint`, `half_timbered`, `red_brick` or `slate`. `host_materials` records corresponding tags on a spatially associated host, which can describe a different surface from the observation. |

Prefer the exact OSM way or relation when reconciling a coloured footprint with a rendered building. A building part can inform only its own geometry. Use single, surface-specific colours first. Render from a named colour with an appropriate material response for the setting, since named colours encode a qualitative appearance. Retain default treatment for unannotated buildings and for unresolved colour conflicts. Colour annotations are too unevenly distributed to calibrate a village, county or national palette from frequency alone.

## Solar observations

| Role | Evidence and dimensional support |
| --- | --- |
| `array_outline` | A mapped solar-generator polygon that is explicitly rooftop or fits one mapped roof. Area is planimetric. Length and width are the axes of the minimum bounding rectangle for a single polygon. |
| `array_marker` | A mapped solar point explicitly tagged rooftop or inside one mapped roof. A point specifies position. |
| `roof_presence` | An explicit building-level solar annotation, a building tagged as a rooftop generator, or an explicitly rooftop solar facility outline. Its geometry belongs to the mapped building or facility rather than individual panels. |

`mapped_rooftop` and `mapped_building_presence` are explicit OSM evidence. `roof_geometry_match` is an inferred mounting class based on one existing OSM roof outline. An unqualified point must lie at least 0.25 m inside the host outline. An unqualified generator polygon must lie at least 94% inside one host, be smaller than its host, and have neither explicit non-roof location nor mapped power-site context. A roof or mount ambiguity prevents geometric assignment. Explicitly rooftop-tagged observations without a roof match are available in the full catalogue. Known ground, floating, facade and other non-roof installations are excluded.

The `host_uid` is the mapped building used for a spatial fit or the source building itself, and `roof_cover` records the polygon overlap for a fitted outline or 1.0 for an interior point. `axis_deg` is measured anticlockwise from BNG east modulo 180 degrees, when the single polygon's length-to-width ratio is at least 1.18. Multipart polygons retain their area without overall dimensions. Only array outlines support rendering an array of measured size. A simulator may use a point or a whole-roof observation as a style cue while supplying any extent from its own separate model. The source tags provide no reliable panel count, azimuth facing, tilts, ridge height or output. The `solar_technology` label is included when explicit.

When a marker and an outline overlap on the same roof, prefer the outline for measured geometry. Validate exact footprint compatibility with the rendering model before applying a shape, and keep unresolved or inferred rooftop evidence distinguishable in diagnostics.

## Rebuild and verify

The existing roof-outline, land-use and monument catalogue caches are read-only build inputs. The extractor reads only the existing regional PBFs. Use the requested backup cache for output, logs and temporary staging.

```sh
cd work/atlas
cache='/Volumes/Scenery/Atlas/cache'
out="$cache/roofs/annotations"
mkdir -p "$out"
export TMPDIR="$out"
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
nice -n 12 ../env/bin/python -m atlas.houses.annotations.extract --cache "$cache" --out "$out" --jobs 2
nice -n 12 ../env/bin/python -m atlas.houses.annotations.compile --cache "$cache" --out "$out" --jobs 2
nice -n 12 ../env/bin/python -m atlas.houses.annotations.validate "$out/annotations.sqlite3" --audit "$out/audit.json"
```

Extraction reuses regional shards when the source and extractor fingerprint match. Compilation deduplicates the shards, checks matched host use and material tags against the same PBFs, and publishes the index atomically. The audit validates every observation's geometry and schema, integrity-checks the SQLite and R-tree indices, and records representative reads in England, Wales and Scotland.

## Provenance

© OpenStreetMap contributors. The OSM-derived database is under the Open Database License 1.0. The PBFs are Geofabrik regional extracts. Retain OpenStreetMap attribution in derived scenery and the corresponding ODbL notice with redistributed data. The catalogue stores snapshot timestamps and extractor fingerprints by region. It contains physical annotation fields, coordinates and OSM identifiers. Names, addresses, postcodes, descriptions, ownership and personal tags are excluded. [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright) · [Geofabrik downloads](https://download.geofabrik.de/)
