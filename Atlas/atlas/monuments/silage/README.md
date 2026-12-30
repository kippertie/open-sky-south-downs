# Silage and farmyard storage catalogue

This offline catalogue selects mapped silage bunkers/clamps and grain silos, plus mapped storage tanks when a mapped farmyard polygon supports the farm setting. It reads the agricultural index, current town landmark catalogue, and packed house roof plans. It does not alter renderer or terrain data.

`atlas.monuments.silage.iter_candidates()` yields dictionaries with:

- `candidate_id`: stable anonymous 24-character digest of category and mapped geometry;
- `category`: `silage_bunker`, `grain_silo`, or `farm_tank`;
- `geometry`: full Shapely geometry in EPSG:27700;
- `dimensions_m`: long and short sides of a polygon's minimum rotated rectangle, or `None` for points;
- `height_m`: an explicitly mapped height only, otherwise `None`;
- `conflict_notes`: aggregate roof-plan overlap notes, where present;
- `nearest_example_region`: the closest requested scenery region, for audit navigation only.

`atlas.monuments.silage.iter_observations()` yields anonymous stable-ID records for the regional example farms. Join on `candidate_id`. Each record joins an Atlas packed/native ground sample with a locally paired DTM and surface window where one is available. It includes ground collar and interior percentiles, internal and collar grade, 99th-percentile surface-above-ground, raster coverage and a reliability label. Native relief uses 601 nodes over 600 m, so its decoded grid step is 1 m; the builder runs a regression check against `Ground.labelled`. If Native and 5 m terrain differ by more than 2.5 m, the observation uses the 5 m terrain and records the discrepancy in `native_5m_difference_m`. `peak_height_m` is set only for a mapped polygon with adequate paired DSM/DTM coverage; point-only observations carry a six-metre context proxy and no feature peak. Environment Agency first-return surfaces are explicitly distinguished from paired DSMs. Road corridor and mapped wall distances are review fields; near-contact fields do not silently remove a site.

`atlas_ground_pair_mismatch` flags a difference above 2.5 m between the Atlas center sample and the paired DTM collar plane evaluated at the site centroid. This is a comparison flag for review; mapped bunker footprints can span sloping ground.

Build the observations from the existing local rasters and layer cache:

```sh
PATH=../env/bin:$PATH XC_CACHE='/Volumes/Scenery/Atlas/cache' OPENBLAS_NUM_THREADS=1 \
  ../env/bin/python -m atlas.monuments.silage.survey
```

The default run reads one small local window per 1 km candidate cluster around the prioritized regional examples. `--all` expands the run to every candidate in `candidates.json`; it still groups sites into bounded local windows. Use `--layers` if the local layer cache is elsewhere.

For a non-home aggregate roof overlap, a later mask should follow the mapped polygon with at most a 0.35 m edge tolerance. Keep the rest of the aggregate plan. Point-only sites do not get a mask until a footprint is mapped or supported by paired surface evidence.

Run from `work/atlas` with the local environment and cache:

```sh
PATH=../env/bin:$PATH XC_CACHE='/Volumes/Scenery/Atlas/cache' OPENBLAS_NUM_THREADS=1 \
  ../env/bin/python -m atlas.monuments.silage.candidates \
  --agriculture-db '/Volumes/Scenery/Atlas/cache/roofs/agriculture/agriculture.sqlite3' \
  --towns-db '/Volumes/Scenery/Atlas/cache/towns/towns.sqlite3' \
  --houses pack/Houses \
  --out cache/monuments/silage_sites
```

The cache contains anonymous candidate geometry and an aggregate audit. Current town silo/tank footprint matches and substantial active housing roof overlaps are true exclusions. General non-home roof-plan overlap is recorded as aggregate occupancy and remains eligible for a later farm-detail mask. The pass does not infer height, terrain, exact surface, access, or road suitability.
