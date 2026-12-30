# Civil departure and rural traffic study

The candidate adds 60 departure directions at 32 airports and 284 light-aircraft streams centred in 60 British National Grid cells. The eight-day Atlas database supplies the existing traffic. The study reads a separate six-day sample and ships an optional data file tied to the exact baseline database. The existing application, approaches and assets were left in place.

All times are UTC. The six additional archives were streamed in pairs, verified against their original publisher checksums and discarded as they were read.

| Season | Study dates | Common light samples | Mean light airborne, 09–15 | Mean turboprop airborne, 09–15 | Mean jet airborne, 09–15 |
| --- | --- | ---: | ---: | ---: | ---: |
| Winter | Wed 21 and Sat 24 Jan 2026 | 27,093 | 22.29 | 9.51 | 180.19 |
| Spring | Wed 13 May 2026 | 8,806 | 12.98 | 13.63 | 239.11 |
| Summer | Wed 16 and Sat 19 Jul 2025 | 56,104 | 41.71 | 14.49 | 245.16 |
| Autumn | Sun 12 Oct 2025 | 13,865 | 21.63 | 14.15 | 238.14 |

The archives total 19,176,983,552 bytes. The study accepted 1,899,845 classified airborne position samples in the simulator's British and surrounding-water footprint. Winter light reports varied from 2,418 on the Wednesday to 24,675 on the Saturday. The two summer dates varied from 45,206 to 10,898. Weather, receiver coverage and day selection can explain large differences. These seasonal profiles use the observed spread and shrunken estimates. Spring and autumn each have one additional date. The calendar interpolation keeps playback continuous and reduces dependence on any single day's counts.

## Runway evidence

The sampler detects passes through public threshold gates from a series of reports. An outbound observation must move along the runway axis, gain height and start in a low gate near the runway. An inbound observation must descend and continue toward the threshold. Multiple qualifying gates for one airport traversal are reduced to the strongest one for that movement. Short circuits, early turns and areas with weak coverage can escape detection. The pass detector tends to capture Heathrow's arrivals more completely than its departures for that reason. The calibrated output preserves departures at 24 of the 27 existing approach airports. Inverness and Newquay had insufficient outbound detections. Northolt is excluded from the supplement.

Five additional airports support transport departures. They are Humberside, Isle of Man, Teesside, Prestwick and Norwich. Repeated light departures support separate generic aircraft at Gloucestershire, Blackpool and Oxford. Light takeoffs need three sampled dates, at least 19 detections on the virtual runway heading, with repeat aircraft support on two dates. The simulator uses a conservative airborne climb beyond the published runway, with plausible generic acceleration, climb and a gradually fanning path. Wind controls reciprocal runway operation. It leaves the takeoff roll to other scenery activity.

| Airport | Detected departures/day | Detected approaches/day | Official 2025 approximate movements/direction/day |
| --- | ---: | ---: | ---: |
| Heathrow | 510 | 626 | 655 |
| Gatwick | 331 | 334 | 355 |
| Manchester | 251 | 253 | 267 |
| Stansted | 247 | 253 | 258 |
| Edinburgh | 151 | 156 | 164 |
| Birmingham | 117 | 114 | 127 |
| Bristol | 94 | 92 | 99 |
| Liverpool | 49 | 51 | 52 |

The official column divides the rounded annual sum of takeoffs and landings at each airport by 730, giving a typical per-direction scale. The official table excludes air-taxi operations and Channel Islands and Isle of Man airports. Business aviation and small-airfield movements therefore differ by definition. The six study dates span the quieter January season. For example, the Gatwick strict-gate estimate was 209 departures per day in January and 409 in July. Official counts check scale and ordering and do not supply schedule rates. [DfT AVI0102b/c](https://www.gov.uk/government/statistical-data-sets/aviation-statistics-data-tables-avi), [DfT definitions](https://www.gov.uk/government/publications/aviation-statistics-notes-and-definitions/aviation-statistics-notes-and-definitions).

Much GA activity is missing at low levels. Shoreham's reporting airport recorded 33,610 movements in 2025, including 22,771 aero club and 9,036 private movements, versus 240 in the air transport column. The established trainer routes are better suited to busy practice circuits. The study omits new light departure models around those airfields and quiets the national addition around the primary South Downs area. [CAA 2025 Aircraft Movements table 3.1](https://www.caa.co.uk/Documents/Download/24007/87fb7670-4e10-4aeb-942d-509238aa25a1/17536).

## Low civilian aircraft

The sampler uses explicit common light civil fixed-wing type groups. Private or sensitive flags, military and special-interest flags, gliders, helicopters and unclassified light traffic are excluded. Reports are reduced to anonymous cell, bearing, altitude and time-band aggregates before storage. A 45-second sample interval weights aircraft by time airborne. The model groups 180–2,450 m above the local terrain in broad altitude shelves, with a coast-to-rural distinction emerging from the actual evidence. Geometric height uses a coarse geoid allowance and pressure altitude is a fallback. Lower visual and transmitter coverage makes the lowest categories indicative.

Sparse neighbouring bearings can pool into coarser 24 or 48 km cohorts. Three dates, at least 42 observations and repeat independent aircraft support must be present before an aggregate becomes a candidate. The serialized positions and headings are quantized statistical parameters. Original synthetic light occupancy in each cell is budgeted first. The additional rate uses approximately three quarters of the remaining supported occupancy. The terrain and gliding-site protections can reduce the visible supplement further.

| 20 km summer benchmark | Observed low jets | Atlas plus study low jets | Observed light | Atlas plus study light | Existing sim local powered | Existing sim gliders |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Central London | 5.24 | 5.60 | 0.05 | 0.43 | 0.00 | 0.00 |
| Manchester | 2.37 | 2.55 | 0.60 | 0.27 | 0.00 | 0.00 |
| Lasham | 0.25 | 0.29 | 0.82 | 0.61 | 0.72 | 5.81 |
| South Downs | 0.06 | 0.05 | 0.31 | 0.16 | 1.18 | 9.03 |
| Somerset | 0.13 | 0.22 | 0.11 | 0.13 | 0.00 | 1.92 |
| Eryri | 0.00 | 0.00 | 0.07 | 0.00 | 0.00 | 0.00 |
| Cairngorms | 0.00 | 0.00 | <0.01 | 0.00 | 0.00 | 0.00 |

The table shows mean simultaneous aircraft from 09:00 to 15:00. Low jets are below 2,200 m MSL. Light and local powered traffic are measured from 180 to 2,450 m above terrain. The simulator figures use Typical traffic with 7 m/s westerly wind, day 195 and seed 17. At each three-minute sample the installed local subsystem starts from its seek pose, since the comparison represents previews across the day. Those subsystem counts are illustrative of a fair-day setting. The national light layer is additive to the local and glider columns. The underlying receiver sample misses gliders and many low club movements. Quiet Welsh and Scottish areas show low support. Glider traffic can still appear when appropriate soaring conditions and club routes activate it.

## Reproduction and integration

From the workspace root set `RESOURCES` to the installed Resources directory, `AIR` to `work/moving/check/air`, and `TOOLS` to `work/moving/atlas/activity/air/study`. Use the existing checked OurAirports files in `$AIR`. Put the source [DfT ODS file](https://assets.publishing.service.gov.uk/media/6b2019e906c5a490a9c730a1/avi0102.ods) at `$AIR/study/avi0102.ods`. The six anonymous checkpoints saved alongside it can reproduce the bake without network access.

```sh
export PYTHONDONTWRITEBYTECODE=1
mkdir -p "$AIR/study/Activity"
# Run each listed day once when starting from empty study inputs. At most two simultaneous streams.
for DATE in 2026-01-21 2026-01-24 2025-07-16 2025-07-19 2025-10-12 2026-05-13; do
  work/env/bin/python "$TOOLS/collect.py" "$DATE" "$AIR/study" "$AIR" "$RESOURCES"
done
work/env/bin/python "$TOOLS/reference.py" "$AIR/study/avi0102.ods" "$AIR/study/dft-reference.json"
work/env/bin/python "$TOOLS/bake.py" "$AIR/study" "$AIR" "$RESOURCES" \
  work/moving/assets/Activity/AirFlows.bin "$AIR/study/Activity/AirStudy.bin"
```

The study proof and review files are under `work/moving/check/air/study/`. `coverage.json` contains source checksums, eight UTC bands in four seasons, and airport sample rates. Each airport seasonal pair is outbound followed by inbound. Nulls identify sparse or unreported movements. `focus.json` contains the observed 20 km benchmark. The separate rural `map.json` reports rows with southwest BNG coordinates in km, followed by winter through autumn observations and model contributions. Columns are mean simultaneous aircraft multiplied by 100 in eligible coarse cohorts at 09:00–15:00. The observation columns are shrunken coarse statistical support. The contribution columns are expected partial additions centred in each cell. A disappearing or empty cell indicates too little support for an addition.

The candidate header `$AIR/study/AirActivity.hpp` and its patch can be reviewed independently. Add `Activity/AirStudy.bin` and `Air-study-data-notice.txt` in Resources for optional activation. The header validates the exact baseline with its embedded checksum, then validates and appends the sidecar records. An unavailable or invalid supplement leaves base playback active. There are no shared shader changes. Takeoff models and the nav receiver work through existing camera and contact interfaces. The verifier checks exact base actor stability, east and west departures, seek continuity, speed, terrain, 3D geometry and receiver events. Its source is `verify.cpp`, with a full report in `runtime.log`.

| Film pass | Ordinal / wind from | Seconds from noon | Eye XYZ, metres | Aim XYZ, metres |
| --- | --- | ---: | --- | --- |
| Gatwick westbound | 195 / 270° | −25 | (22083.177, 32027.104, 185.665) | (22244.152, 31740.489, 218.665) |
| Gatwick eastbound | 195 / 90° | −25 | (27427.823, 32653.897, 185.665) | (27266.848, 32940.511, 218.665) |
| Somerset light | 195 / 270° | 6735 | (−158173.960, 26847.871, 1325.241) | (−158312.981, 26919.524, 1358.241) |

Use seed 17, 7 m/s wind, Typical traffic, zero epoch and `tanH=.24`.

## Binary format and source licensing

The 24-byte little-endian header `8s4I` consists of `OSASTD01`, record count, record width 176, base record count and unsigned FNV-1a checksum of the exact existing binary. Next come `9f32fII4B` records. The first nine fields follow the baseline format. Departure rise is a positive metre-per-metre gradient, and the climb starts at least 450 m beyond the runway end. The 32 floats are chronological three-hour UTC rates, winter, spring, summer, then autumn. Two unsigned integers are the synthetic flow seed and its optional matching base wind-selection group. The final bytes are aircraft class, mode, direction and zero. Modes 2 and 3 are departure and rural through flight respectively. Two records of a reciprocal runway share the same seed and select one direction. The baseline never uses these seed values.

The adsb.lol archive is available under ODbL 1.0. `AirStudy.bin` is the machine-readable derivative database under the same licence. Its displayed trajectories are synthetic. The bake derives existing terrain clearance from OS Terrain 50 under OGL v3. OurAirports reference locations are public-domain. See the [source notice](Air-study-data-notice.txt) for permissions and links.
