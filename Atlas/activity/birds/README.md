# Regional British birds

The current 39-species distribution, gallery and deployment steps are documented in the [expanded layer guide](expanded/README.md). The instructions below reproduce the original twelve-species baseline used to assemble and verify that distribution.

Open Sky Atlas uses synthetic regional bird populations to vary the landscape beyond the South Downs home sites. Twelve species cover woodland edges, open farms, upland shoulders, coast and inland wetlands. Herring gulls and oystercatchers use shore environments, northern gannets favour the offshore belt, and pink-footed and Brent geese form winter skeins. Swallows prefer summer farmland. Starlings gather more strongly on colder evenings. Resident red kites, buzzards, ravens, kestrels and woodpigeons have distinct habitat weights, scales and movement.

## Sources

Use [Bird-data-notice.txt](Bird-data-notice.txt) beside `Activity/BirdsHabitat.bin` when packaging. The notice identifies source publishers, licences and changes to the data. The occurrence query verifies each dataset's original licence and accepts only records labelled CC0 or CC BY 4.0. The broad regional and monthly totals were queried through GBIF on 29 December 2026 for the inclusive years 2010–2025. The [GBIF data user agreement](https://www.gbif.org/terms/data-user) and [GBIF licence guidance](https://www.gbif.org/terms) describe the publisher-specific terms.

| Source | Licence |
| --- | --- |
| Royal Society for the Protection of Birds, [Annual Reserve Avian Monitoring](https://doi.org/10.15468/ssn1l9) | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Woodland Trust, [Dartmoor Bird Records 2018–2025](https://doi.org/10.15468/v88f8x) | CC0 1.0 |
| [National Trust Species Records](https://doi.org/10.15468/opc6g1) | CC0 1.0 |
| Flanders Marine Institute, [European Seabirds At Sea](https://doi.org/10.14284/601) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| [National Trust for Scotland Species Records](https://doi.org/10.15468/a5y1cz) | CC BY 4.0 |
| Scottish Wildlife Trust, [Verified commissioned and staff survey records](https://doi.org/10.15468/a6snhl) | CC BY 4.0 |

The bake reads already-installed [OS OpenMap – Local and OS Terrain 50](https://www.ordnancesurvey.co.uk/products/open-data) classifications and heights. Contains OS data © Crown copyright and database right 2026, under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/). The model uses published ecological facts to shape its original seasonal windows, habitats and silhouettes. For example, red kites have a forked tail and pale inner hands, while pink-footed geese are autumn and winter visitors whose flocks commute between feeding grounds and roosts. [BTO red kite account](https://www.bto.org/learn/about-birds/birdfacts/red-kite), [RSPB pink-footed goose account](https://www.rspb.org.uk/birds-and-wildlife/pink-footed-goose), [RSPB starling account](https://www.rspb.org.uk/birds-and-wildlife/starling/), [NatureScot gull annual cycles](https://www.nature.scot/doc/guidance-gull-identification-and-annual-cycle-guide), [BTO upland identification guide](https://www.bto.org/sites/default/files/u40/printer_friendly_upland_bird_ID_guide.pdf).

## Ecology and playback

The query requests only `limit=0` occurrence totals. The build uses 12 regional windows roughly two degrees high, plus national monthly facets. It draws regional priors from 18,951 aggregate source records, shrinks their effect toward a national baseline and limits the influence of uneven survey effort. The source totals reflect different kinds of monitoring, including reserve-wide annual figures and shipboard observations. They support relative range and seasonal decisions. The habitat scale, individual birds, flock sizes, positions and clock slots are procedural.

The habitat bake samples the installed maps every 400 m without copying the full rasters. It estimates woodland edge, open fields, terrain relief, shore proximity, sea exposure and nearby wetlands. It places original flight origins in those habitats with per-species density and spacing. The 3,956,064-byte database contains 141,282 synthetic anchors in 2,263 British National Grid blocks. All coordinates in the database describe synthetic air activity. The source query retains no bird sightings, source coordinates, nests, observers or individual tracks.

Movement uses smooth analytic positions and velocities, so a time seek reproduces the same opening pose, orientation and flock. Wing models articulate through shoulder and wrist, flaps vary in cadence, and birds alternate flapping and gliding. Small silhouettes remain physically scaled. Geese stagger into loose V formations or skeins. Starlings bank together with small phase offsets. Kestrels sometimes hold over a field into the wind. The national layer leaves the existing core raptors, ravens and gulls to the incumbent flight system. Observer playback renders synthetic counterparts in that footprint when the flight-state birds are absent.

An optional early scene sample reads the simulator's resolved upward air on the owner thread and gives the scenery worker a value-only snapshot. Some raptors use these columns and gain height through multiple banked turns. Each cue follows the bent column at its current altitude. The ordinary background birds remain independent of this snapshot.

## Bake and verify

From the workspace root, set `BASE_RESOURCES` to the installed Atlas Resources folder. The source collection needs internet access and Python 3.12. The bake additionally needs NumPy, SciPy and pyproj. Run the verification with the desktop build's C++17 compiler. The running Atlas uses the baked database offline.

```sh
PYTHONDONTWRITEBYTECODE=1 work/env/bin/python work/moving/atlas/activity/birds/observations.py work/moving/check/birds/gbif.json
mkdir -p work/moving/check/birds/Activity
PYTHONDONTWRITEBYTECODE=1 work/env/bin/python work/moving/atlas/activity/birds/bake.py "$BASE_RESOURCES" work/moving/check/birds/gbif.json work/moving/check/birds/Activity/BirdsHabitat.bin work/moving/check/birds/coverage.json work/moving/check/birds/map.json
clang++ -std=c++17 -O2 -Iwork/moving/atlas/sky/src work/moving/atlas/activity/birds/verify.cpp work/moving/atlas/sky/src/Land.cpp work/moving/atlas/sky/src/Weather.cpp -o work/moving/check/birds/verify
work/moving/check/birds/verify work/moving/check/birds "$BASE_RESOURCES"
```

`coverage.json` reports habitat and species support. `map.json` gives 12 km BNG blocks referenced to their southwest coordinates. Rows are `[easting km, northing km, June midday group estimate × 100, January midday group estimate × 100, species bit mask]`. Group estimates describe the layer's synthetic activity before visibility or the South Downs overlap rule. A mask bit indexes the accompanying `species` array. Of the 2,263 blocks, 257 have a June midday estimate below two groups. Open ocean outside the coastal activity belt is empty. The local, terrain-separated models fade by viewing range and are intentionally more occasional than the existing close South Downs birds.

The verifier follows the incumbent fixed-step flocks for 20 minutes in each of three wind and lift conditions. In the measured sample, the incumbent birds ventured up to 434 m beyond their South Downs strip. The nearest same-species regional group was 4.67 km away across 183,351 comparisons. Distinct regional species continued to appear in the live core. The observer cameras show the standalone seekable population there. Additional checks cover the night pause, summer swallows, winter geese, wingspan, flap articulation, terrain clearance and an airborne cue circling in a resolved thermal.

## Camera passes

The following points use simulator metres and fixed cameras. In observe mode, set seed 17 and `epoch=0`. The ordinary passes use 6.5 m/s wind from 0.42 radians (24.1°). `t` is seconds relative to 12:00 UTC. `tanH` is the camera's horizontal half-angle tangent. The table gives the start of each pass, suitable for advancing a few seconds or following the moving birds. For closer views, pass `work/moving/check/birds/detail.list` as the verifier's optional fourth argument. It writes ActivityViews rows for six lead-bird profiles at 8.5–11.8 m, a separate goose skein and a close view of an actual lift cue.

| Pass | Ordinal day | t | tanH | Eye (x, y, z) | Aim (x, y, z) |
| --- | ---: | ---: | ---: | --- | --- |
| Chiltern red kite | 171 | 550 | .220 | −26835.920, 86341.554, 331.373 | −26748.550, 86307.577, 313.373 |
| Eryri ravens | 160 | 3608 | .220 | −240664.639, 246559.402, 780.085 | −240734.660, 246497.072, 762.085 |
| North Sea gannets | 164 | 7243 | .220 | 21269.873, 365685.277, 62.564 | 21303.063, 365597.605, 44.564 |
| Norfolk winter pinkfeet | 24 | −9746 | .310 | 64176.349, 220738.863, 134.167 | 64198.323, 220898.058, 90.167 |
| South Downs observer buzzard | 173 | 3611 | .220 | 11357.038, 4423.550, 237.503 | 11446.690, 4396.152, 219.503 |
| Somerset winter starlings | 31 | 16311 | .310 | −159897.942, 32932.233, 74.936 | −159851.003, 33085.930, 30.936 |

## File schema

The little-endian header is `8s4I` with ASCII `OSABRD01`, anchor count, record width of 28, species count of 12, and month count of 12. It is followed by 144 unsigned seasonal bytes, January first for each species, then `5fI4B` repeated for each anchor. Float fields are simulation east, north, ground height in metres, initial grid heading clockwise from north in radians, and suitability probability. The `uint32` is a synthetic seed. The first byte is the species index from the dashboard. The second is the habitat mask (`1` coast, `2` wetland, `4` upland, `8` woodland, `16` sea). The last two bytes are reserved zeroes.
