# Vernacular material evidence

This supplement collects documented regional and settlement-level cues for domestic walls and roof coverings. It is meant to inform a renderer’s regional prior. It does not label individual buildings, report prevalence percentages, or assert that a whole village has one uniform finish. Each settlement point comes from the existing OSM-derived town catalogue; `radius_m` is a small review hint around the settlement centre, not a measured conservation-area boundary.

The data lives in [`cues.py`](cues.py). Each record gives the catalogue `uid`, BNG centre in metres, radius, wall and roof codes, a confidence/scope label, and a reference to a short source paraphrase and public URL. The paraphrases are original summaries, not copied source text. No source images or raw extracts are stored.

## Code vocabulary

Walls: `brick`, `flint`, `chalk_clunch`, `limestone`, `cotswold_limestone`, `sandstone`, `purbeck_stone`, `local_stone`, `timber_frame`, `weatherboard`, `render`, `limewash`, `tile_hanging`, `cob`.

Roofs: `plain_clay_tile`, `kent_peg_tile`, `pantile`, `natural_slate`, `stone_slate`, `thatch`, `mixed_roofing`.

An empty material list means the referenced evidence did not support a useful cue. Source scopes distinguish a local conservation-area appraisal from a parish or wider landscape description. `regional`, `regional-geology`, and `national-regional` entries are weak priors and should be weighted accordingly. A material named as rare or historic in a source is explained in that source’s note rather than implied to be common by the code list.

## Evidence coverage and attribution

The 52 settlement points span East Hampshire and the Meon valley, Andover, the South Downs, Kennet/North Wessex Downs, Cotswolds, Kent, Chilterns, Isle of Wight, Jurassic coast, Llŷn, Bannau Brycheiniog, North York Moors, Peak District, Aboyne and Kinnesswood. There are 38 referenced public sources. Every source has an organisation, URL, scope and paraphrase in `SOURCES`; the dates below are the publication/adoption years when identified from the document or landing page. “Undated” means the consulted page did not clearly state one.

| Source | Publisher / attribution | Date |
| --- | --- | --- |
| Lasham/Downland Mosaic Landscape Character Type 2 | East Hampshire District Council | 2024 |
| Bentworth Conservation Area | East Hampshire District Council | undated (legacy appraisal) |
| East Hampshire settlement character evidence, including Medstead | East Hampshire District Council | circa 2006 |
| Cheriton technical assessment | Winchester City Council | 1998 |
| New Alresford technical assessment | Winchester City Council | 2002, updated technical sections consulted |
| Andover Conservation Area Appraisal and Management Plan | Test Valley Borough Council | 2021 |
| Winchester landscape character assessment | Winchester City Council | 2022 |
| East Meon Conservation Area appraisal / pattern book | South Downs National Park Authority | 2015 |
| Exton Conservation Area appraisal | South Downs National Park Authority | 2019 |
| Alfriston Conservation Area appraisal | South Downs National Park Authority | 2015 |
| South Downs National Character Area profile | Natural England | undated online profile |
| Bibury Conservation Area Statement | Cotswold District Council | 1998 |
| Broadway Conservation Area appraisal | Wychavon District Council | 2007 |
| Chipping Campden Neighbourhood Plan design guide | Chipping Campden Neighbourhood Plan / AECOM, published by Cotswold District Council | 2024 |
| Burford High Street heritage assessment | West Oxfordshire District Council planning record / Walsingham Planning | 2024 |
| Painswick heritage assessment and conservation-area context | Stroud District Council planning record / HCUK Group | 2021 |
| Wye design and access material | Ashford Borough Council | 2018/19 |
| Cellar Hill and Greenstreet appraisal | Swale Borough Council | 2024 |
| Lambourn Parish Character Appraisal | Lambourn Parish Council | 2024 |
| North Wessex Downs Integrated Landscape Character Assessment | North Wessex Downs AONB / West Berkshire Council | 2002 |
| Goring Conservation Area appraisal | South Oxfordshire District Council | 2026 |
| Streatley Conservation Area appraisal | West Berkshire Council | 2010 |
| Chilterns Management Plan | Chilterns Conservation Board | 2019–2024 |
| Isle of Wight historic environment overview | Isle of Wight National Landscape | undated online page |
| Godshill Parish Supplementary Planning Document | Isle of Wight Council | 2025 draft material |
| Dorset geology and building-stone overview | Dorset Dry Stone Walling Association | undated online page |
| Burton Bradstock building-stone account | Burton Bradstock Heritage Group | undated online page |
| Isle of Wight geology memoir | British Geological Survey | 2011 |
| Talgarth Conservation Area appraisal | Bannau Brycheiniog National Park Authority | 2015 |
| Hay-on-Wye appraisal review | Bannau Brycheiniog National Park Authority | 2015-era review |
| Crickhowell Conservation Area appraisal | Bannau Brycheiniog National Park Authority | adopted 2020 |
| Llŷn AONB Management Plan | Gwynedd Council | 2014/15 plan |
| Aboyne Castle Park masterplan and local cottage listing | Aberdeenshire Council; Historic Environment Scotland | 2014; listing record |
| Kinnesswood Conservation Area Appraisal | Portmoak Community Council | undated online copy |
| North York Moors Landscape Character Assessment update | North York Moors National Park Authority | 2021 |
| North York Moors Design Guide, Part 2 | North York Moors National Park Authority | 2009 |
| Dunstable Conservation Area appraisal | Central Bedfordshire Council | 2010 |
| Peak District National Park Design Guide | Peak District National Park Authority | 2007 edition consulted |

## Validation

Run from `work/atlas` (the second form also checks each UID and BNG point against the read-only town catalogue):

```sh
../env/bin/python -c 'from atlas.houses.vernacular import CUES, validate; print(len(CUES), validate())'
../env/bin/python -c 'from atlas.houses.vernacular import validate; print(validate("cache/towns/towns.sqlite3"))'
```

On 2026-12-29, validation returned 52 entries and no schema/duplicate errors. The database-aware form confirmed every UID exists and its stored BNG centre matches this supplement. Source completeness and allowed code lists are checked by `validate()`.

## Limits

Historic cores and designated areas can differ sharply from later estates around the edge of a settlement. Most records describe historic or conservation-area fabric; they should not be spread uniformly over a large place polygon. The Llŷn entry is regional context; the North York Moors, Peak District, Isle of Wight, Dorset stone and South Downs entries likewise require local weighting. No quantitative house counts were inferred from qualitative sources.
