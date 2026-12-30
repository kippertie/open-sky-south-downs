# Atlas surface and land use

`atlas.landuse.read(west, south, east, north)` returns the observed polygons intersecting a British National Grid rectangle in metres. The four arguments are EPSG:27700 eastings and northings. Each dictionary value is a one-dimensional NumPy object array of Shapely polygons. The reader preserves the full outlines and interior holes of matching polygons, so adjacent terrain blocks can rasterise the same shape. It omits empty categories and returns an empty dictionary for an empty result.

```python
from atlas.landuse import read

surface = read(435000, 107000, 447000, 119000)
for key in ("port", "storage", "parking", "paved", "woodland"):
    print(key, len(surface.get(key, ())))
```

The default index is `cache/landuse/landuse.sqlite3`. The reader honours `XC_CACHE` for an alternate Atlas cache root and `ATLAS_LANDUSE_DB` for a specific index. Each process and thread uses a separate read-only SQLite connection. A bounding-box index narrows the lookup before geometry is decoded. Geometry and database pages can be shared by the operating system between concurrent readers.

## Categories

| Group | Keys |
| --- | --- |
| Built areas | `industrial`, `port`, `storage`, `railway`, `commercial`, `retail`, `landfill`, `quarry`, `construction`, `military`, `power`, `residential`, `brownfield` |
| Transport and surface | `road`, `footway`, `parking`, `paved`, `airfield`, `gravel`, `earth`, `bare_rock`, `beach`, `shingle`, `sand`, `mud` |
| Mixed or cultivated uses | `sports`, `golf`, `recreation`, `pitch`, `park`, `allotments`, `garden`, `orchard`, `farmland`, `farmyard`, `grass`, `meadow`, `cemetery`, `camping` |
| Vegetation and water | `woodland`, `broadleaf`, `conifer`, `mixed_woodland`, `heath`, `scrub`, `wetland`, `marsh`, `moorland`, `water` |

Categories are independent evidence. A container terminal can be both `port` and `storage`, while a separate lot there may have `parking` and an explicit `paved` surface. A broadleaf plot appears in `woodland` and `broadleaf`. Woodland with unspecified leaves appears in `woodland`. Unspecified parking surfaces appear in `parking`. Large sites such as ports, airfields, military areas, golf courses, parks and power plants describe land use. Their interior polygons can carry finer ground and vegetation evidence. The `paved` class follows mapped hard surface tags and hardstanding. Golf bunkers without a surface tag supply sand evidence.

Mapped area ways and multipolygons provide the geometry. Closed transport centrelines, building outlines, rooftop surfaces and policy boundaries are filtered during extraction. Road and foot areas require an explicit area tag, `area:highway`, or a multipolygon. The index preserves overlapping evidence for independent uses. It reconciles repeated OSM identities across Geofabrik regions and combines duplicate normalized shapes without persisting source IDs or names in the index. An internal integer key joins the indexed boxes to the geometry.

## Regeneration and checks

Run from `work/atlas` with the Atlas Python environment.

```sh
export PYTHONDONTWRITEBYTECODE=1
../env/bin/python -m atlas.landuse.build cache/vector cache/landuse --jobs 2
../env/bin/python -m atlas.landuse.validate cache/landuse/landuse.sqlite3
```

The builder reads regional `*.osm.pbf` files. Reuse current regional extracts with `--merge-only`. Each regional extract is keyed to its PBF size and modification time, the extraction revision and the tag rules. `--region <stem>` creates a separate trial index. The production build verifies the SQLite and R-tree structures before replacing the live index.

The validator checks polygon content and bounding boxes, then reads representative windows in London, Cardiff, Southampton, Purbeck, Eryri, the Cairngorms, and several gliding fields through the public API’s query code in two independent processes. Pass `--all-polygons` to decode and validate every stored shape. Audit files alongside the index contain coverage, source timestamps, schema and validation results.

The polygons use 0.1 m BNG precision and physically clustered storage. Geometries are little-endian 2D WKB, with deflate compression on larger outlines when it saves space. The reader decodes each intersecting shape once even when several categories apply.

## Attribution

© OpenStreetMap contributors. This is an OpenStreetMap-derived database. The source regional extracts were supplied by Geofabrik and carry the [Open Database Licence 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [OpenStreetMap attribution](https://www.openstreetmap.org/copyright) · [Geofabrik Great Britain extracts](https://download.geofabrik.de/europe/great-britain.html)
