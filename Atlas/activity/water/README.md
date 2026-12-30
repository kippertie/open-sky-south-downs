# Boats and waterways

The water activity layer gives the atlas moving narrowboats, motor cruisers, dinghies, sailing yachts, coastal launches and ferries. Canal and river craft follow mapped centre lines. Ferries use mapped route ways and surveyed members, and sailing craft use short closed routes inside verified boating waters. Hulls, schedules and colours are illustrative.

## Build

From the atlas workspace, with its survey cache, local Python environment and verified game resources mounted:

```sh
PYTHONDONTWRITEBYTECODE=1 ../../env/bin/python activity/water/survey.py
PYTHONDONTWRITEBYTECODE=1 ../../env/bin/python activity/water/bake.py --resources "/path/to/Contents/Resources"
```

The survey reads cached county and national Geofabrik PBF files. It retains map feature IDs in the build evidence and deduplicates ways shared by adjoining extracts. The bake cross-checks full hull sweeps against OS OpenMap Local water polygons, OSM water polygons and the atlas's 20 m coastal cover. It excludes locks, weirs, tunnels, drying ground, mapped restrictions, sharp bends and existing launches and moored craft. Reservoir loops require a nearby matched sailing facility and named or explicit water access evidence. A second pass checks the actual atlas terrain, shore distance, road and deck masks beneath the bow, stern, sides and midships. The packaged routes use the verified terrain heights.

The result is `../assets/Activity/WaterRoutes.bin`. The `activity::Water` renderer loads it from `Resources/Activity/WaterRoutes.bin`. Route bins use 3 km cells, followed by camera range and viewing direction checks. Vessel positions, heel, rig motion and wake follow the absolute simulator clock. Overlapping source surveys and relative camera movement do not alter the schedules.

The bake writes `coverage.json`, `blocks.tsv` and `cameras.json` into `../check/water`. The block report uses 12 km British National Grid scenery blocks and gives both the number crossing each block and the number present at noon. Camera coordinates are in local simulator metres, with east and north offsets of 502000 and 108000 from BNG. Heading is clockwise from north. The reported camera positions refer to vessel centres and both samples assume weather epoch zero.

Compile and check the six vessel families, deterministic seeking, spatial query deduplication, wake emission and damaged or missing file handling:

```sh
clang++ -O2 -std=c++17 -Isky/src activity/water/test.cpp -o ../check/water/test-water
../check/water/test-water ../assets < ../check/water/rig-cases.txt
```

Each test case is a line of `id x y z` from the local-metre `p0` field in `cameras.json`. Include one example of each vessel type. The test also accepts optional second and third arguments for resource folders with a missing and malformed water file.

## Fleet variants

The optional `Resources/Activity/WaterFleet.bin` assigns up to 30 different models to the existing route file. Each assignment binds to its original route ID and the version fingerprint of `WaterRoutes.bin`. The file includes the length, beam and speed used for the assignment. Longer or wider hulls pass an additional full-sweep water screen and a terrain probe. Narrow canals, punt and rowing reaches, sailing waters, fishing ports, workboat harbours and published passenger corridors get appropriate models. Existing Cowes ferry views and other archived proof routes keep their original assignments.

From the atlas workspace, after building the base routes and terrain probe, run the fleet bake and review scripts. They use the same resource path default as the original route bake. The fleet and swimmer scripts accept a custom `--resources` and `--output`.

```sh
PYTHONDONTWRITEBYTECODE=1 ../../env/bin/python activity/water/prepare_fleet.py
PYTHONDONTWRITEBYTECODE=1 ../../env/bin/python activity/water/fleet_views.py
PYTHONDONTWRITEBYTECODE=1 ../../env/bin/python activity/water/traffic_audit.py
```

The fleet bake produced 573 route assignments, with all 30 models available in the gallery. `fleet-views.list` contains pairs of terrain-checked flight views at two clock times for 18 of the live variants. The daily traffic audit samples the crossing hull envelopes every 30 seconds. It found 12 intersecting route pairs on the base schedule and nine with the new fleet. Three pairs were removed and every pair that still intersects also intersected on the base schedule. The audit samples motion at 30-second intervals, so it does not guarantee continuous separation.

`sky/src/WaterExhibit.hpp` exposes `watershow::draw(Mesh&, int variant, uint32_t seed, double pose, watershow::Setting={})`. `variants.json` gives index, dimensions, use and labels. The mesh uses +X forward, +Y port, +Z up in metres with the water at Z=0. `pose` loops over 0…1. The gallery calls the same geometry as the live renderer with full detail, including rigging and crew.

Local sources guided the choices of fictional vessel models and their routing. Punts fit verified Cam reaches, rowing shells fit established Cambridge and Oxford rowing water, and wherry profiles fit Broads navigation. [Conservators of the River Cam](https://www.camconservancy.org/punting) · [Green Templeton Boat Club](https://www.gtc.ox.ac.uk/students/college-life/sports-clubs/green-templeton-boat-club/about-green-templeton-boat-club/) · [Visit the Broads](https://www.visitthebroads.co.uk/the-blog/an-octet-of-wherries-and-other-broads-classics/)

Coastal models use established fisheries and harbour roles. The rescue launch, traditional sailing barge and Clyde passenger catamaran are generic models of those types. [Milford Fish Docks](https://www.mhpa.co.uk/our-services/commercial-fishing/) · [RNLI fleet](https://rnli.org/what-we-do/lifeboats-and-stations/our-lifeboat-fleet/shannon-class-lifeboat) · [National Historic Ships UK](https://www.nationalhistoricships.org.uk/register/230/thalatta) · [Transport Scotland route baselines](https://www.transport.gov.scot/publication/cowal-and-rosneath-community-needs-assessment/route-baselines/)

## Swimming birds

`Resources/Activity/PoolBirds.bin` supplies deterministic motion territories for mute swans, mallards and greylag geese. Run the following after the same national water survey. The output contains group centres and track envelopes, the survey result by role and the reproducible flight camera list.

```sh
PYTHONDONTWRITEBYTECODE=1 ../../env/bin/python activity/water/pool_birds.py
PYTHONDONTWRITEBYTECODE=1 ../../env/bin/python activity/water/pool_views.py
```

The survey uses freshwater polygons, with checks against OSM route and structure geometry, OS wet cover and 37 terrain samples per swimming envelope. Banks, navigable axes, ferries, locks, quays, tidal areas and mapped casual water hazards exclude territories. The layer is habitat-based illustrative scenery. It spaces groups by water-body size and prevents more than four centres in a 12 km block. Territories stay fixed when seeking. Swans have stable pairs and a subset grows cygnets from spring through early autumn. Mallard and Greylag groups are deliberately small. Habitat assumptions use the species accounts and British family-season guidance. [Mute swan at BTO](https://www.bto.org/learn/about-birds/birdfacts/mute-swan) · [Duck, goose and swan family at BTO](https://www.bto.org/learn/about-birds/bird-families/anatidae-ducks-geese-and-swans) · [Canal & River Trust on young waterbirds](https://canalrivertrust.org.uk/things-to-do/canal-and-river-wildlife/a-spotters-guide-to-waterway-wildlife/identifying-wildlife/how-to-identify-baby-water-birds)

The final survey retained 3,293 groups across 1,347 blocks. The groups include 716 mute swan pairs with 333 seasonal families, 2,063 mallard groups and 514 greylag groups. `pool-views.list` has pairs of terrain-checked frames for 12 sites, covering both swan group types, mallards and greylag geese in each country.

`sky/src/PoolBirdExhibit.hpp` exposes `swimshow::draw(Mesh&, int variant, uint32_t seed, double phase, swimshow::Setting={})` in the same axes as the boat gallery. The five entries in `swimshow::variants` represent adult and young mute swans, mallard drake and hen, and greylag goose. The live renderer uses shared folded species geometry and camera-relative plume shading for close swans. Streamed water still controls visibility and surface height. The exhibition phase loops without a step at its seam.

The C++ checks run without Metal. Place the two optional data files in an `Activity` folder beside the base route asset. In the commands, `with-water` is the resulting Resources folder. The `base-water` fixture has only the original route asset in its `Activity` folder. The `damaged-water` fixture contains the same base route asset with deliberately damaged optional files.

```sh
clang++ -O2 -std=c++17 -Isky/src activity/water/exhibit_test.cpp -o ../check/water/new/test-exhibit
clang++ -O2 -std=c++17 -Isky/src activity/water/fleet_test.cpp -o ../check/water/new/test-fleet
clang++ -O2 -std=c++17 -Isky/src activity/water/pool_test.cpp -o ../check/water/new/test-pool
../check/water/new/test-exhibit
../check/water/new/test-fleet base-water with-water damaged-water < ../check/water/new/fleet-cpu-cases.tsv
../check/water/new/test-pool with-water base-water damaged-water < ../check/water/new/pool-test-cases.txt
```

## Attribution

Map features © OpenStreetMap contributors, via Geofabrik. Adapted route geometry is available under the Open Database License 1.0. [OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright) · [Geofabrik Great Britain extracts](https://download.geofabrik.de/europe/great-britain.html)

Contains OS data © Crown copyright and database right 2026. OS OpenMap Local water and coastal cover, under the Open Government Licence v3.0. [OS OpenMap Local](https://osdatahub.os.uk/downloads/open/OpenMapLocal) · [Open Government Licence](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/)

Close crew faces reuse the application's MakeHuman hm08 derivatives under CC0. [Crew geometry credits](../../sky/Notices/Crew%20credits.txt)

## View-distance and crew checks

Use the read-back tool on the **built** resources. It checks the fleet fingerprint, reads the binary dimension and speed assignments, and generates the inventory used by the limb and rig tests. It needs the survey environment but no survey source files.

```sh
python activity/water/installed.py ../assets --inventory ../check/water/active.txt
clang++ -std=c++17 -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -DSOUTH_DOWNS_PILOT -Isky/src activity/water/rigging.cpp -o ../check/water/rigcheck
../check/water/rigcheck ../check/water/active.txt
```

The current routes include all 30 hull types across 1,924 reaches. The rig test exercises 48,957 model poses with those assignments and fixed gallery examples. It checks 247,292 limbs against reach and direction, and 15,072 blade and pole samples against the water and swept clearance. These are geometry checks. They do not test collisions between boats or certify a navigable channel.

`installed.py ../assets --views views.json` writes camera rows for ActivityViews. A shot such as `{"name":"Cutter","key":1777172041,"yaw":219,"absolute":true,"radius":113,"height":36,"fraction":0.68,"rise":0.204}` goes in a JSON array. A fraction selects distance along the mapped line, including on a reversing run. Alternatively give `seconds` at epoch zero. Yaw looks from the camera to the boat, relative to the heading by default. Radius and height are in metres. Rise moves the centre of the frame above the waterline by a fraction of the horizontal radius. Check each camera against actual trees and sight lines before use.

Hulls use stations along their length with changing flare, deck camber and end profiles. The same moving oar, paddle or pole defines the grip, blade and earlier stroke points left on the water. Broad, flowing sections keep sails readable from above. Small craft retain their paddlers through the last visible level. The comparison plates magnify the production forms selected at 0, 140, 419 and 1,080 m using a reference lens. The actual flight view also uses field of view and traffic quality. Below-pixel stays, fittings and some people on larger vessels disappear with range.

Dimensions and motion were checked by family. Useful references include [Concept2 scull rigging](https://www.concept2.co.uk/oars/sculls/length-and-rigging), [British Rowing](https://www.britishrowing.org/articles/training-and-technique/rigging-for-success-understanding-the-key-principles-and-adjustments/), [Cam punt technique](https://www.scudamores.com/how-to-punt), [kayak stroke technique](https://britishcanoeingawarding.org.uk/wp-content/files/Technical_Kayak_Poster_final_version.pdf), [open canoe strokes](https://paddlingmag.com/skills/strokes-techniques/how-to-canoe/), [Sonar rig trim](https://www.northsails.com/en-us/blogs/north-sails-blog/sonar-tuning-guide), [traditional Broads yachts](https://topsail.co.uk/product/1360/) and the [Red Falcon](https://www.redfunnel.co.uk/isle-of-wight-ferry/fleet/vehicle-ferries/red-falcon). The modelling is original and the crews and liveries are fictional.

