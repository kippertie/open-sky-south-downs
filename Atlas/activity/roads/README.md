# Atlas road traffic bake

The road layer uses the current `Journeys.bin` and `XC/Journeys.bin` geometries, plus `Activity/Routes.bin` for the national network. `bake.py` reads the existing 2025 Department for Transport count inputs, spatially matched OpenStreetMap attributes and surveyed road geometry. It writes `Movements.bin`, `Carriageways.bin` and `compiled.json` beside the supplied output. It does not rewrite an input table. The [passage audit](validation/README.md) describes the independently validated baseline, source limits and counterfactual drafts.

The model notes cover [car and van dimensions](composition/body-profiles.md) and [two-wheel geometry and rider fit](composition/bikes.md).

## Revised carriageway allocation

A two-way DfT flow must be split where Atlas uses opposing one-way road geometry. The old bake inferred much of that distinction from the number of lanes and the road class. Two opposing one-lane A or B carriageways could both receive the entire count.

The current bake examines signed A and B roads represented as one-way paths. A candidate needs a second distinct OSM way and runtime route with the same road reference, appropriate opposite travel directions and plausible median separation. It confirms where the opposing geometry lies at the gate and slightly ahead and behind it. It also requires reciprocal evidence from the other route's gates. A single unresolved gate can inherit the split when bracketed by verified samples on a straight, same-reference reach. Same-direction roads, perpendicular intersections, roundabouts and ramps are excluded. The split is applied before the existing headway limits and at individual gates. A route can have paired and unpaired sections. Where the evidence is inconclusive, the normal inference remains in effect. The new test is limited to signed roads.

The screen splits are intentionally conservative. They do not rebalance dissimilar directions by individual survey day or increase the density on roads where recorded lane width and safe headway limit the delivered rate. The underlying carriageway marking asset is unchanged.

## Revised HGV day and night timing

The existing four 24-hour all-motor curves are preserved exactly. The 2025 weekday HGV distribution from DfT automatic traffic counters informs the rigid and articulated class timing. The blend gives the existing measured 07–19 pattern some influence and gives the automatic counters more influence overnight. Car probabilities supply the complementary adjustment. For the representative daily DfT class mix, the change preserves class totals across a full day. The LGV, bus and motorcycle factors stay as they were. Realized visual class counts still reflect local vehicle proportions and the renderer's short-body substitutions.

The small [normalized input](heavy-vehicle-clock-2025.json) records the source workbook hash and permissions. To reconstruct that input, run `dft_clock.py` with the TRA0308 workbook and an output path. The workload packs the same `OSFLOW02` header and `Line`, `Signal` and `Hour` formats as before. No runtime code change is needed. [DfT TRA0308](https://www.gov.uk/government/statistical-data-sets/road-traffic-estimates-tra), [direct workbook](https://assets.publishing.service.gov.uk/media/6a0b7ea0fcae986635db9142/tra0308-traffic-distribution-by-time-of-day-and-selected-vehicle-type.ods).

## Stage a build

Run from the workspace root. `ATLAS_RESOURCES` identifies the installed app Resources containing the original and XC journey files. The input calibrations under `work/moving/check/roads` are existing derived data and the ZIPs need no new download. The expected data versions and baseline fingerprints are recorded in the [passage audit](validation/README.md).

```sh
M="$PWD/work/moving/atlas"
CHECK="$PWD/work/moving/check/roads"
GLOBAL="$PWD/work/moving/assets"
STAGE="$CHECK/revised-2025"
S="$M/activity/roads/validation"
export PYTHONDONTWRITEBYTECODE=1
mkdir -p "$STAGE/Activity" "$STAGE/XC" "$STAGE/validation"
ln -sfn "$ATLAS_RESOURCES/Journeys.bin" "$STAGE/Journeys.bin"
ln -sfn "$ATLAS_RESOURCES/XC/Journeys.bin" "$STAGE/XC/Journeys.bin"
ln -sfn "$GLOBAL/Activity/Routes.bin" "$STAGE/Activity/Routes.bin"
work/env/bin/python "$M/activity/roads/bake.py" "$ATLAS_RESOURCES" \
  "$GLOBAL/Activity/Routes.bin" "$STAGE/Activity/Movements.bin"
work/env/bin/python "$S/check_revision.py" "$GLOBAL" "$STAGE" "$CHECK/dft.npz" "$STAGE/asset-check.json"
```

The validation command verifies unchanged route counts, route capacities outside the affected sections, per-vertex travel times, non-road rates, carriageway markings and all-motor class totals. The headless roadside comparison can then reuse the exact `gates.in`, `cases.in`, `sites.json`, `observed.json` and ATC workbooks from the baseline audit.

```sh
for F in gates.in cases.in sites.json observed.json tra0307.ods tra0308.ods; do
  ln -sfn "$CHECK/validation/$F" "$STAGE/validation/$F"
done
clang++ -std=c++17 -O2 -I"$M/sky/src" "$S/passages.cpp" -lz -o "$STAGE/validation/passages"
"$STAGE/validation/passages" "$STAGE" survey "$STAGE/validation/gates.in" \
  "$STAGE/validation/cases.in" "$STAGE/validation/sampled.csv" > "$STAGE/validation/sampled.log"
work/env/bin/python "$S/compare.py" "$STAGE/validation"
work/env/bin/python "$S/counter_clock.py" "$STAGE/validation"
work/env/bin/python "$S/check_revision.py" "$GLOBAL" "$STAGE" "$CHECK/dft.npz" \
  "$STAGE/revision-check.json" --baseline "$CHECK/validation" --revised "$STAGE/validation"
```

The separate renderer-independent traffic regression uses `audit.cpp` with `regression.txt` and the staged root. It checks actor identity, seeking, speeds and palette continuity. No application bundles, live assets or dashboards are written by these revisions.

## Verified staging result

The revised file is `work/moving/check/roads/revised-2025/Activity/Movements.bin`. A second offline bake reproduced the file and carriageway markings byte for byte. The revised timetable is 216,000,732 bytes, CRC32 529680244 and SHA-256 `a6cc83b4e3b9cb225907a6ae7d4d3dace84af3e90ce1a24a86b97894541fd248`. There are 2,385 newly corrected survey gates across the three scenery sections.

On the seven high-confidence affected pairs, the median ratio of actual scheduled passages to published AADF improved from 1.91 to 1.01. The B4373 remained the highest of the seven at 1.15. The 96-site main cohort held 1.00 median with 1.84% median absolute error. Its 90th percentile absolute error improved from 28.05% to 25.47%. The 145-site comparison repeated the 939 actual dispatcher checks and the 42 independent one-second survey windows. The broader route regression recorded 632,412 adjacent-frame pairs and 632,908 seek repeats without jump, direction or identity failures.

| Visible HGV passages | Baseline | Revised | DfT weekday automatic counters |
| --- | ---: | ---: | ---: |
| 00–06 | 2.43% | 7.45% | 9.57% |
| 07–19 | 91.01% | 79.49% | 76.52% |

These national counter timings are an independent profile benchmark. Site-level AADF remains shared calibration input. The revised stage reports include checksums, a copy of the paired-screen comparisons and the full-day profiles. The benchmark reports keep the uncertain minor-road and dense-lane cases visible for future review.

## Attribution

Road traffic statistics and the added automatic-counter profile contain Department for Transport public-sector information under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/). Road route and lane evidence incorporates OpenStreetMap data under ODbL 1.0. [DfT road traffic counts](https://roadtraffic.dft.gov.uk/downloads), [OpenStreetMap attribution and licence](https://www.openstreetmap.org/copyright).
