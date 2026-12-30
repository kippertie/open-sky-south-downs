# Road passage validation against 2025 DfT counts

The headless audit checks the existing Atlas traffic scheduler at public road count points. It reads the installed South Downs and XC routes together with the project's national routes and current timetable. No application files or scenery assets were changed.

This report describes the original baseline. The [road bake guide](../README.md) records the implemented carriageway and HGV corrections and the staged comparisons.

At 96 points in the main sample, the median simulated daily passage rate was 1.00 times the published annual average daily flow. Median absolute error was 1.84%. The 90th percentile absolute error was 28.05%. Most gates retain the baked rate after scheduling. The larger deviations have specific explanations, including divided-road classification, lane capacity, uncertain links and minor-road extrapolation.

## Scope and independence

- The audit reads the June 2026 DfT bulk archives directly by column names. It uses the 2025 annual average daily flow and the directed hourly records. AADF counts vehicles past a point during an average 24-hour day, in both directions. Manual records give vehicles by direction for one hour, on one day, from 07:00 to 19:00 local time. Pedal cycles are excluded from the motor vehicle comparison. [DfT downloads](https://roadtraffic.dft.gov.uk/downloads), [DfT data description and method flags](https://roadtraffic.dft.gov.uk/about).
- The initial pool contains 2,424 of 22,275 eligible published sites, drawn deterministically across road groups, regions and counted or estimated source flags. It also includes the original scenery area and intentional high- and low-volume cases. The independent geometry pass resolves road centreline screens from the loaded simulator paths. The matcher uses the baked geometry metadata for OSM road references only. It does not use the existing fitted flow cache to choose survey gates. The separate draft counterfactual reads that cache to diagnose the cause of a discrepancy.
- The final sample comprises 145 sites, 200 centreline gates and all 11 DfT regions. The main cohort has 96 sites, and the remainder are diagnostics such as scenery ownership boundaries, especially quiet roads, very busy motorways and opposite single-lane carriageways. Of 2,424 initial candidates, 2,019 have an eligible geometry match. Exclusions include 170 unresolved opposite carriageways, 116 excessive offsets or near-end/bendy segments, 113 route identity or ramp ambiguities, and six without nearby road geometry.
- The simulation and point-level references share inputs. The bake already uses 2025 AADF for local volumes and pools those roadside counts for time-of-day shapes. The count comparison independently verifies execution, geometry, local assignment and preservation of rates. It is an in-sample calibration check. All complete measured hours used in this audit meet the existing pooled-clock inclusion conditions. The extra DfT automatic counter analysis provides an independently produced benchmark for the national 24-hour shape. [Motor vehicle traffic tables TRA0307 and TRA0308](https://www.gov.uk/government/statistical-data-sets/road-traffic-estimates-tra).
- DfT counted AADF can derive from an expanded manual survey or automatic counting. Estimated rows can inherit a previous year's or another link's volume. Site numbers also include short links near junctions, including slip roads. In ambiguously positioned examples, such as count point 81529 on an A3 approach and 96222 at an A23 slip, the closest same-number Atlas mainline can differ from the DfT link. All such high-error cases remain visible in the reports. The cohorts are balanced diagnostics and do not estimate national vehicle totals.

## Measuring passage

A screen records road arc position, route identity, geometry ownership, tangent, lane count and local gate weight. A two-way centreline emits two directions through the same screen. A pair of isolated one-way carriageways needs opposing headings and compatible lateral placement. The audit counts each carriageway once. Sites near a split are separated from straightforward segments by minimum end clearance and alignment. Original South Downs, XC and Atlas gates use the corresponding section ownership. Five sole one-way cases have a raw compass direction matching the modeled heading. Two remain unverified and are kept out of the combined results.

The tool locates candidate crossing instants from the timetable's deterministic slots and geometry time axis. The actual simulator `Diary` callback decides whether a vehicle exists, which class it uses and its fade at the screen. A visible passage uses fade at least 0.50. The output also retains positive-fade emissions and fade-weighted equivalents. It compares the passage results to the local baked demand after lane closures to distinguish delivery from fitting. The headless check covers traffic scheduling and the spatial dispatcher. Terrain, buildings, camera view and final render budgets can affect in-app visibility beyond this test.

Low-rate lanes and the independent timing windows are measured exactly. Higher-rate lanes use independent deterministic subsampling with probabilities 1/2, 1/4, 1/8 or 1/16, expanding the counted results by their inverse probabilities. Files include probe counts and a sampling-variance estimate. The median per-site 95% sampling half-width for a three-day average was 1.8% of the simulated estimate. It covers sampling only. To run exhaustive detection, use `--exact`.

A second fixed-time detector found 40,914 passages against 40,913 event probes across 42 exact one-hour windows. It watched vehicle IDs on either side of the screen at one-second intervals and did not use the departure equations. There were 939 additional full `Network::actors` checks. A larger exact cross-check on 153 complete site-day cases from a retained prefix found a median sampling error of 0.87% and a 90th percentile error of 2.66%.

Dates 21 January, 16 July and 14 October 2025 provide the AADF runtime averages. The scheduler's traffic profile does not change by day of week and applies a simplified summer-time window. Measured-hours checks use the survey's actual ordinal day and local 07–19 bins. The national automatic-counter cohort uses 2025 day-of-week frequencies for the published weekday and weekend comparisons.

## Daily results

| Main cohort | Sites | Median simulated/AADF | Median absolute error | 90th percentile absolute error |
| --- | ---: | ---: | ---: | ---: |
| All | 96 | 1.000 | 1.84% | 28.05% |
| Counted | 59 | 1.003 | 1.57% | 6.99% |
| Estimated | 37 | 0.986 | 2.04% | 42.42% |
| Busy motorway | 15 | 0.995 | 0.54% | 13.75% |
| Other motorway | 15 | 0.994 | 1.18% | 45.26% |
| A-road | 15 | 1.012 | 1.71% | 6.47% |
| Quiet A-road | 15 | 1.022 | 2.38% | 6.56% |
| B-road | 15 | 1.001 | 0.82% | 4.00% |
| Other minor road | 15 | 0.979 | 2.42% | 57.17% |
| Quiet minor road | 6 | 1.013 | 5.07% | 138.37% |

The median simulated/baked expectation was 0.998. For checked gates away from ambiguous junctions, most runtime passages follow the local timetable. Several of the very quiet minor roads have fewer than ten published daily motor vehicles. The bake suppresses volumes below ten, so a few legitimately produce zero. At other very low-volume sites, local generalisation can raise small absolute differences into large percentage errors. For example, one estimated point in Powys has 12 published passages per day and about 128 modeled. It has no raw hourly reference. The eight deliberately lowest benchmarks have a median published rate of 11/day. Three produced zero and two exceeded 1.5 times the published rate. Broad comparisons look plausible while isolated lane estimates should remain approximate.

The high-volume motorway diagnostic sample has a median ratio of 0.995 across eight sites. The original and XC scenery diagnostics have median ratios of 1.001 and 0.992 respectively across ten gates each. The eight boundary-area diagnostics have a median ratio of 1.004, with two large outliers in different directions. The model should preserve the currently separate route ownership. Exact transitions across all world seams were outside the scope of the roadside sample.

### One-lane carriageways

Nine screened pairs have a one-way route without the divided-road flag. Their actual median passage ratio is 1.906, including pairs carried into the roadside comparison as stress cases. The verified diagnosis is narrower. Seven strong same-reference opposite pairs have independent OSM way IDs and directional geometry. On those, the current bake's median rate is 2.00 times the reference, including the four counted sites. The root cause is that the bake assigns the entire two-direction AADF to each record if both one-way A/B records have only one lane. The relevant check treats many A/B routes as divided only when they have at least two modeled lanes.

The read-only `divided_candidate.py` restores the two-way split before applying the same daily caps and lane taper for those verified gates. The median becomes 1.00. Examples are B4138 in Birmingham at roughly 29,588 to 14,794 daily versus 14,792 official, and B2190 in Kent at 30,706 to 15,353 daily versus 15,353 official. A production bake should apply the split at the gate level where sustained same-reference opposing geometry exists. Maintain true single one-way links and retain the existing treatment in ambiguous cases. Validate candidate parallel paths along the approach, not just the sample point, to distinguish a through carriageway from a slip or an unrelated frontage road.

### Capacity and narrowing

Capacity and lane availability produce different deficits. On the sampled A23 at point 90153 the painted original scenery limits each compiled carriageway to one lane. The scheduler delivered about 46,005/day versus 65,184 AADF and matches the resulting baked 46,000/day scale. At M80 point 82064 the active lanes below the route-wide allocation reduce expected traffic by 25.9%. The two sampled M1 screens near Sheffield and Rotherham each lose 19.4% from the same four-to-three-lane effect. Current slot weights suppress a closed lane without reallocating its passages. Keep the existing headway and painted-width limits, and review such undercounts by reconciling local active lanes and the safe capacity preserved on the remaining ones before adjusting global caps.

## Hourly and vehicle-class checks

Sixty matched complete site-days were usable after directional screening. Mean timing curves have the expected weekday morning and evening rises. The 07–19 subtotal median ratio is 0.983. After normalising each model and DfT day to its observed daylight total, the median absolute probability redistribution across hours is 6.48 percentage points. The busiest hour is within one hour on 28 of 60 site-days. For 47 aligned compass-direction records, median direction share error is 1.8 percentage points. A proportional station-wide flow is a realistic typical preview. It cannot recreate an individual weekday commute direction from a pooled bidirectional AADF.

The daylight medians for the seven classification buckets are below. The renderer sometimes represents heavy vehicles as a shorter delivery vehicle or van on narrow or unsuitable roads. It uses delivery and pickup silhouettes for multiple source types. The columns compare recognizable categories and carry those ambiguous models as their own group.

| Vehicle group | Raw DfT share | Simulated recognizable share |
| --- | ---: | ---: |
| Cars and taxis | 78.46% | 75.78% |
| Vans | 16.04% | 13.64% |
| Rigid lorries | 1.75% | 1.02% |
| Articulated lorries | 0.35% | 0.28% |
| Buses and coaches | 0.37% | 0.23% |
| Motorcycles | 0.64% | 0.63% |
| Mixed pickup, delivery or response models | — | 6.82% |

Medians are taken separately across sites and therefore need not add to 100%. The timing problem appears more strongly after comparing normalized day and night totals against the official automatic traffic counters.

| Profile | Official weekday 00–06 | Atlas 00–06 | Official weekday 07–19 | Atlas 07–19 |
| --- | ---: | ---: | ---: | ---: |
| All motor vehicles | 3.50% | 3.60% | 80.69% | 83.61% |
| Cars and taxis | 3.08% | 4.10% | 80.57% | 81.64% |
| Light commercial vehicles | 3.30% | 1.77% | 82.85% | 90.31% |
| Heavy goods vehicles | 9.57% | 2.43% | 76.52% | 91.01% |

ATCs produce a national all-roads estimate. Model profiles here give each main sample site equal weight after normalization, and compare recognizable visual classes. Some difference follows from weighting and body substitutions. The large HGV difference is also present in the baked class curves before rendering. A draft `clock_candidate.py` blends the open ATC cargo timing with the measured daytime shapes, preserving each hourly all-motor volume and the reference daily vehicle-class totals. For a representative A-road mixture, it moves nominal rigid-lorry weekday 00–06 passages from 1.14% to 7.01%, and 07–19 from 95.56% to 82.31%. This is a candidate weighting calculation. Verify it through the scheduler and review local vehicle substitutions before installation. A separate weekend profile would need an explicit simulator calendar convention and independent testing.

## Reproduce

Use Python 3.12 with NumPy and a C++17 compiler. The harness was built with Apple Clang 21 and tested locally using zlib. Run from the workspace root. Set `ATLAS_RESOURCES` to the signed original app Resources containing the first two journey files. The harness reads binary maps in place through links. The scripts and scratch outputs are limited to the respective validation directories.

```sh
M="$PWD/work/moving/atlas"
W="$PWD/work/moving/check/roads"
V="$W/validation"
S="$M/activity/roads/validation"
export PYTHONDONTWRITEBYTECODE=1
mkdir -p "$V/resources/Activity" "$V/resources/XC"
ln -sfn "$ATLAS_RESOURCES/Journeys.bin" "$V/resources/Journeys.bin"
ln -sfn "$ATLAS_RESOURCES/XC/Journeys.bin" "$V/resources/XC/Journeys.bin"
ln -sfn "$PWD/work/moving/assets/Activity/Routes.bin" "$V/resources/Activity/Routes.bin"
ln -sfn "$PWD/work/moving/assets/Activity/Movements.bin" "$V/resources/Activity/Movements.bin"
clang++ -std=c++17 -O2 -I"$M/sky/src" "$S/passages.cpp" -lz -o "$V/passages"
work/env/bin/python "$S/reference.py" pool "$W" "$V"
"$V/passages" "$V/resources" geometry "$V/pool.in" "$V/geometry.tsv"
work/env/bin/python "$S/select.py" "$W" "$V"
work/env/bin/python "$S/reference.py" observed "$W" "$V"
"$V/passages" "$V/resources" survey "$V/gates.in" "$V/cases.in" "$V/sampled.csv" > "$V/sampled.log"
work/env/bin/python "$S/compare.py" "$V"
work/env/bin/python "$S/counter_clock.py" "$V"
work/env/bin/python "$S/divided_candidate.py" "$W" "$V/resources/Activity/Movements.bin" "$V"
work/env/bin/python "$S/clock_candidate.py" "$W" "$V/resources/Activity/Movements.bin" "$V"
work/env/bin/python "$S/check_exact.py" "$V" "$V/exact-prefix.csv"
```

The ATC rows use [TRA0307](https://assets.publishing.service.gov.uk/media/6a0b7e78c510c3913d8267ce/tra0307-traffic-distribution-by-time-of-day.ods) and [TRA0308](https://assets.publishing.service.gov.uk/media/6a0b7ea0fcae986635db9142/tra0308-traffic-distribution-by-time-of-day-and-selected-vehicle-type.ods). The two combined downloads total 240,166 bytes. `inputs.sha256` records exact source and asset fingerprints. DfT data contain public-sector information under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/). The underlying road geometry incorporates OpenStreetMap data under the [Open Database License](https://www.openstreetmap.org/copyright).

The primary reports are `daily.csv`, `hourly.json`, `summary.json`, `counter-clock.json`, `paired-candidate.csv`, `clock-candidate.json` and `sampled.log`. `exact-prefix.csv` is the retained optional exhaustive subset. The sampled scheduler run took about one minute after compilation on the tested system. The full 2025 raw CSV is streamed from the existing ZIP without extracting or copying it.
