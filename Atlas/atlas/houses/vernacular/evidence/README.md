# Offline roof evidence shortlist

All coordinates are British National Grid metres (EPSG:27700). These are renderer test locations only; the surrounding OSM geometry, identifiers, addresses and names of residents are not included.

## Thatched roofs

`survey.py` lists eight residential source examples carrying the cached OSM `roof:material=thatch` / `thatched` code (`cover=3`). The regional `.bld` scan found 139 unique residential tagged outlines in Dorset, Isle of Wight, Hampshire, West Sussex, Wiltshire, Kent, Gloucestershire, Berkshire, Oxfordshire, Wales and East Sussex. The first six examples also have `cover=3` in the available stage preview files. The stage contains 120 such roof-bay records in 11 preview tiles; roof-bay records can be splits of one source building and must not be read as a building count. Lyme Regis examples are in the source cache but their preview tile is absent, so survival cannot be assessed there.

## Terraced housing

`survey.py` lists seven grouped test areas with explicit `building=terrace` footprints. Each qualifying footprint has area at least 180 m², long dimension at least 22 m and aspect ratio at least 2.2. The listed group is a connected component using a 130 m neighbour radius; `footprints` counts qualifying outlines and `spread_m` is its east/north bounding span. `median_axis_deg` is the median long-axis angle counter-clockwise from BNG east, modulo 180. Use the count and footprint extent to target views; they are not a census of housing in the named settlement.

## Method and limits

Read-only inputs were the cached county `.bld` files used by `atlas.houses.read_roofs.read` and existing stage previews under `cache/../stage/Houses`. Adjacent tile duplicates were removed by exact polygon WKB for aggregate counts. Orientation comes from each outline's minimum rotated rectangle. Stage survival means a nearby preview record retains cover code 3; roof fitting may split outlines. No raw PBF was processed, downloaded or copied.

Data source: © OpenStreetMap contributors, ODbL 1.0; see https://www.openstreetmap.org/copyright. This small curated coordinate/measurement summary is derived from that data, not a redistribution of the source extracts. BNG uses the project’s existing OSM-to-EPSG:27700 transformation.

Run `survey.validate()` to check duplicate centres and coordinate range. This module does not import or affect the renderer.
