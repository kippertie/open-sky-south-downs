# Domestic ground-detail evidence

This package provides compact oriented rectangles for mapped domestic driveways, entrance/gate points and isolated garden trees. `from atlas.houses.grounds import read; data=read(west,south,east,north)` accepts an EPSG:27700 rectangle in metres and returns only classes present, each as an `N x 6` array: east, north, angle counter-clockwise from east in degrees modulo 180, length, width, and a small material code. Results are full rectangles that intersect the query and are not clipped. The default database is `cache/roofs/grounds/grounds.sqlite3`; `ATLAS_GROUNDS_DB` can point at another copy.

The 49 regional extracts yielded 2,847,682 unique rectangles: 2,035,454 driveway segments, 125,382 entrance markers, 52,419 gate markers and 634,427 tagged tree markers. The regional raw cache totals 124 MB; the consolidated bbox-indexed SQLite file is 339 MB. No OSM IDs, names, tags, addresses, or personal/ownership details are persisted.

Category codes are: 1 explicitly tagged driveway (`highway=driveway` or `service=driveway`), 2 entrance node, 3 mapped gate node, 4 tagged `natural=tree` point. Paved/gravel/earth driveway surfaces map to material codes 1/2/3; zero means unknown or not applicable. Long driveway lines are split into 8 m maximum pieces. Driveways and trees are retained only within 35 m of a mapped residential building outline, entrances/gates within 8 m. Trees use a 3 m square and entrances/gates a 1.2 m square as placement markers, not claims about their physical size.

Existing coverage already persists in other local layers: `cache/rural/routes` has about 950,075 hedge ways, 1,118,834 fence ways, 757,447 wall ways, 625,564 gates and 2,158,034 service ways across 1,951 12 km cells; the consolidated land-use index contains 348,038 garden polygons, 78,406 paved polygons, and 24,040 mapped footway areas. These are mapped-feature counts, not completeness or residential-only counts. The routing layer also has mapped paths and service detail; its generic service class does not establish that a segment is a private driveway. The land-use `garden` category does not distinguish household gardens from formal gardens. `grounds.gardens(w,s,e,n)` forwards those existing uncut polygons for inspection; users should not treat every polygon as a private plot or infer an unmarked boundary.

Sample 2 km windows (route counts are features intersecting the window; new class counts are rectangle pieces):

| Place (BNG centre m) | Existing hedge / fence / wall / service lines | Land use polygons (residential / garden) | New driveway / entrance / gate / tree rectangles |
| --- | ---: | ---: | ---: |
| Lasham (467521, 142520) | 4 / 0 / 0 / 22 | 8 / 0 | 32 / 0 / 0 / 0 |
| Alton (471737, 139348) | 281 / 302 / 212 / 194 | 62 / 11 | 581 / 108 / 3 / 257 |
| Alfriston, Downs (552061, 102885) | 66 / 38 / 33 / 58 | 32 / 2 | 78 / 7 / 8 / 2 |
| Talgarth (315808, 233681) | 8 / 9 / 1 / 54 | 9 / 1 | 33 / 1 / 1 / 0 |
| Aboyne (352864, 798666) | 14 / 55 / 62 / 148 | 39 / 5 | 699 / 0 / 5 / 2 |

The examples show local variation; they are not a quality score. The routes cache also contains 21/22/23 path and track classes, so private front paths are not inferred from generic footways.

## Boundary availability near homes

A read-only national join of route ways against residential `.bld` outlines counted 2,911,262 unique mapped boundary ways. Ways whose minimum distance to a residential outline was at most 10 m: fence 486,385; wood fence 40,487; metal fence 12,014; wall 217,415; brick wall 25,592; privacy fence 93; hedge 137,813. At 25 m: 559,236 / 44,089 / 20,953 / 262,349 / 28,075 / 107 / 202,680 respectively. Whole-way length sums for those 10 m sets were 19,604 km fence, 836 km wood fence, 658 km metal fence, 7,819 km wall, 453 km brick wall, 2 km privacy fence and 9,894 km hedge. Lengths include parts of a way that may be farther away from homes; they are not clipped adjacency lengths. The explicit stone/dry-stone flag covers 156,832 wall ways, with 7,783 within 10 m and 12,952 within 25 m of a home outline.

The underlying `lowlevel/footways/extract.py` recognizes `barrier=fence|wall|stone_wall|hedge` ways and gate nodes, transforms them to BNG and writes tiled compressed `.z` records in `cache/rural/routes`. Fence types are refined into wood, metal and privacy classes; dry-stone/material tags set a wall-material flag. `lowlevel/footways/bake.layers` joins overlapping county copies and `atlas/country/context.Paths` consumes them through `walk.buckets`. The source cache spans the 49 extracts; `Environs` output is still controlled by its existing priority-cell grid, so a mapped way only enters emitted pages where those cells are selected.

## Build

Run from `work/atlas` with the supplied environment variables and Python 3.12. The all-region pass is limited to two workers and reads only the existing Geofabrik PBFs and `.bld` building cache:

```sh
XC_CACHE="$PWD/cache" OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 \
  ../env/bin/python -m atlas.houses.grounds.extract cache/vector cache/roofs/grounds/raw --jobs 2
../env/bin/python -m atlas.houses.grounds.build cache/roofs/grounds/raw cache/roofs/grounds/grounds.sqlite3
```

Source: © OpenStreetMap contributors, locally cached Geofabrik extracts, ODbL 1.0. Keep attribution with any redistribution. See https://www.openstreetmap.org/copyright and https://download.geofabrik.de/europe/great-britain.html.
