# Scottish lidar cache

The Scottish Remote Sensing Portal publishes these digital terrain models (DTM, ground elevation) and digital surface models (DSM, elevation including surface features). JNCC maintains the public GeoTIFF archive in the AWS Registry of Open Data. The terrain and surface collections used here are available under the Open Government Licence v3. [Scottish Remote Sensing Portal](https://remotesensingdata.gov.scot/about) · [AWS registry and access instructions](https://registry.opendata.aws/scottish-lidar/) · [Open Government Licence v3](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/)

## Rebuild

Run with Python, NumPy, Rasterio, Shapely and curl. Set `SCOTLAND_CACHE` to a directory with space for the rasters and temporary transfers.

```sh
python atlas/scotland/inventory.py "$SCOTLAND_CACHE/inventory.csv"
python atlas/scotland/collect.py "$SCOTLAND_CACHE" --jobs 4
python atlas/scotland/audit.py "$SCOTLAND_CACHE" --headers
```

To promote selected ridge areas from 4 m data to original survey spacing after the compact cache is ready, generate the source list with `python atlas/scotland/native_infill.py "$SCOTLAND_CACHE" --gb 15`. Then run `collect.py` on the same cache with `--modes native --native-keys "$SCOTLAND_CACHE/native-infill-keys.txt" --native-gb 15 --gb 100`. The selection favours actual 4 m valid samples still outside the native footprint and acquires each survey's ground and surface pair where both products are available.

`inventory.csv` records published S3 keys, modification dates, ETags, object sizes, nominal grid squares and native cell sizes. The grid in the filename locates the survey tile approximately. Read the TIFF header or `footprints.json` for the actual bounds. Native transfers resume from partial files and completed raster records survive restarts. The collector validates source size and whole-file ETag when S3 supplies a simple MD5 ETag. It checks the CRS, band, resolution and data ranges and reads every block of the native rasters before publishing.

The default selection uses up to 20 GB for native raster candidates near priority centres and limits the indexed cache to 55 GB including compact rasters. The atlas build uses `--gb 100` for the broad pass. Each native file's source georeferencing and mask are preserved. The broad cache prioritises Deeside, Speyside, the Ochils, Highland Perthshire, Lochaber and the Great Glen. It uses published overviews when available and stages the source TIFF briefly when it has no suitable overview. The conversion uses nodata-aware averaging into 4 m cells, masks verified out-of-range values before averaging when needed, and writes lossless Zstandard GeoTIFFs. The collector publishes the validated footprint index periodically while work is in progress. Run one collector per cache directory.

HES project data with ambiguous or non-commercial terms, Phase 2 LAZ point clouds and third-party orthophotography are excluded. Phase 2 DTM and DSM are covered by the raster licence. The audited local areas use public gliding field locations for Portmoak, Aboyne, Feshiebridge, Easterton, Balado and Falgunzeon. [Portmoak](https://pilots.scottishglidingcentre.co.uk/airfieldmanual/3._portmoak_airfield_and_facilities) · [Aboyne](https://bgaladder.net/Turnpoints) · [Feshiebridge](https://www.gliding.org/visiting-pilots) · [Easterton](https://ourairports.com/airports/GB-0441/) · [Balado and Falgunzeon](https://www.laasdata.com/uploads/The-LAAS-British-Isles-Airfield-Guide.pdf#page=37)

## Input format

Each record in `footprints.json` describes one usable TIFF. `path` is relative to the cache root. `dataset` names the acquisition collection, `kind` is `dtm` or `dsm`, `bounds` gives west, south, east, north in metres on British National Grid (EPSG:27700), and `shape` gives rows, columns. `metre` is the actual horizontal cell spacing and `native_metre` is the nominal original spacing. Each TIFF has a single float32 band of heights in metres. `coverage` is the proportion of valid pixels within the bounding rectangle. Read the TIFF's nodata value and mask before using individual cells.

Use the same survey for terrain and surface when computing height above ground. Pair by dataset, source grid reference (the basename segment up to the first underscore) and native resolution. DTM and DSM may each omit different pixels, so intersect their valid masks. Read actual projections and transforms when registering older TIFFs. Use the fallback terrain where the Scottish survey mask has gaps.

The audit checks indexed files and estimates coverage inside each priority radius at 25 m spacing using TIFF masks. It reports coverage from any DTM, coverage from native DTM around 1 m or finer, and coverage from paired DTM and DSM. Point readings and coverage circles are independent. Pass `--countries` with the ONS 2024 countries GeoJSON in EPSG:27700 to measure coverage inside Scotland at 100 m spacing, including within 12 km of the broad scenery corridors. The national results give the distinct areas supported by native DTM and only by 4 m DTM.

## Upland fallback

```sh
python atlas/scotland/mountain_surface.py "$SCOTLAND_CACHE" "$COUNTRIES_GEOJSON" "$OS_TERRAIN_50_NPY"
```

The optional `mountain/footprints.json` indexes nine satellite-derived surface rasters covering the Cairngorms, Lochaber and the Great Glen, the eastern, central and northwest Highlands, the west coast and islands, the Outer Hebrides, the Southern Uplands, and the Scottish Cheviots. The surfaces use 30 m British National Grid cells and EGM2008-referenced heights. Coverage follows the ONS Scottish country boundary, starts at 350 m on the existing OS Terrain 50 grid, and retains heights within 20 m of that reference. Overlapping rasters contain identical values at shared valid cells. Open upland cells can use the smaller-scale relief signal while OS Terrain 50 provides the vertical reference. The index records comparisons against OS Terrain 50 for pixels above 450 m.

The Copernicus WorldDEM-30 attribution is in each GeoTIFF's tags. The Copernicus licence includes acknowledgement and public-distribution notice terms. The ONS boundary and OS Terrain 50 are Open Government Licence v3 data © Crown copyright and database right. [Copernicus DEM licence and source](https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM) · [AWS access](https://registry.opendata.aws/copernicus-dem/) · [OS Terrain 50](https://www.ordnancesurvey.co.uk/products/os-terrain-50)

## Attribution

Use the relevant credit alongside the Open Government Licence v3 link. The collection was accessed on 29 December 2026 from the [Scottish Public Sector LiDAR Dataset](https://registry.opendata.aws/scottish-lidar/).

| Collection | Product | Attribution and source |
| --- | --- | --- |
| Land LiDAR Programme | DTM | Crown copyright Scottish Government © Crown copyright and database right (2025). [DTM catalogue](https://www.data.gov.uk/dataset/3b97cedc-bd0e-4602-bf6a-dadae3c5b54d/scottish-land-lidar-programme-2025-capture-dtm) |
| Land LiDAR Programme | DSM | Crown copyright Scottish Government © Crown copyright and database right (2026). [DSM catalogue](https://www.data.gov.uk/dataset/6aeba1a0-22a0-446a-b566-bb8da94bb718/scottish-land-lidar-programme-dsm) |
| Scottish Coastal LiDAR Survey 2026 | DTM and DSM | Crown copyright Scottish Government © Crown copyright and database right (2026). [DTM catalogue](https://www.data.gov.uk/dataset/5e76e958-8483-4a1c-b7ed-9ddae53627d6/scottish-coastal-lidar-survey-2026-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/cb46e1cc-b100-43b7-84c3-e797a4ff1dad/scottish-coastal-lidar-survey-2026-dsm) |
| Phase 6 | DTM | Crown copyright Scottish Government and Fugro (2022). [DTM catalogue](https://www.data.gov.uk/dataset/3f2900f6-46bd-4769-911c-135b39b6a8a2/lidar-for-scotland-phase-6-dtm) |
| Phase 6 | DSM | Crown copyright Scottish Government and Fugro (2020). [DSM catalogue](https://www.data.gov.uk/dataset/31c8c4f9-1227-4de6-a440-db2c13e416ae/lidar-for-scotland-phase-6-dsm) |
| Phase 5 | DTM | Crown copyright Scottish Government and Fugro (2021). [DTM catalogue](https://www.data.gov.uk/dataset/78daa005-99d9-4f9f-ac0a-29dd52c59d66/lidar-for-scotland-phase-5-dtm) |
| Phase 5 | DSM | Crown copyright Scottish Government and Fugro (2020). [DSM catalogue](https://www.data.gov.uk/dataset/064854dd-f237-4633-8b83-c419c9c34777/lidar-for-scotland-phase-5-dsm) |
| Phase 4 | DTM and DSM | Crown copyright Scottish Government and Fugro (2020). [DTM catalogue](https://www.data.gov.uk/dataset/c55d7eb9-2222-4804-827a-b00a9d0565c3/lidar-for-scotland-phase-4-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/d3d8c718-6729-46d5-b760-f73901ff346f/lidar-for-scotland-phase-4-dsm) |
| Phase 3 | DTM and DSM | Crown copyright Scottish Government, SEPA and Fugro (2020). [DTM catalogue](https://www.data.gov.uk/dataset/f5055655-3b61-4767-9796-ab80f53909fb/lidar-for-scotland-phase-3-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/b9ff4967-1b8c-4f56-89b0-c9fde0c47818/lidar-for-scotland-phase-3-dsm) |
| Phase 2 | DTM and DSM | Copyright Scottish Government and SEPA (2014). [DTM catalogue](https://www.data.gov.uk/dataset/98ea775e-ca28-4378-b6ab-bd6f70511da2/lidar-for-scotland-phase-2-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/47995ec1-23aa-4be2-a995-290dbb85ae2e/lidar-for-scotland-phase-2-dsm) |
| Phase 1 | DTM and DSM | Crown copyright Scottish Government, SEPA and Scottish Water (2012). [DTM catalogue](https://www.data.gov.uk/dataset/a4411d01-c95d-44d5-9db0-db8c2b94bc5a/lidar-for-scotland-phase-1-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/148a9089-a53f-4ebb-9897-4d212a72063e/lidar-for-scotland-phase-i-dsm) |
| Orkney 2023 | DTM and DSM | Crown copyright Orkney Islands Council © Crown copyright and database right (2023). [DTM catalogue](https://www.data.gov.uk/dataset/fac2f2c4-047e-42e2-a332-add5633a7997/lidar-for-orkney-islands-council-2023-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/1157649d-52c2-4095-b668-305e88574032/lidar-for-orkney-islands-council-2023-dsm) |
| Outer Hebrides 2019 | DTM and DSM | © SEPA (2019). [DTM catalogue](https://www.data.gov.uk/dataset/5bee9567-868a-463c-b1c5-a9be2e5b3a1f/lidar-for-outer-hebrides-2019-25cm-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/f6cb4ffb-1a20-4e3f-a684-77d635938ed1/lidar-for-outer-hebrides-2019-25cm-dsm) |
| Luing | DTM and DSM | Crown copyright Scottish Government, Luing History Group and Fugro (2021). [DTM catalogue](https://www.data.gov.uk/dataset/b3157504-3590-48b8-9241-8d17e35217b4/lidar-for-luing-dtm) · [DSM catalogue](https://www.data.gov.uk/dataset/8712d2a5-f14d-4d97-a282-a1d349f41b76/lidar-for-luing-dsm) |
