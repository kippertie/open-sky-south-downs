# Atlas maritime evidence

The database contains mapped maritime infrastructure and a separate set of illustrative small-craft positions. It uses the 49 cached regional OpenStreetMap extracts and local OS OpenMap Local water and foreshore polygons. It carries geometric context for scenery assembly.

| Cache file in `cache/monuments/maritime` | Contents |
| --- | --- |
| `maritime.sqlite3` | Indexed observed features, candidate hull footprints and source records |
| `maritime.audit.json` | Input snapshots, class counts, placement methods, coverage flags and checksum |
| `maritime.validation.json` | Full geometry and water checks and regional spot checks |
| `raw/*.sqlite3` | Structured regional extractions used to reproduce the national index |

## Reader

```python
from contextlib import closing
from atlas.monuments import maritime

solent = (431000, 86500, 465700, 111300)
with closing(maritime.connect()) as db:
    structures = list(maritime.features(db, solent, kinds=("pier", "jetty", "pontoon")))
    craft = list(maritime.candidates(db, solent, minimum_priority=2))
    if craft:
        anchor = maritime.get_feature(db, craft[0]["feature_id"])
        water_source = maritime.source(db, craft[0]["water_source_id"])
```

All bounds and positions use British National Grid, EPSG:27700. The reader returns dictionaries whose `geometry` entries are uncut Shapely geometries. The indexed window order is west, south, east, north. The `feature` and `candidate` tables also expose little-endian WKB directly.

| Table | Spatial fields | Evidence fields |
| --- | --- | --- |
| `feature` | `geometry`, `geometry_role`, `easting`, `northing`, `axis_rad`, `geometry_length_m`, `geometry_width_m` | `uid`, `kind`, `status`, `source_id`, `mapped_length_m`, `mapped_width_m`, `vessel_limit_m`, `mooring_class`, `craft_class`, `surface`, `material`, `floating`, `water_kind`, `wet_fraction`, `foreshore_fraction`, `near_water_m`, `context_id`, `alias_of`, `legacy_scene`, `priority` |
| `candidate` | `geometry`, `easting`, `northing`, `heading_rad`, `length_m`, `beam_m` | `uid`, `feature_id`, `context_id`, `water_source_id`, `method`, `craft_class`, `mooring_class`, `heading_evidence`, `water_kind`, `water_clearance_m`, `foreshore_clearance_m`, `confidence`, `priority` |

Angles increase counterclockwise from BNG grid east. A feature’s `axis_rad` is bidirectional. It comes from the local tangent of a mapped line or the main axis of an elongated outline. The directed `heading_rad` is a model pose. The heading field carries its evidence, which can be a mapped axis or an illustrative orientation. The candidate dimensions and hull polygon are design envelopes for generic small craft. Set model elevations from the simulator’s water surface. The source feature and context can be resolved separately with their integer foreign keys or observed OSM UIDs.

## What the data supports

- The observed feature classes include marina, harbour, dock basin, mooring area, mooring, berth, mooring fitting, pontoon, jetty, pier, slipway, quay, breakwater and waterway guard. Relevant mapped lake outlines support inland moorings. Structure dimensions remain distinct from mapped vessel limits.
- Mapped berths, swing moorings and marina structures supply the anchors for the small-craft candidates. The build uses few illustrative positions within an independently mapped mooring area. Generic candidate craft express the observed small-craft context, with more specific vessel classes when supported by a mapped tag.
- The full hull and clearance fit within one mapped OS water class. Foreshore is subtracted from the wet mask. Known physical structures, guarded fairways and slipways, and the legacy waterfront models constrain the placement. The water class identifies its mapping evidence. It provides no surveyed water level or depth.
- Priority uses the Atlas coverage and an aggregate scenery-interest score, with emphasis on southern England, Wales and the Solent. Higher rank changes scenery selection priority. It does not relax water checks.
- The Amberley craft and piers and the Lewes quay stretches in `sky/src/Quays.hpp` are guarded. Nearby mapped structures carry a `legacy_scene` flag so geometry can be deduplicated in a subsequent scenery pass.
- Source tags are screened before packing. The index retains anonymous location and structure attributes. Illustrative candidates represent possible static scenery occupancy.

## Regenerate

Run from `work/atlas` with the Atlas Python environment.

```sh
export PYTHONDONTWRITEBYTECODE=1 OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
../env/bin/python -m atlas.monuments.maritime.build --jobs 2
../env/bin/python -m atlas.monuments.maritime.validate
```

Use `--merge-only` after the matching regional extracts are available if only the catalogue assembly or placement logic changed. Use `--region <stem>` during a regional trial to write a separate trial index. The compiler verifies both R-trees and SQLite foreign keys before publishing.

## Attribution

- © OpenStreetMap contributors. The locally cached regional extracts are supplied by Geofabrik and carry the [Open Database Licence 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [OSM copyright and attribution](https://www.openstreetmap.org/copyright)
- Contains OS data © Crown copyright and database right 2026. The local `TidalWater`, `Foreshore` and `SurfaceWater_Area` layers come from [OS OpenMap Local](https://osdatahub.os.uk/downloads/open/OpenMapLocal) under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).
