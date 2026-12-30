# Glider transport trailers

The supplement places original unmarked trailer models on reviewed parking rows in gliding club compounds. The hulls carry rounded rear loading doors, tapered noses, drawbars, wheels and light clusters. Hull geometry uses the local compartment for visibility from above. Smaller fittings enter the close compartment. Colours vary within a muted range.

The build reads existing club plans, local public mapping and paired native 1 m surface and bare-earth surveys. Low, narrow returns provide body size, orientation and ground slope. Separate raised signatures, clear ends and repeated alignments support the interpretation. The compiler takes a sparse part of each reviewed row. The recorded survey positions support the layout, while the models are generic representations.

The audit records the survey family and source files for each placement. It also records the footprint and clearance against mapped flying surfaces, roads and water. It uses the current terrain mesh for wheel contact and compares that against the paired bare-earth survey. Mapped taxi routes, apron movement areas, buildings, windsocks, ordinary vehicle parking, camping polygons and the existing club scenery are placement guards. The authored fields and Challock use their earlier models.

## Build and combine

Run from `work/atlas` with the existing Atlas survey cache and environment.

```sh
export PYTHONDONTWRITEBYTECODE=1 OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
PY=../env/bin/python
"$PY" -m atlas.monuments.trailer.mapping --jobs 2
"$PY" -m atlas.monuments.trailer.scan
"$PY" -m atlas.monuments.trailer.build
```

Use `--addition cache/monuments/trailer` in the national monument merge. The supplement has vegetation masks around the selected trailer bodies with no town UID exclusions.

A new terrain bake needs only the final build command when its paired survey inputs have stayed the same. Set `ATLAS_PACK` to the final 10 m terrain folder and supply `--native` with the final `Ridges` folder. Run the scan again when more paired native survey coverage becomes available. The build verifies that the scan and airfield audit correspond to the current club data.

| Cache file | Contents |
| --- | --- |
| `Index.bin` | Packed local and close meshes and compact vegetation masks |
| `audit.json` | Accepted parking rows, dimensions, survey credits, terrain fit, clearances and packed geometry checks |
| `scan.json` | Survey coverage and candidate returns for review |
| `mapping.json.gz` | Local OSM parking and rigging evidence |

## Source acknowledgements

- Map geometry © OpenStreetMap contributors via Geofabrik. [OpenStreetMap attribution and the Open Database Licence](https://www.openstreetmap.org/copyright)
- Contains OS data © Crown copyright and database right 2026. Contains public sector information licensed under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).
- Paired survey records identify the [UKCEH merged LiDAR](https://doi.org/10.5285/34443359-64c0-4909-9f27-bb5d47f1153f), [DataMapWales](https://datamap.gov.wales/maps/lidar-data-download/) and [Scottish Public Sector LiDAR](https://registry.opendata.aws/scottish-lidar/) inputs used for each site.
- The local evidence catalogue records the [Scottish Gliding Centre facilities](https://pilots.scottishglidingcentre.co.uk/airfieldmanual/3._portmoak_airfield_and_facilities) and [Talgarth club facilities](https://www.blackmountainsgliding.co.uk/pilot-briefing/airfield-details/) as corroborating parking context.
