# Optional recreational marina occupancy

The supplementary catalogue adds visually occupied berths to mapped recreational marina areas. It uses the same OSM geometry, OpenMap Local water and foreshore evidence, protected waterfront structures and hull dimensions as the operational maritime catalogue. Vessel positions are illustrative geometry with no vessel identities or occupancy observations.

## Use alongside the operational layer

From the Atlas Python package:

```python
from contextlib import closing
from atlas.monuments.maritime import candidates, connect
from atlas.monuments.maritime.dense import extras

bounds = (431_000, 91_600, 437_000, 96_600)
with closing(connect()) as db:
    boats = list(candidates(db, bounds))
boats.extend(extras(bounds))
```

`extras()` returns an iterable with the existing candidate fields, Shapely hull geometry and `heading_rad` anticlockwise from BNG east. Every supplementary ID is above the maximum operational ID, and supplementary UIDs have a `/dense/` suffix family. Accept the layer by calling `extras()` alongside the normal catalogue. Omit that call to use the current operational positions. Pass `minimum_priority=` or a BNG bounding rectangle to limit supplementary reads. `path=` and `base_path=` select a different paired snapshot. The reader checks the operational database SHA-256 before resolving referenced features and water sources.

The programme has three placement methods:

| Method | Geometry used |
| --- | --- |
| `between mapped marina fingers` | A clear, oriented bay between opposing short mapped dock faces or centre lines, with a single mapped open end. |
| `along mapped berth finger` | The side of a short dock member that attaches to a transverse walkway in a repeated, similarly aligned row. |
| `along mapped marina structure` | A water-facing edge of a mapped dock or a usable side of a mapped pontoon centre line, with space for a shared fairway. |

The slot sizes come from the mapped structure or gap, the source's vessel limit when present, and a deterministic range of small sailing and motor craft dimensions. The geometry preserves the measured berth axis and allows bow-in and stern-in variants. The occupancy targets are 76% of distinct qualified finger slots and 68% of qualified alongside slots, including existing bookings identified in those slots. Allocation can finish below the target where working room conflicts between neighbouring hulls or access lanes. These figures describe modelled slots, which depend on the quality and granularity of the existing mapping. The cap is 22,000 supplementary craft, with a 950-per-marina limit. Solent areas with mapped docking fabric are considered first, then sites with greater mapped dock length.

## Checks and access lanes

Placements require mapped area marinas with a usable dock attachment. The planner reuses operational structure, ferry-way, navigational and legacy-scene guards. A hull's 0.82 m buffered booking stays clear of them, of every operational hull or swing envelope, and of other supplementary bookings. OpenMap screening requires continuous supported water beneath the entire hull with a 0.86 m boundary margin. The original drying-foreshore inset is applied as part of the same water model.

Each supplementary hull has a geometric reserve connecting its berth to a turning area and a shared fairway arm in the same continuously wet water class. The reserve is checked against fixed guards and all other vessels. Reserves may share navigable water. Where an existing operational boat has a reliably traceable wet exit, that approach is protected too. The supplement contains the reserve geometries for independent validation while the public reader returns the ordinary candidate fields. Final simulator immersion, water levels and mesh clearance use the project's separate terrain measurements.

Recognition of repeated fingers requires mapped support. Long, sparsely detailed marinas therefore use their confirmed long dock runs. Where narrow measured gaps cannot retain the existing structural and hull clearances, their slots remain unfilled. Recreational point markers alone are insufficient for the dense layer.

## Validated national build

The supplement contains 10,404 extra boats across 241 mapped area marinas. Of these, 424 sit in measured gaps between paired fingers, 574 sit alongside identified berth fingers and 9,406 sit alongside mapped dock runs. The 23 marinas with at least 12 qualified finger slots reach 69–79% illustrative occupancy including existing bookings. The validator independently checked all hulls and access reserves, plus 2,146 chart-supported operational exits. The smallest recorded water-boundary and drying-foreshore clearances for the added hulls are 0.875 m and 2.541 m respectively.

| Region | Existing candidates | Extra boats | Extra along or between mapped fingers |
| --- | ---: | ---: | ---: |
| Lymington | 52 | 243 | 0 |
| Cowes and the Medina | 38 | 197 | 65 |
| Portsmouth and Gosport | 45 | 605 | 2 |
| Weymouth and Portland | 76 | 305 | 6 |
| Chichester Harbour | 54 | 389 | 317 |
| Hamble estuary | 103 | 448 | 1 |
| Cardiff Bay | 83 | 167 | 68 |

Portland's detailed berth field illustrates the constraint. At site `w179484758`, six of eight qualified finger slots were filled. Most other nominal single-finger hull proposals intersected the inherited protected dock envelopes. The site's measured longer docks supported another 123 alongside positions.

[Build audit](../../../cache/monuments/maritime/maritime.dense.audit.json) · [Independent validation](../../../cache/monuments/maritime/maritime.dense.validation.json)

## Build and independently verify

The existing operational index, OpenMap water polygons and measurement products are read-only inputs. The build publishes only the separate supplementary SQLite file and its audit.

```sh
cd work/atlas
cache='/Volumes/Scenery/Atlas/cache'
area="$cache/monuments/maritime"
export TMPDIR="$area"
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
nice -n 12 ../env/bin/python -m atlas.monuments.maritime.dense \
  --base "$area/maritime.sqlite3" --vector "$cache/vector" \
  --out "$area/maritime.dense.sqlite3"
nice -n 12 ../env/bin/python -m atlas.monuments.maritime.dense_validate \
  --base "$area/maritime.sqlite3" --vector "$cache/vector" \
  --index "$area/maritime.dense.sqlite3"
```

The build audit reports source method totals, counts by marina, scored slots, reservation counts and named regions. The independent validator checks every hull and reserved access path, reconstructs the outline from the reported coordinates, heading and dimensions, checks strict identity and geometric separation from all operational candidates, tests each protected structure and OpenMap water constraint, and verifies the R-tree query against the full supplement. Both tests use the exact operational source snapshot captured in the database metadata.

© OpenStreetMap contributors, ODbL 1.0. Contains OS data © Crown copyright and database right 2026, Open Government Licence v3.0. Retain the existing maritime-layer attribution. [OpenStreetMap copyright](https://www.openstreetmap.org/copyright) · [OS OpenMap Local](https://osdatahub.os.uk/downloads/open/OpenMapLocal)
