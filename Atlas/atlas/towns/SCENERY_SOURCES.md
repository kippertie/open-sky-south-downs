# Source notes for procedural scenery

Keep the source identifiers with the inputs used for each exported piece. A build record can carry the feature UID, outline source, height source, and any documentary reference selected for an interpreted feature. A castle may use an OSM footprint and a Welsh LiDAR upper return. A bridge may combine an OSM axis, an OS alignment and a span dimension published by the owner. The source note for either feature should reflect all inputs the bake actually uses.

Record an approximation as a derived value and retain a short statement of its basis when it affects visible form. Examples include a centreline derived from an outline, a roof profile inferred from multiple cross-section cells, a point fitted to an independently mapped building, and a pylon station laid out from published span dimensions. A guessed vertical datum, unseen building section, generic roof form or undecorated solid can use a procedural default with no source claim. Keep the historic acquisition level or published height reference where it matters.

## Scene credits

| Source used | Credit and link |
| --- | --- |
| OpenStreetMap, via Geofabrik | © OpenStreetMap contributors. Link to [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright). The OpenStreetMap Foundation's [simulation attribution guidance](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines#Computer_games_and_simulations) supports a credits page or another suitable location. The OSM-derived database is subject to [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). |
| OS OpenMap Local or OS Terrain 50 | Contains OS data © Crown copyright and database right 2026. [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/) |
| UKCEH merged 1 m DTM and DSM | Barbedo et al. (2026), *Merged LiDAR based Digital Terrain Model (DTM) and Digital Surface Model (DSM) for England and Wales*, NERC EDS Environmental Information Data Centre. The source record carries the full citation and Open Government Licence v3.0. [DOI and source licence](https://doi.org/10.5285/34443359-64c0-4909-9f27-bb5d47f1153f) |
| Environment Agency surveys | Environment Agency copyright and/or database right. Preserve the date and collection in the source record. [Environment Agency survey catalogue](https://environment.data.gov.uk/DefraDataDownload/?Mode=survey) |
| Welsh Government and Natural Resources Wales DTM and DSM | Contains Welsh Government and Natural Resources Wales public sector information licensed under the Open Government Licence v3.0. [DataMapWales LiDAR catalogue](https://datamap.gov.wales/maps/lidar-data-download/) |
| Scottish surveys | Scottish Public Sector LiDAR Dataset. Retain the acquisition dataset name in the run metadata and use the date of source access in the credit. [Registry citation and terms](https://registry.opendata.aws/scottish-lidar/) |
| Direct public evidence | Name the publishing organization and link the specific document or listing stored with the derived feature. Public plans, design illustrations, reference photos and site artwork may carry terms separate from the publication text. These catalogues use selected facts such as facility identity, publicly stated spans or documented coordinates. |
| Existing Atlas placements | Carry the original placement ID and its project credit when a bake reuses authored building geometry or materials. Mapped replacements can inherit location without inheriting the existing model's style or scale. |

## Read the evidence used

- Towns. Use the feature's `source_id`, `footprint_source` and `footprint_uid`, the geometry database's `source` table and the sidecar's `survey_pair` record. The observation links to `survey_id` and returns its source family and attribution.
- Bridges. Use the geometry record's `reviewed_reference` and the `way_parts` and `os_alignment` queries. `documentary_stations` returns separately labeled placements. `deck_profile` and `support_observations` retain LiDAR layer IDs. Resolve those through `layer`.
- Gliding fields. Resolve a feature's `source_uid` through the plan's `source` reader. `site_documentation(plan, code)` returns the supplemental direct sources, and `height_source` resolves measurement layers. The local association evidence identifies when a mapped outline has documentary support or an inferred function.
