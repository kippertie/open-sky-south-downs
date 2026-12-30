# National public rights-of-way supplement

This package indexes the public ROWMaps authority route files for use as a
separately supplied Atlas extra-path layer. It does not include ROWMaps basemap
content. `bbox((minx, miny, maxx, maxy))` takes EPSG:27700 metre bounds and
returns clipped BNG GeoJSON features compatible with `ExtraWays` in
`lowlevel/footways/bake.py`. Point the package at another cache with
`ATLAS_RIGHTS_DB` if needed.

Route kinds follow ROWMaps designations: footpath → kind 21, bridleway and
restricted byway → kind 22, byway → kind 23. Features are faint, with the
existing extra-path styles and nominal widths. An authority code and route
class are retained as `source`.

## Build

Run `python -m atlas.rights.acquire --jobs 2` to refresh the licensed raw
sources, then `python -m atlas.rights.build` and `python -m atlas.rights.screen`. Downloads are limited by the
acquisition script to 17 GiB total, preserving space for the indexed output.
The builder writes `cache/rights/routes.sqlite` with source routes and an RTree.
The screening pass compares each 12 km block against the existing compiled
OSM/OS path and road line layers; it retains sustained (36 m or longer) route
sections more than 10.5 m from those lines. The query API returns only these
screened sections. Exact and metre-rounded route duplicates are removed.

## Source and use limitations

Sources are ROWMaps GeoJSON files linked from the [ROWMaps authority data
index](https://www.rowmaps.com/jsons/). ROWMaps identifies its authority route
datasets as open licensed. Each included authority folder was checked for an
explicit Open Government Licence v2 or v3 statement; the source record and
embedded attribution are preserved in `cache/rights/source_credits.json`.

The [Open Government Licence v2](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/2/)
and [v3](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/)
allow commercial reuse and adaptation with attribution. Retain the specific attribution strings from `credits.md` or
`source_credits.json` with any redistributed derived routes, and do not imply
endorsement. That file also lists unsuccessful or
ineligible authorities. No source is included unless its own authority page
provides explicit OGL evidence and its route file carries an embedded
attribution statement.

These are authority/ROWMaps interpretations of definitive-map information.
They can be incomplete, out of date, or positionally approximate. They are not
legal evidence of a route's exact alignment or status. The indexed network is
intended as a low-contrast scenery aid; it should be reconciled against mapped
roads and paths before rendering, and never presented as definitive legal
mapping.
