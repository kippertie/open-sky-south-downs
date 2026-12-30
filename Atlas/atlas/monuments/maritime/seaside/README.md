# Seaside pier evidence notes

`piers.py` provides a compact, importable dictionary for prominent British seaside piers. Each `geometry_ids` entry is a local OpenStreetMap feature UID (`w…` way identifier) present in `work/atlas/cache/monuments/maritime/maritime.sqlite3`. The BNG anchor is the catalogue's representative point. `mapped_extent_m` records the catalogue's minimum-rotated-rectangle long and short axes. For multi-outline complexes it is explicitly a per-feature tuple or a note. These values describe the extracted mapping geometry; they are not surveyed structure dimensions.

The notes distinguish facts stated by operator, council, heritage or engineering sources from cautious visual interpretation. Structural materials are included only where a source supports them. Ride, arcade, kiosk and building details can change; use those as dated visual cues rather than guaranteed permanence. An entry with local status `restricted` remains a mapped physical feature; in this data set that field comes from access tagging and does not indicate a copyright or data-licence restriction.

## Mapping observations

- Several areas are not a simple narrow rectangle. Brighton Palace, Hastings, Worthing, Ryde and Southend have broad heads or compound footprints. Preserve separate narrow neck and wide head geometry where the source shapes allow it.
- The Ryde polygon follows the broad head and narrow corridor. Two nearby mapped wharves lie over 330 m away and were excluded. Worthing’s lower landing stage is separate from its main deck.
- The National Heritage List point for [South Parade Pier](https://historicengland.org.uk/listing/the-list/list-entry/1387214) lies inside named way w29902918. The nine grouped arms around 462300, 99500 serve Gosport marinas.
- The list point for [Yarmouth Pier](https://historicengland.org.uk/listing/the-list/list-entry/1220794) lies inside way w532920591 at the seaward edge of town. Ways w523757159 and w523757163 are separate pontoons south of the harbour.
- Shanklin Pier is historical only: the 1987 storm destroyed it and it was demolished in 1993. No current pier deck UID is supplied.
- Brighton West Pier is also historical-only: the local ID is a partial ruin outline, not a functioning full deck, and the remaining structure is changing. It is separated from Brighton Palace Pier.

## Attribution and source handling

The geometry IDs and local mapped extents derive from OpenStreetMap extracts. Credit: © OpenStreetMap contributors, available under the Open Database Licence (ODbL) 1.0. See [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright) and the project maritime [source metadata](../README.md). The dictionary contains no copied geometry or images.

Source URLs point to public factual references: Historic England/Cadw/Coflein records, council/heritage sources, operators, engineering institutions and established pier-history organisations. The notes paraphrase physical facts and record where details are uncertain; they do not reproduce source text, images, plans or databases. Source-page copyright or licence terms remain with their publishers and are not asserted as open by this audit.

## Interface

```python
from atlas.monuments.maritime.seaside.piers import HISTORIC_ONLY, PIERS

brighton = PIERS["brighton_palace"]
brighton["geometry_ids"]  # ("w3451897",)
```

No shared cache, existing maritime module, renderer or application files were changed for this supplement.
