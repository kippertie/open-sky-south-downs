# Castle and fort fabric cache

`cache/defences/defences.sqlite3` contains curated, individual BNG geometry for
26 coastal, Solent and Welsh castle/fort anchors. The current export has 313
elements: 182 footprints and 131 alignments. Parent sites are metadata only,
except where a root geometry is itself a structure footprint or selected wall
alignment. `boundary` and `members` geometries are excluded, so the export
does not turn monument or scheduled-site envelopes into scenery.

## Reader

```python
from atlas.monuments.defences import connect, site, bbox

db = connect()  # XC_CACHE/cache/defences/defences.sqlite3
meta = site(db, "w52467063")
for item in bbox(db, (277000, 376000, 281000, 380000)):
    print(item["site_uid"], item["structural_class"], item["geometry"])
```

Coordinates and returned Shapely shapes use EPSG:27700. `bbox()` takes
`(west, south, east, north)` in metres and queries the SQLite R-tree. Each
result includes stable source `uid`, `site_uid`, `name`, `kind`, `role`,
`geometry_role`, `structural_class`, mapped height/width when present,
`condition`, raw tags, source label and geometry. Classification is a useful
rendering cue, not an archaeological interpretation. `build.py` rebuilds the
cache from the local `towns/towns.sqlite3` catalogue. Existing source geometry
is retained as-is; this export does not infer missing walls or dimensions.

## Scope and interpretation

Included anchors: Hurst, Carisbrooke, Yarmouth, Portchester, Calshot, Southsea,
Fort Nelson, Portland Castle, Brockhurst, Grange, Gomer, Purbrook, Widley,
Gilkicker, Monckton, Cumberland, Conwy Castle and town walls, Caernarfon
Castle and town walls, Harlech, Castell y Bere, Raglan, Chepstow Castle and
Chepstow Port Wall/Portwall. Corfe is not included.

For a root with a true `footprint`, that mapped structure is an element. For a
root marked `boundary` or `members`, only linked component footprints and
alignments are elements. Wall and defensive-wall alignments are centrelines;
the data do not claim a measured wall width. Tower/keep, gatehouse, building,
building-part and ruin classes follow the mapped feature type and tags. This
allows later paired CEH/Wales elevation returns to measure individual
structures by stable OSM UID without importing site polygons.

The export was checked against the local roof-outline tiles and OS OpenMap
footprint matches where present. They remain independent evidence and are not
merged into this cache: roof outlines can overlap extant structure footprints,
but have no historic attribution, and OS point-fit alternatives are too sparse
to substitute for mapped castle components. For example, sampled roof tiles
intersect the Carisbrooke, Portchester, Conwy, Caernarfon and Chepstow
footprints, while Hurst and Harlech had no roof-outline intersection in their
sampled tile. This is not evidence that those two sites lack buildings. OS
OpenMap match records align with some structures at Hurst, Carisbrooke,
Portchester and Chepstow (the Hurst match covers about 81% by the catalogue's
overlap score); these remain comparison evidence only. No such match was
recorded for the sampled principal Welsh castle components.

For context, the catalogue has 16 linked Carisbrooke components, 32 at
Portchester, 54 at Conwy Castle, 29 at Caernarfon Castle, and 20 at Chepstow.
The count reflects mapped linked features, not verified completeness. At
Conwy, multiple mapped wall fragments and towers may overlap or represent
different levels; inspect each geometry and compare with elevation before
assigning a detailed model. At Harlech and Castell y Bere, mapped coverage is
especially sparse. Avoid filling those gaps from site envelopes.

## Credits and use

The geometries/tags are derived from OpenStreetMap data through the local Atlas
town catalogue. OpenStreetMap data are © OpenStreetMap contributors and are
available under the Open Database License 1.0; attribute OpenStreetMap and
provide the applicable ODbL notice when distributing a database derived from
these geometries. The cache carries source feature UIDs to retain provenance.
Official sources listed below support identity, location, historical use and
structural context; no official map, imagery or wording is copied into the
geometry database. Roof and OS OpenMap sources are only used as cross-checks,
not as geometry inputs to this deliverable.

## Primary references

These references were used to check anchor identity and structural context.
Their descriptions are not a source for the shape coordinates.

- England's coastal castles and forts: [Hurst Castle — English Heritage](https://www.english-heritage.org.uk/visit/places/hurst-castle/), [Yarmouth Castle — English Heritage](https://www.english-heritage.org.uk/yarmouthcastle), [Portchester Castle — Historic England, NHLE 1229190](https://historicengland.org.uk/listing/the-list/list-entry/1229190?section=official-list-entry), [Calshot Castle — Historic England, scheduled monument 1014619](https://historicengland.org.uk/listing/the-list/list-entry/1014619), [Southsea Castle — Historic England, scheduled monument 1001869](https://historicengland.org.uk/listing/the-list/list-entry/1001869), [Fort Nelson — Royal Armouries](https://royalarmouries.org/fort-nelson), [Portland Castle — English Heritage](https://www.english-heritage.org.uk/visit/places/portland-castle/).
- Welsh castles and walls: [Conwy Castle — Cadw](https://cadw.gov.wales/visit/places-to-visit/castell-conwy), [Caernarfon Castle — Cadw](https://cadw.gov.wales/visit/places-to-visit/castell-caernarfon), [Caernarfon town walls and Porth Mawr Tower — Cadw](https://cadw.gov.wales/visit/places-to-visit/caernarfon-town-walls-and-porth-mawr-tower), [Harlech Castle — Cadw](https://cadw.gov.wales/visit/places-to-visit/castell-harlech), [Castell y Bere — Cadw](https://cadw.gov.wales/visit/places-to-visit/castell-y-bere), [Raglan Castle — Cadw](https://cadw.gov.wales/visit/places-to-visit/raglan-castle), [Chepstow Castle — Cadw](https://cadw.gov.wales/visit/places-to-visit/chepstow-castle), [Conwy teachers' notes — Cadw](https://cadw.gov.wales/sites/default/files/2019-05/Conwyteachersnotes_EN.pdf).
- Carisbrooke context: [Carisbrooke Castle — Historic England, NHLE 1013870](https://historicengland.org.uk/listing/the-list/list-entry/1013870/).

## Scenery interpretation

The 26 selected complexes are joined by Denbigh Castle from the local OSM
catalogue, giving 27 sites. Tower plans, alignments and walls use original
geometry fitted to the local bare earth and corresponding surface heights.
Usable survey coverage varies by location. Parapets, crenellations,
loopholes, materials and lighting are visual interpretations. A roof or a
wall may survive in the scenery after later works or erosion.

[Cadw on Conwy](https://cadw.gov.wales/visit/places-to-visit/castell-conwy)
informed the eight principal towers. The town walls continue through the
town following their mapped line. The polygonal towers at Caernarfon
include three turrets on the Eagle Tower as described in
[Cadw's guide](https://cadw.gov.wales/more-about-castell-caernarfon).
[Royal Commission record NPRN 23238](https://coflein.gov.uk/en/sites/23238)
helped distinguish a long civic wing beside the castle from a row of houses.
[Cadw's survey of industrial housing](https://cadw.gov.wales/sites/default/files/2019-05/Industrial_Housing_EN_CY_0.pdf)
and [a listed terrace](https://cadwpublic-api.azurewebsites.net/reports/listedbuilding/FullReport?id=26567&lang=en)
provide regional context for stone and slate, never exact paint colours.

At Hurst the [English Heritage description](https://www.english-heritage.org.uk/visit/places/hurst-castle/history/description/)
and [Historic England record 1015699](https://historicengland.org.uk/listing/the-list/list-entry/1015699/?section=official-list-entry)
informed the twelve-sided keep, flanking bastions, two battery wings, gun
openings, defensive platforms and lights. Gun bays and lights are
approximate and the model reflects the survey epoch, including fabric
affected by later storms. No heritage photographs, maps, plans or report
text are embedded. See the release credits for mapping and height data.
