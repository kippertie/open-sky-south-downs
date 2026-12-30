# City landmark supplement

Build with `python -um atlas.monuments.city.build` from `work/atlas`. It writes
`cache/monuments/city/Index.bin`, `exclude.json`, and `audit.json`. The index is
the existing `OSPLCE01` format and can be passed as the Atlas monument
`--addition`. The audit records each source UID, mapped/observed/fallback height
basis, feature counts and triangles by LOD. `exclude.json` is the sorted set of
catalogue UIDs modelled here, including linked stand/building-part members, so
the same objects can be omitted from general civic generation.

## Models and current evidence

The supplement has 24 named landmarks and one four-crane port group. It covers
Portsmouth and Southampton, Bristol, Cardiff, Reading, Oxford, London and
Manchester. It includes the Spinnaker Tower, major stadia and civic landmarks,
the Wales Millennium Centre, the principal London skyline towers, Battersea
Power Station, and major Manchester skyline elements. No church, cathedral,
lighthouse, ruin, fort or bridge model is added. The former Didcot Power
Station stacks are excluded because they no longer exist.

Building plans and parts come from the local EPSG:27700 town catalogue. Stadium
models use the separately mapped grandstand/stand footprints around the pitch,
never the parent stadium site envelope. The Principality Stadium keeps only its
four full stand footprints, uses a thin canopy surface with oriented trusses,
and adds four 90 m masts from the venue's published facts. The canopy top is a
54 m scenery estimate; only the mast height is directly published. Its mapped geometry
contains several small ancillary stadium polygons; these are omitted from the
stadium shell so they cannot become false full-height wings. Other stadium
canopies are thin roof sheets as well. High-rise parts retain their mapped
relative heights, floor breaks and outlines. For selected free-standing
buildings, the builder uses a paired footprint observation when available,
otherwise a mapped height or a declared bounded scenery estimate. The signed
ground elevation is sampled from local 5 m DTM tiles where they exist; missing
tiles use the city-level fallback datum listed in `build.py`. These fallback
elevations and any estimated landmark heights are scenery approximations and
should be replaced or refined when the next CEH/Wales surfaces arrive.

Spinnaker Tower uses its catalogue footprint and mapped 170 m height with an
authored open sail-and-mast form. Battersea uses its mapped boiler-house parts
and four chimney positions, with extant chimney tops at approximately 101 m.
The Gherkin has a custom narrowing-glass shell; the Wales Millennium Centre has
an authored curved inverted-hull roof; the London Aquatics Centre has a single
wave roof. Principality Stadium's component shapes leave the pitch open. The
remaining stadia use individual stands and canopies. All custom meshes and
colour choices are original procedural geometry; no reference images, textures
or copied text are included.

The four Southampton crane forms sit on the mapped quay edge, face the adjacent
water and use the Port Users Guide's 63.78 m jib height above quay and 77 m
outreach. The operational report describes nearly 150 m as overall height in
the delivery/erection programme; the model does not use that temporary figure
for in-service cranes. Rail frames follow the quay, with the booms oriented
over water. A procedural yard adds roughly 900 varied 20 ft and 40 ft
container-stack silhouettes on the inland side. Candidate boxes are checked
against the local OpenStreetMap and OS OpenMap Local water, road, woodland and
building geometry, and a tree clearance mask covers the bounded terminal yard.
Yard positions and stack layouts are scenery approximations rather than
individual container survey records. This port pass uses local mapped water
edges and terminal location evidence, not copied imagery.

## Avoidance of other models and roof masks

Before export, root and linked component `prior_placements` were checked. The
Wills Memorial Tower and Radcliffe Camera were omitted because the local
catalogue already records bespoke placement work for them. Roots plus all
linked member UIDs are listed in `exclude.json`. Each generated building or
stadium component also adds roof/tree clearance forms to the monument index;
the crane group adds swept tall-object clearance forms. This lets the scenery
bake suppress conflicting generic roofs around the authored structures.

Rebuild after a new terrain/height phase by running the same command. The
builder reads the current town and height catalogues each time; no cache table
or app source is edited by this package.

## Credits and licensing

Geometry and OSM tags are derived from OpenStreetMap contributor data through
the Atlas town catalogue. Source OSM feature UIDs are retained in `exclude.json`
and `audit.json`. Credit OpenStreetMap contributors and provide the ODbL 1.0
notice when distributing a database derived from the OSM footprints. The city
builder adds authored forms on top of those outlines. OS Terrain/CEH height
surfaces, where used, remain part of their existing Atlas data path and are not
repackaged in this supplement.

- OpenStreetMap attribution and licence: [openstreetmap.org/copyright](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- Ordnance Survey/Open Government Licence credit for the separate local OS layers: [OGL v3](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).

## Public primary references

References check the landmark identity, current use and structural form; the
coordinate geometry is derived from the local catalogue.

- [Spinnaker Tower: history and construction](https://spinnakertower.co.uk/about/history-and-construction/) and [Portsmouth City Council tall-building study](https://www.portsmouth.gov.uk/wp-content/uploads/2020/08/development-and-planning-buildings-tall-buildings-study_compressed.pdf).
- [Portsmouth Guildhall history](https://www.portsmouth.gov.uk/services/council-and-democracy/your-city/portsmouth-guildhall) and [Southampton Civic Centre, Historic England NHLE 1092036](https://historicengland.org.uk/listing/the-list/list-entry/1092036?section=official-list-entry).
- Southampton port: [DP World crane investment](https://www.dpworld.com/en/news/europe-s-largest-quay-cranes-arrive-at-dp-world-southampton) (2026), [DP World terminal facts](https://www.dpworld.com/en/ports-terminals/united-kingdom/southampton/infrastructure-facts), and [Southampton Port Users Information and Navigation Guidelines](https://www.southamptonvts.co.uk/media/l0plklpj/southampton-port-users-information-and-navigation-guidelines-nov.pdf).
- [Cardiff City Hall](https://www.cardiff.gov.uk/ENG/visiting/attractions/city-hall/Pages/default.aspx), [Principality Stadium facts and figures](https://www.principalitystadium.wales/information/facts-and-figures/), [Wales Millennium Centre](https://www.wmc.org.uk/en/about-us/our-building), and [Cardiff City Stadium](https://www.cardiffcityfc.co.uk/stadium).
- Bristol: [Bristol City Hall](https://www.bristol.gov.uk/residents/council-and-mayor/bristol-city-hall) and [Bristol Beacon](https://www.bristolbeacon.org/about/).
- [Reading Town Hall](https://whatsonreading.com/venues/reading-town-hall/about-us) and [The Shard: official facts](https://www.the-shard.com/about/).
- London skyline: [One Canada Square — Pelli Clarke & Partners](https://pcparch.com/work/one-canada-square-and-docklands-light-railway-station), [30 St Mary Axe — City of London](https://www.cityoflondon.gov.uk/things-to-do/architecture/modern-architecture/30-st-mary-axe-the-gherkin), [BT Tower — Historic England NHLE 1350342](https://historicengland.org.uk/listing/the-list/list-entry/1350342), and [Battersea Power Station heritage/history](https://batterseapowerstation.co.uk/about/heritage-history/).
- Stadia and Manchester: [London Stadium](https://www.london-stadium.com/), [London Aquatics Centre](https://www.londonaquaticscentre.org/), [Beetham Tower — SimpsonHaugh](https://www.simpsonhaugh.com/index.php/projects/beetham-hilton-tower), [Etihad Stadium — Arup](https://www.arup.com/en-us/projects/etihad-stadium/), [Manchester Central](https://www.manchestercentral.co.uk/), [Manchester Town Hall](https://www.manchester.gov.uk/info/500329/town_hall/).
