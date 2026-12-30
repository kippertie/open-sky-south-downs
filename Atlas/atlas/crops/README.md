# CROME crop raster

`rasterize.py` converts the Rural Payments Agency's CROME 2024 polygon cells
into a compact, class-coded raster for the Atlas scenery cache. It uses the
source GeoPackage directly and processes one bounded spatial window at a time.

## Product

The default output grid is British National Grid (EPSG:27700), with 20 m square
pixels, an origin at (0, 700,000), and bounds (0, 0) to (700,000, 700,000). Its
dimensions are 35,000 by 35,000 pixels. The tiled DEFLATE GeoTIFF stores one
unsigned byte per pixel and uses sparse blocks. Raster value 0 means there is
no CROME cell at that pixel; values 1–17 follow the legend below. Every class
pixel is assigned from the source polygon containing its pixel centre. The
20 m output is an aggregation of CROME's 4,156 m² hexagonal cells, so it should
not be interpreted as a field boundary product.

| ID | Class | Source examples |
| ---: | --- | --- |
| 0 | No CROME coverage | Pixel centre outside classified cells |
| 1 | Wheat | Spring and winter wheat |
| 2 | Other cereals | Barley, oats, rye, triticale and related cereals |
| 3 | Oilseed and mustard crops | Oilseed, linseed, borage and mustard |
| 4 | Maize | Maize |
| 5 | Potatoes | Potato |
| 6 | Beet and other roots | Beet, carrot, onions, parsnips, turnip and radish |
| 7 | Legumes and clover | Field beans, peas, beans, lupins, clover and related crops |
| 8 | Fruit and perennial crops | Perennial crops and strawberries |
| 9 | Vegetables and horticulture | Vegetables, flowers, nursery crops and protected horticulture |
| 10 | Other arable, mixed and cover crops | Mixed crop groups, cover crops, other arable and unknown/mixed vegetation |
| 11 | Permanent grass | Grass |
| 12 | Temporary grass | Temporary grassland |
| 13 | Fallow | Fallow land |
| 14 | Heath and bracken | Heathland and bracken |
| 15 | Trees, scrub and short rotation coppice | Woody vegetation and short rotation coppice |
| 16 | Water | Water |
| 17 | Non-agricultural and built land | Non-vegetated/sparsely vegetated land and agricultural buildings |

All CROME 2024 LUCode values are mapped in `rasterize.py`. A previously unseen
code is retained in class 10 and listed in the generated JSON report, so the
build remains complete while exposing changes to the official lookup.

## Build

```sh
work/env/bin/python work/atlas/atlas/crops/rasterize.py \
  "/Volumes/Scenery/Atlas/cache/agriculture/Crop_Map_of_England_CROME_2024.gpkg" \
  "/Volumes/Scenery/Atlas/cache/agriculture/Crops.tif"
```

Optional `--resolution`, `--extent XMIN YMIN XMAX YMAX`, and `--tile-pixels`
arguments change the grid or processing window. Extent dimensions must be
divisible by resolution. The script discovers the single GeoPackage layer
containing `LUCODE`, checks its advertised CRS, writes per-class pixel counts
into `Crops.json` and the TIFF metadata, and prints progress and coverage.
The window default is 28 km square (about 2 MB output array and a local set of
source features per iteration); memory use is bounded by this window rather
than by the whole national dataset.

## Source, licence and attribution

Source: [Crop Map of England (CROME) 2024](https://environment.data.gov.uk/dataset/0903079b-35a2-47de-b805-77a0cc0c57bf),
published by the Rural Payments Agency. The source is supplied in EPSG:27700
and consists of about 32 million classified hexagonal cells. CROME derives
classes from Sentinel satellite imagery and validates them against survey
observations. This Atlas raster is a lower-resolution aggregation for scenery
rendering, not an authoritative land-use record.

Reuse is under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).
Required source attribution: **© Rural Payments Agency copyright and/or
database right 2024. All rights reserved.** The source dataset page also
provides the licence and attribution statement.

## Sanity checks

The build verifies source layer selection and CRS, counts every output pixel
as covered or uncovered, reports class totals and unmapped source codes, and
stores the grid dimensions and extent. After generation, inspect the report
and verify raster metadata with Rasterio; the expected grid is 35,000 × 35,000,
20 m, EPSG:27700, nodata 0. England-wide coverage should be far below 100%
because the required raster bounds include sea and large areas outside
England; inspect class coverage and representative agricultural locations as
well as the overall percentage.

## Per-field labels

`parcels.py` exposes `classify(polygons)`, accepting an iterable of uncut
Shapely Polygon/MultiPolygon fields in EPSG:27700. It returns `(labels,
confidence)`, parallel 1-D uint8 arrays in input order. Label IDs use the
legend above; 0 means the field has no classified CROME coverage. Confidence
ranges from 0 to 255.

Each field gets one class from the weighted majority of raster pixel centres
inside its interior. Pixels at least 20 m inside the field receive three times
the weight of border pixels. Confidence combines class purity, classified
coverage, and the number of CROME cell equivalents represented by the sampled
area; plots below roughly 5 hectares therefore receive less confidence even
when their pixels agree. The result is field-level and avoids exposing the
source hexagonal mosaic as visible scenery texture. Geometry digests use
stable little-endian 2D WKB, so the same uncut field in neighbouring blocks
returns the same class and confidence. Shared results are cached in a
versioned SQLite file beside `Crops.tif`; its size is capped below 4 GiB.
