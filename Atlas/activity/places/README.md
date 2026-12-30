# Ground activity at mapped places

Open Sky Atlas uses real pitch footprints and private haul roads as the setting for fictional activity. The simulator schedules local sport and work from its own solar clock. The named facilities are used as geographic scenery. Plume colour, output, timing and weather response are artistic, with no live monitoring or emissions estimates.

## Activity

The 27 December 2026 Geofabrik snapshot covers 49 English, Welsh and Scottish extracts. Geometry is deduplicated by OSM object and version, projected to British National Grid, fitted inside its mapped footprint and limited to the installed Atlas. The original Downs uses the same world coordinate conversion. The installation includes 61,099 pitch records and 2,019 quarry, mining, processing and depot records. A small number of nearby candidates are rendered each frame. A site record represents an eligible location.

| Mapped category | Records |
|---|---:|
| Association football | 18,575 |
| Cricket | 2,927 |
| Rugby | 2,792 |
| Bowls | 6,835 |
| Tennis | 29,970 |
| Quarries | 548 |
| Mines | 2 |
| Processing and stock yards | 539 |
| Depots | 930 |
| Internal haul routes | 839 |
| Industrial outlets eligible for simulated vapour | 27 |

Pitches use outlines, goals, posts, creases, wickets or nets appropriate to the sport. Character animation has fitted limbs, clothing, game actions, spectators and practice sessions. Club cricket uses low rope, moveable sight screens, adjacent prepared strips and a compact sideline board where there is measured clearance. Private and school grounds use different hours and attendance from community clubs. The reference solar calendar borrows the weekday alignment of 2026, with dates wrapping through a non-leap year. Rain and excessive wind suppress susceptible sports. The pitch compiler weeds out overlapping venue mappings and checks fits against nearby buildings and water.

Quarry, mine and yard stages use checked local geometry and relief. Excavators, scoops, wheels, lift masts, hydraulics, conveyors and drill rigs animate from the replay clock. Dumpers follow mapped internal routes and have loading and unloading dwell. Shift clocks advance only during simulated work periods. Boulby and Winsford depict surface handling. Work footprints exclude known obstructions, terrain beyond clearance and weak access. Quarry classification, working status from ordinary tags and site equipment remain approximations unless individually sourced.

The mineral treatment covers about 135 km² within 549 mapped quarry and aggregate-processing polygons. The most recent quarry bake contains 2,199 sparse terrain pages, 12,149 outcrop clusters, 6,879 scree fans, 542 spoil mounds, 1,514 graded stockpiles and 1,196 conveyor, drill and support-vehicle props. The rock and floor style follows OSM resource tags where available and verified mineral families at the named demonstration sites. Mask strength uses the installed orthophoto, the relief, the active work position and mapped routes. Explicit woodland and water are excluded, and darker, green areas retain the existing aerial surface. The five-metre mask drives display materials.

## Data and operation references

Map data © OpenStreetMap contributors. The OSM-derived scenery databases use the Open Database License 1.0. The recorder and scenery models are original Open Sky Atlas geometry. The package also relies on the installed edition's terrain and imagery, retaining the attribution in its existing Data Licences notice. [OpenStreetMap attribution and ODbL](https://www.openstreetmap.org/copyright), [Geofabrik Great Britain downloads](https://download.geofabrik.de/europe/united-kingdom.html)

The 16 industrial facilities in the fixture register have an operating reference and a separately checked outlet or tower position. For stack geometry, reported heights take priority over generic height estimates. The local flue-treatment connectors at four works are interpretive details tied to mapped neighbouring buildings. Drax's cooling towers use the layout and heights in its environmental statement. Eight towers are eligible for staggered condensation near the four converted units and four remain quiet. [Published fixture register](emitters.json), [Drax operating configuration](https://www.drax.com/uk/visit-drax-power-station/), [Drax cooling tower positions](https://nsip-documents.planninginspectorate.gov.uk/published-documents/EN010120-000229-6.3.6.3%20Drax%20BECCS%20ES%20Vol%203%20Appendix%206.3%20Atmospheric%20Dispersion%20Modelling.pdf#page=11)

Examples of site checks include limestone at Hope, granite at Glensanda and dolerite at Clee Hill and Criggion. Active industrial bounds at Boulby and Winsford constrain their surface machinery. Historic slate workings, known closed works and proposed installations are excluded from the active selection. [Hope permit](https://consult.environment-agency.gov.uk/psc/s33-6rp-breedon-cement-limited-1/supporting_documents/Application%20Variation%20V007%20%20Draft%20Notice.pdf#page=2), [Glensanda works](https://www.holcim.co.uk/about-us/glensanda-coastal-quarry), [Clee Hill operations](https://www.mqp.co.uk/en/clee-hill-quarry-and-asphalt), [Criggion geological setting](https://shropshiregeology.org.uk/working-quarries/), [Boulby surface operations](https://uk.icl-group.com/), [Winsford Rock Salt Mine](https://www.compassminerals.com/who-we-are/locations/winsford-cheshire-u-k-2/), [Marchwood aggregate operations](https://wainwright.co.uk/updates/marchwood-a-new-chapter-for-john-wainwright-co-ltd/)

The retired combustion works at Ratcliffe, Fiddler's Ferry and the old Ferrybridge C are absent from the outlet register. Glasgow's centre is omitted while its operator reports a boiler outage. The adjacent operating Ferrybridge replacement is acknowledged, but was left out of the fixture table because the particular current outlets were insufficiently located in this survey. Quarry closures and changes in mapping are rechecked when the source bake is refreshed. [Ratcliffe closure](https://www.uniper.energy/united-kingdom/power-plants-united-kingdom/history-ratcliffe-soar-power-station), [Fiddler's Ferry closure](https://www.ssethermal.com/news-and-views/2022/07/sse-thermal-completes-sale-of-fiddler-s-ferry-power-station/), [Ferrybridge replacement](https://enfiniumferrybridge.co.uk/background/ferrybridge/), [Glasgow site status](https://www.viridor.co.uk/energy-from-waste/our-facilities/glasgow-rrec)

## Bake and installation

Set `ATLAS_SOURCE` to the atlas source directory, `INSTALLED_ATLAS` to the installed Resources directory, `ACTIVITY_SCRATCH` to a working directory, and `ACTIVITY_OUTPUT` to the parent of the final Activity files. Use the project's Python environment with osmium, NumPy, Shapely, rasterio, pyproj, Pillow and SciPy.

```sh
python -B activity/places/extract.py --vector "$ATLAS_SOURCE/cache/vector" --scratch "$ACTIVITY_SCRATCH" --jobs 2 --phase sites
python -B activity/places/extract.py --vector "$ATLAS_SOURCE/cache/vector" --scratch "$ACTIVITY_SCRATCH" --jobs 2 --phase context
python -B activity/places/bake.py --scratch "$ACTIVITY_SCRATCH" --resources "$INSTALLED_ATLAS" --output "$ACTIVITY_OUTPUT/Places.bin"
python -B activity/places/quarry.py --scratch "$ACTIVITY_SCRATCH" --resources "$INSTALLED_ATLAS" --output "$ACTIVITY_OUTPUT"
```

Install `Places.bin`, `PlacesGround.bin` and `PlacesQuarry.bin` in `Resources/Activity`. The activity and quarry outputs are little-endian. The mask pages use zlib. The main program writes `blocks.json` and a placement manifest in scratch. The mineral bake writes `quarries.json` with page, dressing and tile totals in the same 12 km National Grid block convention.

`Places::load` takes the Resources directory. `Places::draw` takes the current Scene and elapsed simulation seconds after terrain visibility is gathered. Its opaque geometry enters the shared moving pass and honours the camera frustum and range. Translucent wisps join Scene's bounded depth-tested list. The layer can be drawn in flight or from an independently positioned observer and can be stepped backwards deterministically.

`Places::quarryMask` takes the camera's simulator x and y, an existing Image and bounds by reference. A true result supplies a 960 × 960 RGBA8 texture window. Its southwest world x and y and its 4,800 m square span are in the returned bounds, with rows south first and five metre texel centres. Retaining the last image and bounds lets the API reuse its revision until the 600 m anchor steps. False sets the span to zero. R is mineral blend coverage, G is rock family, B is exposed-face strength, and A is haul-road abrasion. G byte values are 0 for general mineral, 32 for limestone, 64 for granite, 96 for slate, 128 for ironstone or dolerite, and 160 for clays and gravels. The Metal terrain samples the mask in world metres. Quarry rock meshes use vertex kind `1.1015625` to pick up the matching procedural gravel material.

## Preview positions

Coordinates below are simulator x, y and altitude MSL in metres. Add 502,000 to x and 108,000 to y for British National Grid. For vapour use early spring, 5.7 m/s wind from 3.95 radians and moisture offset +0.0006. The exact pose can differ slightly between a bare Land query and the close renderer's detailed terrain.

| Site | Eye | Target | Date ordinal and UTC | Horizontal tangent |
|---|---|---|---|---:|
| West Chiltington cricket, wide | (8677.7, 8667.8, 95.1) | (8600.7, 8786.8, 49.4) | 136, 13:51 | .57 |
| West Chiltington cricket, low delivery | (8650.2, 8854.3, 60.8) | (8594.2, 8792.0, 50.0) | 136, 13:51:29 | .47 |
| West Chiltington cricket, spectator foreground | (8650.2, 8854.3, 55.6) | (8594.2, 8792.0, 49.7) | 136, 13:51:29 | .55 |
| West Chiltington cricket, wicket axis | (8675.4, 8753.2, 59.8) | (8597.4, 8788.0, 49.5) | 136, 13:51:29 | .56 |
| West Chiltington FC | (6287.4, 10025.0, 55.1) | (6204.4, 9977.0, 19.0) | 143, 15:15:28 | .58 |
| Worthing rugby | (5588.7, -4300.3, 44.3) | (5529.7, -4190.3, 13.9) | 136, 13:03 | .53 |
| Hope quarry | (-86826.2, 273273.6, 370.9) | (-86886.2, 273372.6, 312.0) | 159, 11:12 | .56 |
| Glensanda quarry | (-320704.3, 641891.1, 466.0) | (-320744.3, 642006.1, 423.6) | 159, 11:15 | .61 |
| Newhaven twin stacks | (42691.0, -6101.0, 75.3) | (42484.0, -5725.0, 61.6) | 102, 13:06 | .68 |
| Cardiff Trident Park | (-181521.6, 66842.1, 115.4) | (-181752.6, 67291.1, 74.7) | 102, 12:48 | .67 |
| Dunbar recovery and cement works | (-130734.0, 567610.0, 206.2) | (-131025.0, 568165.0, 129.6) | 102, 13:18 | .74 |
| Drax cooling towers | (-34880.0, 318220.0, 244.5) | (-35500.0, 319120.0, 121.9) | 102, 13:00 | .75 |

`verify.cpp` is a C++17 command-line check. Link it with Land.cpp, Weather.cpp and zlib. Run it with the baseline Resources directory and the parent of the external Activity folder. It verifies actual terrain loading, geometry, weather response, daylight behaviour, replay seeking and reuse of the mineral texture window.

## Fleet, festivals and gallery

The optional PlacesFleet.bin sidecar selects 25 types of machinery at 2,019 mapped worksites. The model geometry includes separate chassis, axles, tyres or continuous tracks, cabs, booms, hydraulic cylinders and dollies. Geometry and finish are shared by the actual simulation and the exhibit. Individual colours, surface wear, loads and selected fittings come from a stable site seed. Examples include open and enclosed mini excavators, large face-loading shovels, timber telehandlers, articulated dumpers, rigid haul trucks, compact electric-style lift trucks, drill rigs, both mobile and lattice cranes, and a mobile screening train.

The fleet compiler uses the base placement seed and coordinates, county OSM tags for industry and materials, a private circulation corridor and the surveyed equipment pads. It selects 836 workable haul paths from 839 surveyed corridors. At 164 sites it shortens the span to clear both equipment envelopes. The three remaining short corridors have stationary equipment, preserving safe working areas. The underlying Places.bin remains reusable with the main renderer. The optional sidecar adds explicit fleet choices and yard route intervals. With only the original three Places binaries, the renderer infers a fleet and checks the route against the selected machine envelopes.

The PlacesEvents.bin sidecar activates 11 checked sites on the simulator’s 2026 reference calendar. Oriented layouts fit inside the site areas with buffers around roads, buildings, woodland, paths and water, and with checks against installed terrain. Crowd members use the same clothing and body geometry as village sports players. Examples include teams in a running lane, a caber competitor and Highland dancers, tug of war competitors with a shared rope, a backhold wrestling bout, a six-person Morris set, standing and seated spectators, and moving bunting, stalls and food queues. Temporary activity follows UTC trading or performance windows and reacts to wind, rain and daylight. The staged layouts, schedules within those windows, machines and attendance are artistic choices.

The mapped locations and reference dates come from the organisers and local sources.

- [Braemar Gathering](https://www.braemargathering.org/), [Ballater Highland Games](https://ballaterhighlandgames.com/information), [Aboyne Highland Games](https://aboynegames.com/visitor-information/location), [Pitlochry Highland Games](https://www.pitlochryhighlandgames.co.uk/), [Luss Highland Games](https://www.lusshighlandgames.co.uk/information) and the [Royal Scottish Highland Games Association 2026 calendar](https://rshga.org/wp-content/uploads/2026/04/Event-Dates-2026_Alphabetical-and-Date_20260125.pdf).
- [Grasmere Lakeland Sports](https://www.grasmeresports.com/) and [Bampton Whit Monday dance programme](https://traditionalbamptonmorris.org.uk/whitsun_2026).
- [Chiddingfold Village Fete](https://chiddingfoldvillagefete.co.uk/), [Tilford Village Fete](https://tilfordvillagefete.co.uk/), [Amport and Monxton Fete](https://amportvillage.org.uk/2026-summer-fete-v2/) and [Museum Wales St Fagans Street Food Areas](https://museum.wales/whatson/food-festival/programme/?id=11580).

Site data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) under ODbL. The procedural geometry uses original, unbranded models and costumes. Local ground elevations come from the installed Atlas terrain.

### Gallery calls

Include `PlacesExhibit.hpp` and call `workshow::draw(mesh, variant, seed, phase)`. Valid variant IDs are 0–24 for machinery and 32–49 for people. The function appends a mesh at the origin in metres. The forward direction is +X, the left direction is +Y and ground is Z=0. The phase runs from 0 to 1 for one repeated pose cycle. The optional `workshow::Style` argument sets the origin, heading, scale, sun and payload material. The same functions build working vehicle geometry for the simulator. All exhibit meshes use the highest level of detail.

| Variant | Subject | Seed | Pose |
|---:|---|---:|---:|
| 0 | Compact excavator with open canopy | 122 | .31 |
| 3 | Face-loading shovel | 3417 | .39 |
| 6 | Articulated wheel loader | 1661 | .52 |
| 8 | Rigid quarry haul truck | 6802 | .43 |
| 14 | Telescopic materials handler | 1154 | .53 |
| 16 | Lattice-boom crawler crane | 6047 | .45 |
| 18 | Mobile crusher and screen | 4201 | .29 |
| 20 | Scrap handler with articulated grab | 1142 | .47 |
| 32 | Cricket batter | 4367 | .44 |
| 34 | Wicketkeeper | 4613 | .44 |
| 39 | Tennis player | 5228 | .39 |
| 42 | Highland dancer | 5597 | .44 |
| 43 | Caber competitor | 5720 | .32 |
| 47 | Morris dancer | 6212 | .44 |
| 48 | Highland piper | 6335 | .44 |

The staged [gallery manifest](../../../check/places/new/gallery.json) includes all 43 exhibit IDs, one framing pose and seed, alternate seeds and measured mesh bounds. [Fleet layouts](../../../check/places/new/fleet.json), [fleet counts by 12 km block](../../../check/places/new/fleet-blocks.json) and the [event catalogue](../../../check/places/new/events.json) record the counts and the simulator positions.

### New preview positions

Coordinates are x, y and altitude MSL in metres. All settings and additional views appear in the [shot list](../../../check/places/new/shots.json). The intended weather uses 4.85 m/s wind from 4.31 radians and a moisture offset of −0.00031.

| Subject | Eye | Target | Ordinal and UTC | Horizontal tangent |
|---|---|---|---|---:|
| Glensanda face-loading shovel | (−320693.1, 642023.0, 457.9) | (−320744.3, 642006.1, 427.1) | 159, 11:12:04 | .58 |
| Hope rigid truck lifting its bed | (−86591.9, 273657.4, 309.9) | (−86635.1, 273657.6, 308.9) | 159, 11:17:15 | .46 |
| Kirkby long-reach excavator | (−176682.6, 376136.6, 249.7) | (−176640.9, 376144.3, 233.1) | 159, 11:12:45 | .49 |
| Glasgow scrap handler | (−248469.2, 558766.3, 19.7) | (−248479.6, 558806.8, 9.7) | 159, 11:12:19 | .51 |
| Force Garth lattice crane | (−114725.6, 420358.7, 358.5) | (−114764.7, 420366.2, 346.2) | 159, 11:12:26 | .54 |
| Bampton Morris set | (−70337.9, 95185.9, 82.2) | (−70341.9, 95169.3, 70.2) | 145, 09:37:12 | .49 |
| Luss Highland Games | (−266087.6, 584561.7, 46.8) | (−266096.9, 584656.2, 11.2) | 185, 13:25:12 | .63 |
| Tilford Village Fete | (−14682.6, 35428.3, 73.6) | (−14713.6, 35401.8, 52.2) | 192, 13:05:24 | .60 |
| Grasmere Lakeland Sports | (−167874.2, 399410.6, 96.4) | (−167931.8, 399375.4, 67.0) | 242, 13:06:00 | .61 |
| Braemar heavy-games ring | (−187247.4, 683227.1, 359.7) | (−187297.6, 683211.9, 341.9) | 248, 13:25:48 | .53 |
| Gwalia Green food stalls | (−190673.5, 69320.8, 46.0) | (−190645.6, 69328.3, 29.2) | 255, 12:39:00 | .58 |

### Optional sidecar checks and rebuild

`fleet.py` reads `--places Places.bin`, `--placements placements.json`, the county `--tags` directory from the base activity extraction and an `--output` directory. `gatherings.py` reads `--vector` pointing to the Geofabrik extracts, `--resources` for installed terrain, and `--output`. Install the two resulting binaries as `Activity/PlacesFleet.bin` and `Activity/PlacesEvents.bin` alongside the existing three Places assets when staging an app build.

Link `verify_exhibits.cpp` with `Land.cpp`, `Weather.cpp` and zlib as C++17. With no arguments it checks the gallery API, 43 subjects at 39 seed and pose combinations, mesh bounds and normals, seed variation, repeated phases and replay seeking. With arguments `BASE_RESOURCES ACTIVITY_RESOURCE_ROOT`, it also checks the fleet assignments and swept route clearances, all event dates and operating hours, weather response and a combined Hope Quarry frame. The earlier `verify.cpp` remains the check for pitch geometry, quarry materials, site dressing and industry vapour.

## People in motion

Clothing, shoulder centres, collar and hip dimensions now have independent measures in [FigureActions.hpp](../../sky/src/FigureActions.hpp). The reference range for the dressed figures was chosen using the British adult survey tables in [Pheasant and Haslegrave, Bodyspace, chapter 2](https://rpitst.com/img/ebook/1711088403_5e58c44651d90d341619.pdf#page=58). The breadth across the outline of a sleeved shirt includes the deltoids. Avoid treating an outside breadth as the spacing between arm joints and then adding sleeves. Repeating the six standing club-kit seeds in [the measurement tool](../trails/measure.cpp) gave a mean shoulder-band width of about 455 mm, previously 545 mm. These numbers describe generated figures.

The same feet, joint lengths and palm targets drive the close model, the two intermediate versions and the distant crowd figure. The two middle levels join both limb segments at a common ring to keep a bent elbow or knee closed. The final reduction is used for very small figures. It retains the action, kit colours, headwear colour, kilt flare, cricket pads, race packs and held props. The display uses the four models in order of decreasing detail. Internal clothing levels are 2, 1, 0 and −1. Site visibility, group size and lens angle affect the actual transitions.

The [Tug of War Association’s guidance](https://www.tug-of-war.org.uk/TOWJudges.htm) informs the two grips beside the torso. For backhold, [Both Sides of the Tweed](https://open.journals.ed.ac.uk/ScottishStudies/article/download/148/176/204#page=5) describes the left arm over the opponent’s right and the hands behind the back. The pair share a terrain reference and the participants sample the floor under each foot. A [caber throw](https://livelifeaberdeenshire.org.uk/media/6272/active-schools-highland-games-resource.pdf) starts at the palms and rotates about its centre until the heavy end strikes. It then pivots about that end. These are staged scenes. The moving match balls follow predetermined passages of play. Turf and painted marks receive shadows. The colour variation on the prepared square is fixed in world coordinates.

- Compile [verify_motion.cpp](verify_motion.cpp) as C++17 with the simulator headers. It tests 26 actions over 61 seed and slope combinations, at 181 phases, with both arm and leg pairs. It checks joint lengths and hand contacts, measures foot clearance and records the largest change of elbow position. The caber test also covers 37,647 flight and pivot samples. Its linear slope fixtures do not reproduce every terrain hollow.
- [match_days.cpp](match_days.cpp) accepts a list of pitch seeds, cycle times and inspection views and outputs a reproducible date and aim for the Metal camera. Target heights use the detailed loaded relief. [grounds.py](grounds.py) does the same for the 11 event records. Retain the original camera and time for each comparison.
- [sports.py](../gallery/sports.py) creates 68 studio views of the 18 sport and event subjects. A full distance check covers 272 combinations. In this review the median triangle counts from close to far were 3,701, 776, 349 and 189. The last version costs about 5 percent of the first. It is intended to be seen at flight distances.


## Machinery review

The close, middle and far forms share their pivots, working pose and material load. The three models are checked in the gallery at the same scale. Actual work pads use the scheduled shift and the installed route restrictions. The display catalogue records a sample, while the per-site assignments can change the size, finish and stock. Footprints represent the maximum swing in the animation and include tools. They are not transport dimensions or manufacturer operating limits.

- Excavators retain a constant boom and dipper length. Backhoe teeth face the digging direction. A face shovel opens forwards and the material handler lifts a multi-jaw grab. Compare the carrier and the dig envelope separately with the [Cat 320](https://www.cat.com/en_GB/products/new/equipment/excavators/medium-excavators/126532.html) and [Liebherr material handler](https://www.liebherr.com/en-ie/p/642534-5338340).
- The [Volvo A30 family](https://www.volvoce.com/-/media/aprimo/pdf/articulated-haulers/a30/product-guide-a30-t4f-en-22-20065927-a.pdf) informs the hinged tractor, tandem and tipping body. The [Cat 775](https://www.cat.com/en_US/products/new/equipment/off-highway-trucks/123723.html) informs the larger rigid truck with dual tyres, ladder, offset cab and rock guard.
- The [Toyota counterbalanced truck](https://toyota-material-handling.co.th/pdf/20240620_112548_Spec_8FDG10-35.pdf) and [Manitou M30](https://www.manitou.com/en-VU/our-machines/mast-forklifts/m-30-4-0) guide cab and mast proportions. The [3CX](https://www.jcb.com/en-GB/products/machines/backhoe-loaders/3cx/) guides wheel size, rear legs and tool arrangement. The [Terberg](https://www.terbergspecialvehicles.com/terminal-tractors/) informs the tractor's offset cab and lifting coupling.
- Compare the [Liebherr mobile crane](https://www.liebherr.com/en-int/mobile-and-crawler-cranes/mobile-cranes/ltm-mobile-cranes/ltm-1070-4-2-5387257) with the crawler's open boom. The [Sandvik drill](https://www.mining.sandvik/en/products/equipment/surface-drill-rigs/ranger-dx800-surface-top-hammer-drill-rig/) and [Metso crusher](https://www.metso.com/portfolio/lokotrack-lt-series/lokotrack-lt106-mobile-jaw-crusher/) supply visual references for the feed, dust collector and discharge. The machines are unbranded approximations in the size classes appropriate to the pad. No product imagery or manufacturer mesh is distributed.

Build `workbench.cpp` as C++17 against `sky/src` with the Land and Weather objects and zlib. Run it with `full` to exercise 25 machines, 160 phases and three viewing distances. The sweep includes open cabs with operators, a range of steering positions, moving tracks, tip angles and different loads. It checks finite geometry, face area, unit normals, the ground plane and the pad radius. It does not guarantee clearance from every terrain irregularity or simulate industrial safety procedures. The map-level checks use `verify.cpp` and `verify_exhibits.cpp`.


## Tennis surfaces

The same fitted court is used for the net, service boxes, players, chalk and garden exclusion. [The ITF court plan](https://www.itftennis.com/media/15607/wta-2026-rulebook.pdf#page=556) supplies the reference dimensions. A small site can constrain the line extents. Service lines end at the singles sidelines. The centre strap level is 0.914 m and net posts are 0.914 m outside each doubles line.

The terrain grid carries an interpolated lawn or synthetic surface with localised wear. It follows the terrain under the court instead of inheriting a partly paved land-cover cell. Of 29,970 fitted tennis sites, 4,164 have an explicit hard or artificial surface flag. Colours are illustrative, and courts without a surface flag use a grass treatment. Only the existing camera and site selection window builds the dynamic surface. A separate static exclusion protects the mapped ground from generated domestic planting and paving between matches. See [the garden regression checks](../residences/README.md).


## Lasham people

The launch crew and the guests by the clubhouse use six fitted outfits. The medium, distant and fallback sleeves follow the dressed portrait at the shoulder and taper towards the forearm. The radio, wing support hand, wrists and shoe contacts keep the same rig. Run the following from the project root with the scenery resources mounted.

```sh
clang++ -O3 -fblocks -std=c++17 -DSOUTH_DOWNS_PILOT -Isky/src activity/places/launch.cpp -lz -o /tmp/launch-check
/tmp/launch-check "$RESOURCES" > /tmp/launch-widths.csv
```

The survey clips each surface to a 95 mm band centred near the shoulder joint and measures its full projected breadth in the same pose. A raised arm, crossed hands or a radio can appear in the band. Use it to check consistency when changing detail. It includes the clothes. Over 14 styles and 49 phases the medium to portrait median absolute change fell from 35.5 to 3.2 mm and the 95th percentile from 69.6 to 8.7 mm. The lowest detail has median 2.9 mm and a 40.2 mm maximum during a radio gesture.

