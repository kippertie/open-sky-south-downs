# Historic village-space cues

`cues.py` adds concise factual visual cues to selected features from
`atlas.monuments.greens.read`. Look up the returned `uid` in `OBJECTS`; use the
reader's geometry as the placement or ground outline. Point records do not
imply a measured footprint. No inscriptions, names, images or copied plans are
included.

The selection covers Corfe Castle's central cross and churchyard, East Meon,
Lasham, and ten additional gliding-area towns and villages: Stow-on-the-Wold,
Chipping Campden, Painswick, Ditchling, Bourton-on-the-Water, Midhurst,
Burford, Steyning, West Meon and Selborne. Mapped area measurements in the
dictionary describe the source footprint, not a building's dimensions.

## Street furniture notes

The K6 entry is a square cast-iron kiosk with a domed roof, margin glazing and
unperforated crown panels. The familiar pillar-box family is an upright
cylinder with a projecting rounded cap and a front slot, but historical types
and details vary; only add the family-level red cue when no local colour is
recorded. A lychgate is generally an open timber-framed entrance shelter under
a gabled roof, often on masonry sill walls and sometimes with timber gates.
These are broad family cues, not a claim that every mapped object has the same
construction. No dimensions are assumed.

## Source and attribution notes

Primary factual form references are listed in `SOURCES` in `cues.py`. Historic
England's National Heritage List pages are available under the Open Government
Licence v3.0, excluding supplied maps and third-party material. The small
descriptions here are original paraphrases of physical form only. War
Memorials Online is used for Burford's monument form and location; no
contributor images or inscription data are used.

The local coordinates, UIDs and geometries come from the existing Greens index
and its cached OpenStreetMap/Geofabrik extracts. Retain the existing
`© OpenStreetMap contributors` attribution and ODbL 1.0 notice when reusing
those derived geometries. This folder adds no geometry or new external data.

## Important limits

* The listed dimensions for Stow's cross describe parts of the monument only.
* Corfe's churchyard and other churchyard polygons are ground context, not
  grave, tomb or path inventories.
* Kiosk and post-box point records without source measurements should use a
  restrained generic scale. A tagged post-box mount does not establish its
  historical type, royal cypher, material or current colour.
* No lychgate is added as a keyed object because none was selected for this
  compact pass; the generic note is based on the linked listed example and
  Historic England's conservation guidance.
