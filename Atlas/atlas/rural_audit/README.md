# Rural corridor QA

Read-only screen of packed countryside scenery for thin rural boundaries,
paths, hedge stations, and vegetation. It reads `pack/Environs/*.site`
(`OSNEAR01`) and the local CROME raster. It does not launch the simulator,
change scenery packs, or use flight tracks. Processing is single-process and
page-streamed.

Run from `work/atlas`:

```sh
A='/Volumes/Scenery/Atlas'
XC_CACHE="$A/cache" XC_PACK="$A/pack/XC" \
XC_ORIGINAL="$PWD/../../outputs/Open Sky Lasham XC Britain.app/Contents/Resources" \
ATLAS_PACK="$A/pack/Atlas" ../env/bin/python -m atlas.rural_audit.run
```

The run writes `summary.json`, `pages.csv`, `inspect_candidates.csv`, and
`run.log` under `$A/cache/study/rural_audit`. Coordinates are British National
Grid metres and identify the southwest corner of a 600 m page.

## What the decoder checks

- Foot line classes 11–13 are fences; 14–16 are walls and screens. Class 17
  is not included. Path lengths include classes 21, 22, 23, and 25 (steps).
- `W2` contains a compressed 124×124 vegetation raster, then fixed four-byte
  mapped hedge station records. The script validates the raster size and
  station-byte alignment, and reports station counts per km² separately.
- The 124×124 mask and low-return rasters have a two-cell apron. Percentages
  use only the 120×120 core, matching the pack builder's core tally.
- Road pages are checked against the encoded size formula: 8-byte header,
  24 bytes per segment, and 12 bytes per point feature.
- Exact line duplicates are checked by normalized endpoints, type, and style,
  both inside pages and across corridor pages. These checks cover exact
  repeats, not partially overlapping lines.

The named corridors use existing belt centerlines and widths. The added
Newbury–Wantage–Didcot–Bicester corridor has a 7 km half-width; the Lasham
local comparison has a 3.5 km half-width. CROME classes 1–10 are arable,
11–12 grass, and 13 fallow. The agricultural comparison requires at least
35% agricultural CROME samples and at least 450 valid samples in a 30×30 page
grid. Wales has no CROME coverage in this dataset, so the separate Wales
comparison uses packed field and meadow masks instead.

## Findings

Every sampled corridor page has tier 3 scenery data. The biggest contrast in
the England agricultural samples is packed fence/wall line length and hedge
stations. The values below are per km² of agricultural pages; mask values are
page medians.

| Corridor | Pages | Fences / walls (m/km²) | Paths (m/km²) | Hedge stations/km² | Field-edge mask | Wood mask | Low returns |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| South Downs control | 514 | 1,128 | 3,546 | 725 | 9.24% | 7.54% | 0.00% |
| Newbury–Wantage–Didcot–Bicester | 2,814 | 277 | 2,650 | 555 | 7.53% | 4.10% | 1.01% |
| Lasham local | 637 | 91 | 1,977 | 186 | 9.23% | 7.99% | 0.55% |
| Challock / North Downs | 1,065 | 317 | 3,465 | 343 | 9.67% | 9.96% | 1.22% |
| Cotswold Edge | 1,116 | 562 | 3,958 | 975 | 6.49% | 5.76% | 1.44% |
| Jurassic Coast / Corfe | 906 | 566 | 4,107 | 835 | 7.27% | 5.09% | 1.64% |
| Talgarth / Black Mountains | 245 | 294 | 2,789 | 1,240 | 7.20% | 5.31% | 1.39% |

Thames Vale, Lasham local, and Challock show substantially less packed
fence/wall linework and fewer hedge stations than the Downs control. Their
path lengths are closer to the control. The field-edge mask is also closer
than the fence/wall totals, which points to checking mapped fences, walls,
and hedge-station coverage first. Cotswold and Jurassic agricultural samples
have more packed boundary length and station density than the control.
Regional differences remain important: the Black Mountains are mostly
upland/grassland in these samples, and Nefyn/Denbigh cannot be compared with
CROME.

For Wales, the alternative screen selects pages where packed field OR meadow
masks cover at least 10% of the 120×120 core. It compares the same mask
selection in Wales and on the Downs:

| Corridor | Selected pages | Field mask median | Meadow mask median | Field-edge mask median | Wood mask median | Low returns | Fences / walls (m/km²) | Paths (m/km²) | Hedge stations/km² |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| South Downs | 557 | 66.27% | 2.63% | 8.60% | 8.47% | 0.00% | 1,080 | 3,650 | 684 |
| Denbigh / Clwydians | 892 | 40.51% | 0.00% | 5.56% | 5.46% | 1.45% | 568 | 2,981 | 612 |
| Colwyn Bay–Nefyn | 1,390 | 39.83% | 0.64% | 5.11% | 3.76% | 1.69% | 1,037 | 3,082 | 256 |

These Wales figures are measured packed mask coverage and line densities, not
CROME land-use estimates. Denbigh's linework and station densities are below
the Downs field/meadow sample; Nefyn's fence/wall density is close, while its
hedge station density is lower. This is a useful like-for-like starting point
for visual review without treating unclassified terrain as a defect.

The exact-repeat check found no repeated route segment across corridor pages
and no exact duplicate path pieces in the Downs, Nefyn, Denbigh, Challock,
Cotswold, Jurassic, Wight, or Lasham samples. It found 70 exact duplicate
path pieces on Talgarth pages and 3 on Thames Vale pages; each repeat has the
same class, style, and endpoints. `pages.csv` identifies their coordinates.
These are sparse in the full page records but are worth checking as possible
overlapping mapped route features. Small numbers of exact duplicate
fence/wall records occur on several corridors; these may represent distinct
overlapping mapped boundaries.

The candidate list contains 303 CROME-covered agricultural pages with at
least 60% packed field cover and field-edge mask below 55% of the Downs
agricultural-page median. They are screening coordinates, not confirmed
defects. Initial inspect points include:

| Corridor | Page SW corner (E, N) | CROME agriculture / grass | Field cover / edge | Fence-wall length | Hedge stations |
| --- | --- | ---: | ---: | ---: | ---: |
| Thames Vale | (438400, 176400) | 83.1% / 1.1% | 78.8% / 1.12% | 0 m | 0 |
| Thames Vale | (453400, 220200) | 100.0% / 92.7% | 95.4% / 1.63% | 0 m | 0 |
| Lasham local | (457000, 148800) | 64.9% / 0.0% | 65.6% / 2.95% | 0 m | 0 |
| Challock | (591400, 153000) | 93.3% / 0.0% | 93.5% / 2.80% | 0 m | 0 |

The masks are evidence from the packed data, not a visual confirmation of a
rendering fault. Sparse mapped edge pixels can result from larger mapped
parcels as well as incomplete boundaries. Review source geometry and actual
rendering at these coordinates before changing scenery.
