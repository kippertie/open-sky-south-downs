# Great Britain grazing habitat and exclusions

This survey gives Open Sky Atlas local evidence about where grazing is plausible. It complements the [6 km livestock headcounts](../README.md) with separate evidence about land cover, farms, horse paddocks, and excluded land. The simulator determines field placement and checks roads, slope, current field class, trees, buildings and other local obstacles independently.

## Tile contract

The build reads the names of the field masks. It emits one `{easting}_{northing}.bin` file for each mask stem, using the same southwest origin in EPSG:27700 metres. A file is one zlib stream that expands to exactly 250,000 unsigned 8-bit values. The grid has 500 rows and 500 columns. Row 0 is south, column 0 is west, and sample centres are `(easting + 6 + 12 * column, northing + 6 + 12 * row)` in metres. Finished files are published by atomic rename. The Atlas footprint determines which parts of Britain are covered, including the northward limit of the original fields.

| Code | Meaning |
| --- | --- |
| 0 | Limited or conflicting evidence |
| 1 | Managed grass evidence |
| 2 | Rough grass or positive rough grazing evidence |
| 3 | Heath, moor, sparse grazable cover or limited opportunity |
| 4 | Mapped meadow, pasture or paddock with livestock type unspecified |
| 5 | Paddock or pasture explicitly associated with horses or other equines |
| 6 | High-confidence agricultural grass or livestock pasture evidence |
| 7 | Arable, known other crops, orchard or woodland |
| 8 | Strong exclusion including settlements, parks, sport, golf, airfield, industrial land, quarries, water, coastal margins and wetland |

Code 6 combines recent agricultural-grass mapping with qualifying land-cover or mapped field evidence. Temporary farm grass and an explicit agricultural grass crop or livestock tag can also qualify. It represents pasture for the simulation to use with its regional species estimates. Code 5 requires an equine tag within a relevant bounded use. Paddocks with no species tag use code 4. Public commons and large military training areas can support grazing. They are assessed using land cover and mapped facilities, with explicit built sites, airfields, pitches and other exclusions applied where present.

## Evidence and precedence

- CORINE and the Malek et al. grass and grazing masks provide broad habitat context. The land-cover classes are combined with ESA WorldCover 2021 at its native nominal 10 m scale. WorldCover distinguishes crops, tree cover, open grass, built-up cover and wet areas at field scale beyond CROME's England coverage. The Malek masks are sampled at 120 m and used only where land cover is consistent with grazing.
- CROME 2024 updates English crop and farm grass patterns. An explicit pasture, horse paddock or cropland polygon adds local mapped evidence. The OSM and CORINE heath information distinguishes rough grass and limited opportunities within areas that CROME classifies broadly as permanent grass.
- The national Atlas OSM land-use R-tree supplies mapped park, pitch, golf, recreation, quarry, airfield, farmyard and other built or water polygons. A supplemental survey of 49 Geofabrik PBF extracts supplies tagged pasture, crop, equine and facility evidence absent from the base classes. Ordinary OSM grass polygons also cover gardens and verges. They require corroborating rural or grass-cover evidence before contributing a grazing class.
- The Atlas OS OpenMap Local raster supplements precise shore, woodland, inland water and buildings where its 20 m source squares are available. WorldCover and the other mapped layers support areas outside those squares. Every strong exclusion wins over every grazing class. Woodland, orchards and explicit crops retain a separate non-grazing code.

The grids are 12 m samples of sources with different dates, coverage and geographic accuracy. Unmapped paddocks are common, satellite grass classes include both turf and grazed vegetation, and seasonal stocking and crop rotation can change a field after the source survey. The output is suitable as evidence for a placement model. Use the model's additional field and terrain checks for any final candidate. The field footprint is independent from the full livestock headcount grid, which includes islands beyond the current Atlas map.

## Rebuild

Run from the workspace root with `work/env/bin/python`. The parent survey directory contains `sources.json` and its `build.py --download` mode for the reusable CORINE and Malek inputs. The atlas cache supplies the existing OSM land-use index, Geofabrik extracts and CROME raster. The `worldcover.py` downloader selects the 3-degree source tiles from the block names. It caches only the map band and enforces a 10 GiB free-space floor.

```sh
export PYTHONDONTWRITEBYTECODE=1
hab_code=work/moving/atlas/activity/grazing/surveys/habitat
hab_fields=work/moving/check/grazing/fields
hab_output=work/moving/check/grazing/habitat
hab_work="$hab_output/.work"
hab_surveys=work/moving/check/grazing/surveys/raw

work/env/bin/python "$hab_code/survey_osm.py" work/moving/atlas/cache/vector "$hab_work/osm" --jobs 2
work/env/bin/python "$hab_code/worldcover.py" "$hab_fields" "$hab_work/worldcover"
work/env/bin/python "$hab_code/build.py" "$hab_fields" "$hab_output" \
  --survey-input "$hab_surveys" --supplement "$hab_work/osm" --worldcover "$hab_work/worldcover" \
  --openmap '/Volumes/Scenery/Britain/processed-280705/cover' \
  --report "$hab_code/build_report.json"
work/env/bin/python "$hab_code/validate.py" "$hab_fields" "$hab_output" \
  --build-report "$hab_code/build_report.json" --report "$hab_code/validation.json"
```

The builder reads the existing data sources and processes 18 km windows in sequence. It writes compressed blocks directly and pauses with a disk-space error before starting another window if available space is below 9.5 GiB. `--only <easting>_<northing>` restricts the build to selected fixture blocks and can be repeated. The supplemental SQLite extracts and source COGs are disposable after the national tile set passes validation.

The landmark checks exercise evidence that disagrees across sources. Lasham's grass runway is mapped as permanent grass in CROME and receives exclusion code 8 from its airfield polygon. The sampled Dartmoor heath also has permanent grass in CROME and receives rough grazing code 2. The Hampshire horse paddock at `(465584.7, 106463.0)` receives code 5 from its explicit OSM animal-keeping tag. The Chale Bay check and dry inland sample share one tile, exercising row orientation across a coastline.

## Attribution

- © OpenStreetMap contributors. Geofabrik Great Britain regional extracts, replication snapshot `2026-12-27T21:21:36Z`. The Open Database License 1.0 applies to the OSM land-use data. The Atlas uses its existing national land-use index and a supplemental extraction of mapped tags. [OpenStreetMap copyright](https://www.openstreetmap.org/copyright) · [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) · [Geofabrik extracts](https://download.geofabrik.de/europe/great-britain.html) · [OSMF attribution guidance for games and simulations](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines#Computer_games_and_simulations)
- © ESA WorldCover project 2021 / Contains modified Copernicus Sentinel data (2021) processed by ESA WorldCover consortium. Zanaga et al. (2022), *ESA WorldCover 10 m 2021 v200*, DOI `10.5281/zenodo.7254221`. CC BY 4.0. The grid resamples and combines the published classes. [WorldCover 2021 data and citations](https://esa-worldcover.org/en/data-access) · [Versioned dataset](https://doi.org/10.5281/zenodo.7254221) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
- © Rural Payments Agency copyright and/or database right 2024. All rights reserved. CROME 2024, used under the Open Government Licence. Contains OS data © Crown copyright and database right 2026. OS OpenMap Local is used under the Open Government Licence. [CROME 2024](https://environment.data.gov.uk/dataset/0903079b-35a2-47de-b805-77a0cc0c57bf) · [OS OpenMap Local](https://www.ordnancesurvey.co.uk/products/os-open-map-local) · [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/)
- Cole, B., De la Barreda, B., Hamer, A., Codd, T., Payne, M., Chan, L., Smith, G., and Balzter, H. (2021), *Corine land cover 2018 for the UK, Isle of Man, Jersey and Guernsey*, NERC EDS Environmental Information Data Centre, DOI `10.5285/084e0bc6-e67f-4dad-9de6-0c698f60e34d`. Open Government Licence. The action was carried out with funding by the European Union. [CORINE data and licence](https://catalogue.ceh.ac.uk/documents/084e0bc6-e67f-4dad-9de6-0c698f60e34d)
- Malek, Ž., Romanchuk, Z., Yashschun, O., and See, L. (2024), *Spatial distribution of cattle, sheep and goat density, and grazed areas for the European Union and the United Kingdom*, Zenodo, DOI `10.5281/zenodo.13734518`. CC BY 4.0. The grid adapts the approximately 2020 allocated grazing and Corine forage masks. [Zenodo files and licence](https://zenodo.org/records/13734518)

The build is a local survey deliverable. Keep the respective source notices with copies. The OSM-derived data and any public distribution of the combined database are subject to the requirements in the ODbL.
