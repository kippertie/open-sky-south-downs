# British air traffic

The Atlas air traffic layer models typical civilian flying from eight three-hour UTC bands of historical ADS-B and multilateration observations. It covers the simulator's Great Britain terrain and nearby waters, with light high-wing and low-wing aircraft, regional turboprops, jets, widebody jets, and runway-aligned approaches at busy fields. The North Atlantic, Irish Sea and Channel edges contribute the surrounding visual traffic. The simulator runs the layer from the bundled database with time, wind and camera settings alone.

## Data and attribution

> Contains information from the [adsb.lol historical archive](https://github.com/adsblol/globe_history_2025), available under the [Open Database License (ODbL) 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Open Sky Atlas derives anonymous, generalized traffic statistics and synthetic civil movements from those observations. The reusable derivative database is `Activity/AirFlows.bin` in the app's Resources directory, licensed under ODbL 1.0. Runway threshold geometry comes from [public-domain OurAirports data](https://ourairports.com/data/).

The [publisher's archive documentation](https://www.adsb.lol/docs/open-data/historical) and [licence notice](https://www.adsb.lol/docs/privacy-license) identify the source and permissions. The [readsb trace format](https://github.com/wiedehopf/readsb/blob/dev/README-json.md#trace-jsons) defines the source fields. The streamed GitHub release parts are verified independently against their published SHA-256 checksums and byte counts. The resulting binary is unencrypted and its schema is below. The 2026 spring snapshots are from the [publisher's 2026 archive](https://github.com/adsblol/globe_history_2026).

The independent arrival-rate comparison uses Xavier Olive, Martin Strohmeier and Jannis Lübbe, [Crowdsourced air traffic data from the OpenSky Network 2020, v21.08](https://doi.org/10.5281/zenodo.5378074), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), and its [dataset paper](https://doi.org/10.5194/essd-13-357-2021). The comparison groups June 2019 arrival estimates by airport and expresses them as mean arrivals per day and per hour in each three-hour UTC bin. The OpenSky summaries are independent of the app's baked ADS-B statistics.

## Sampling and scheduling

- Stream the daily `readsb-prod-0` archives without retaining trace files. Decode classified civilian aircraft regionally and reject stale, ground and implausible reports. Use one airborne sample per 45 seconds to avoid counting faster transmitters or dense receiver areas as more aircraft. The sample uses pressure altitude and includes ADS-B and multilaterated positions.
- Pool observations into 48 km British National Grid cells, altitude bands, aircraft groups, 30-degree track bins and three-hour UTC bands. Only flows recurring on at least three dates, with at least 30 position samples and 18 aircraft/day/time-band contributions, can enter the bake. Pool adjacent heading bins for compatible sparse flows. Derive a rounded mean centre, heading, speed and altitude using the qualified aggregates. The binary contains solely synthetic flow parameters, with no source aircraft rows, identities, flight numbers, registrations or exact times.
- Identify repeated descents aligned with public runway thresholds. The approach layer converts those detections to runway-level rates and approximate class proportions, then generates finals along a nominal three-degree profile. Use one direction on a runway pair according to the wind. Merge overlapping approach gates at closely spaced parallel strips by taking the higher count per date, time band and direction. The source summary groups repeated passes by one aircraft on one day. These choices keep the approach rates conservative.
- Separate civil jet finals from generic low-altitude fragments. Keep the lower general vectors in the areas of airports that can serve those aircraft. Use light and regional traffic where supported by the observations. The observation footprint is a sample of activity as seen by receivers. Lower traffic and airfields with weaker coverage are underrepresented, particularly over water and in parts of northern and western Britain.
- Schedule synthetic airframes from jittered deterministic time slots. Interpolate rates over UTC band boundaries and keep each accepted flight at the same coordinates when the camera moves or the simulator seeks. Design light aeroplanes to clear the surveyed terrain. Draw closer existing light airframes or generic airline and turboprop models, and use the existing upper-sky renderer for distant jets and contrails. Nearby aircraft also feed the existing terrain-masked cockpit receiver. Local club and tug programmes remain managed by the existing local flight code.

## Bake and verify

Run from the workspace root, using Python 3.12 with `pyproj`, `curl`, and the two OurAirports data tables. Put `airports.csv` and `runways.csv` under `work/moving/check/air/`. The two tables are available directly from the [OurAirports downloads page](https://ourairports.com/data/). Each invocation below keeps only flow and approach statistics in the scratch directory. Run at most three archive streams at a time. Confirm that `coverage.json` contains the expected date set and expected coverage before packaging.

```sh
PYTHONDONTWRITEBYTECODE=1 work/env/bin/python work/moving/atlas/activity/air/sample.py 2025-06-18 work/moving/check/air
PYTHONDONTWRITEBYTECODE=1 work/env/bin/python work/moving/atlas/activity/air/bake.py work/moving/check/air work/moving/assets/Activity/AirFlows.bin 2025-06-18 2025-06-21 2025-06-22 2025-06-24 2025-09-17 2025-09-20 2026-04-15 2026-04-18
clang++ -std=c++17 -O2 -Iwork/moving/atlas/sky/src work/moving/atlas/activity/air/verify.cpp work/moving/atlas/sky/src/Land.cpp -o work/moving/check/air/verify
work/moving/check/air/verify work/moving/assets "$INSTALLED_ATLAS_RESOURCES"
```

`coverage.json` records the checksum-verified archive parts, cell counts, model mix, altitude bands and airports. Hourly flow entries count synthetic route fragments. The airborne estimate counts aircraft active at once across the covered chart. `map.json` gives a privacy-filtered daytime occupancy map as `[British National Grid easting in km, northing in km, occupancy × 100]`. Coordinates are the southwest corner of the 48 km cell. The occupancy metric is the mean simultaneous airborne aircraft represented by supported through-traffic observations from 09:00 to 15:00 UTC, across all eight dates. The map omits weakly supported cells and tracks airport finals separately in `coverage.json`.

The eight days yielded 2,928,661 accepted regional observations. The 496,904-byte database has 6,538 flow records, including 44 approach directions at 27 airports. The map describes 316 cells, including 145 averaging less than 0.25 aircraft. The busiest London cell averages 12.71 airborne aircraft. Eryri, the Cairngorms and Stornoway cells average 0.56, 0.20 and 0.08 respectively. Runtime estimates for a 20 km radius and altitudes below 2,200 m were 0.065 jets over the South Downs and 0.212 near Lasham, versus 5.931 around central London.

| Airport | Average ADS-B approach detections per day in this bake | OpenSky June 2019 average inferred arrivals per day |
| --- | ---: | ---: |
| Heathrow | 569 | 654 |
| Gatwick | 269 | 374 |
| Manchester | 230 | 249 |
| Edinburgh | 134 | 146 |

The datasets differ in coverage, dates and how they infer an arrival. The independent airport figures check scale and ordering. The simulation uses the adsb.lol observations.

## Camera passes

Use weather ordinal 172, seed 17, zero epoch, 270° wind at 8.5 m/s and Typical traffic. Coordinates are the simulator's east, north and altitude in metres. Keep the camera fixed for short passes or pan toward the moving aircraft. The verified speeds are in m/s.

| Pass | Seconds from 12:00 UTC | tanH | Eye (x, y, z) | Aim (x, y, z) | Speed |
| --- | ---: | ---: | --- | --- | ---: |
| Sussex light aircraft | 2136 | .190 | −4825.405, 1532.236, 508.740 | −5532.930, 1642.842, 540.740 | 58.217 |
| Gatwick final | 120 | .180 | 30161.690, 34411.367, 74.615 | 30834.578, 33850.432, 301.315 | 70.116 |
| Edinburgh final | −152 | .180 | −183276.873, 569136.988, 15.744 | −182473.954, 568786.638, 273.550 | 66.412 |
| Cairngorms widebody with contrail | 1592 | .310 | −200329.205, 703699.325, 461.925 | −205134.154, 687794.186, 10482.212 | 266.925 |

## Database format

All integers and IEEE-754 binary32 values are little-endian. The 16-byte header consists of the eight ASCII bytes `OSAAIR02`, a `uint32` record count and a `uint32` record width of 76. The header is followed by exactly that many `9f8fI4B` records.

| Fields | Meaning |
| --- | --- |
| First three floats | Simulator easting, northing and representative altitude in metres. Add 502,000 to the easting and 108,000 to the northing for British National Grid. |
| Next six floats | Grid track bearing in radians clockwise from north, groundspeed in m/s, rise in m/s or final approach slope, corridor half-length in metres, lateral spread in metres, packed heavy and prop arrival proportions. |
| Next eight floats | Mean hourly entry rate into the synthetic corridor in eight three-hour UTC bands beginning at midnight. |
| `uint32` | Synthetic stream number used for seeding independent flows. Reciprocal thresholds share one stream number. |
| Four bytes | Role (`0` high-wing, `1` low-wing, `2` turboprop, `3` jet, `4` widebody), mode (`0` through traffic, `1` runway final), direction (`0` or `1` for a reciprocal pair, `2` for a sole approach direction) and reserved zero. |

For the final mode, the centre lies 10,075 metres out from the threshold. Heading is the inward direction and rise is the negative gradient in metres per metre. The mix is `1000 × widebody percentage + turboprop percentage`; the remaining percentage is jets. For through traffic, the mix and direction fields are zero.
