# Expanded British bird distribution

The national wildlife layer includes 39 British bird species and 221,530 synthetic group origins. The expansion preserves all 141,282 origins and calendar values from the original 12 species. It adds 80,248 origins in settings such as wetlands, forests, the open uplands and coastal waters. The 6,203,332-byte asset is `Activity/BirdsHabitat.bin`. Package the accompanying [Bird-data-notice.txt](../Bird-data-notice.txt).

| Habitat | Representative additions and behaviour |
| --- | --- |
| Inland wetland | Grey herons and egrets in slow flight, swans and greylag geese moving in small groups, mallards crossing between water and fields, and kingfishers carrying their low line along waterways |
| Uplands | Golden eagles turning over broad slopes, hen harriers searching low over moorland, curlews passing between open ground and wet valleys, and short red grouse flights |
| Coast | Gulls and kittiwakes following the coast, summer terns over water, and low, fast puffins and guillemots across offshore shelves |
| Farmland and town edges | Swifts and house martins in summer, lapwings and clustered corvids, and brief pheasant flights from habitat cover |
| Woods and hedges | Jays among woodland edges, undulating goldfinches, and magpies crossing between trees and fields |

Groups can contain multiple locally supported species. Rooks and jackdaws sometimes travel together, house martins can gather with swallows, and some winter greylag groups include pink-footed geese. The population is quiet offshore beyond the coastal activity belt and in foothills or inland blocks with little suitable cover. The live South Downs handoff includes resident jackdaws alongside the original raptor and gull protections. Observer mode supplies independently seekable birds in that area. Eagles and ospreys can occupy a real resolved thermal in places with supporting habitat when no legacy raptor already supplies the lift cue.

Wing curvature, primary feathers, tail length, bill, irises, legs and crests vary by species. A seed and date choose body dimensions and markings. Examples include female and male mallards, pheasants and harriers, juvenile golden eagles, and puffins with a smaller bill and duller cheek in winter. Takeoff flares expose the longer legs and feathers on relevant species. The same set of wing and body sections now supplies all 39 flight shapes, including the original 12 and resident birds in the South Downs. The far meshes use fewer stations along those same curves.

## Data sources

The input is aggregate distributions and published ecological information. The additional GBIF query covers 2010–2025 and accepted 29,548 records represented solely by broad region, month and dataset counts. It returns no records and verifies CC0 or CC BY 4.0 at the publisher and occurrence levels. The expansion adds the openly licensed [RSPB Species records](https://doi.org/10.15468/q3bfgz) dataset to the six sources used for the original distributions. The [complete notice](../Bird-data-notice.txt) names all seven sources. [GBIF data terms](https://www.gbif.org/terms/data-user).

Each region spans several hundred kilometres. Small aggregate counts are suppressed, with higher thresholds for scarce species. The habitat bake derives new locations from broad terrain and habitat relationships. It has no sightings, colony coordinates, flight tracks or personal records as inputs. The distribution file contains simulated coordinates and seeds. The observed counts and procedural group numbers both reflect sampling and model choices. They are an indication of likely surroundings and seasons.

Grey heron and little egret habitats and proportions draw on the [BTO heron family account](https://www.bto.org/learn/about-birds/bird-families/ardeidae-herons). Waterfowl use the [BTO duck, goose and swan family account](https://www.bto.org/learn/about-birds/bird-families/anatidae-ducks-geese-and-swans). Other traits and behaviours use the [BTO field guide to winter raptors](https://www.bto.org/sites/default/files/field_craft_how_to_identify_winter_raptors.pdf), [RSPB curlew account](https://www.rspb.org.uk/birds-and-wildlife/curlew/), [BTO crow guide](https://www.bto.org/sites/default/files/crow_id.pdf), [BTO swallow and martin family](https://www.bto.org/learn/about-birds/bird-families/hirundinidae-swallows-and-martins), [BTO common tern account](https://www.bto.org/learn/about-birds/birdfacts/common-tern), [BTO kittiwake account](https://www.bto.org/learn/about-birds/birdfacts/kittiwake), [BTO red grouse account](https://www.bto.org/learn/about-birds/birdfacts/red-grouse) and [BTO goldfinch account](https://www.bto.org/learn/about-birds/birdfacts/goldfinch). Original generation uses [OS OpenMap – Local and OS Terrain 50](https://www.ordnancesurvey.co.uk/products/open-data) under OGL v3 as identified in the notice.

## Gallery and field cameras

Use `#include "BirdExhibit.hpp"` and call `birdshow::draw(mesh, variant, seed, cycle)`. The model origin is at the wing roots. The bird faces +X, its left wing extends along +Y, and +Z points up. Coordinates are metres. The API uses the same bird geometry and appearance settings as the scene, with full detail and an explicit time within a wing cycle.

```cpp
Mesh specimen;
birdshow::draw(specimen, 31, 17u, .94);
birdshow::draw(specimen, 36, 17u, .22, {birdshow::Posture::Perched, 166});
```

The five postures are Flight, Glide, Bank, Perched and Takeoff. Every call appends geometry to the supplied mesh. A caller can pass a chosen ordinal day and local light vector in `birdshow::Setting`. A full period of the default Flight cycle is one wingbeat. `gallery.json` contains the 39 indices and 122 deterministic examples with physical sizes and camera suggestions. Some specimen labels indicate a deliberate season or age. They describe visual morphs of the same species.

`passes.list` contains 27 `ActivityViews` records of actual synthetic encounters. `passes.tsv` contains the corresponding eye and aim in simulator XYZ metres, time, ordinal day and lead-model count. These use mode B, seed 17, zero epoch and legacy weather with wind from .42 radians at 6.5 m/s. Time is relative to 12:00 UTC. Passing sequences can start at these frames and track the named bird. Camera views were validated against installed terrain and the 3D geometry. The separate gallery renderer can use its own scene lighting.

## Rebuild from the workspace

The verified environment used Python 3.12.7, NumPy 2.5.5, SciPy 1.18.1, pyproj 3.8.0 and Apple Clang 21.0.0 with C++17. Set `BASE_RESOURCES` to the installed Atlas Resources folder. The retained original distribution and inputs under `work/moving/check/birds/` reproduce the full asset without updating source data. To recreate that baseline, follow the [original-layer instructions](../README.md). The existing OS raster files are read by mapping them from the installed app.

```sh
ATLAS="$PWD/work/moving/atlas"
CHECK="$PWD/work/moving/check/birds"
EXPANDED="$CHECK/expanded"
SCRIPTS="$ATLAS/activity/birds/expanded"
export PYTHONDONTWRITEBYTECODE=1
mkdir -p "$EXPANDED/Activity"
# Requery only if a new licensed aggregate snapshot is wanted.
# work/env/bin/python "$SCRIPTS/observations.py" "$EXPANDED/gbif.json"
work/env/bin/python "$SCRIPTS/bake.py" "$BASE_RESOURCES" "$EXPANDED/gbif.json" \
  "$CHECK/Activity/BirdsHabitat.bin" "$EXPANDED"
work/env/bin/python "$SCRIPTS/gallery.py" "$CHECK/gbif.json" "$ATLAS/sky/src" "$EXPANDED/gallery.json"
```

The final database SHA-256 is `0ead93287bea4a35de697b4db27849744df3704aa0fd5f78bad0db91942989f5`. The preserved 12-species SHA-256 is `385724a44ec6647446829ba94f57c7c030be6d475e3aac7f77f8cadb7c18d34f`. The `OSABRD01` container remains little-endian. The first 24 bytes are `8s4I`, comprising the magic, anchor count, record width 28, species count and number of months 12. A month table of species count × 12 bytes precedes the `5fI4B` records. The current loader accepts both the established count of 12 and the expanded count of 39. The first twelve species IDs and record bytes are preserved.

Run the C++ mesh, world, playback and cost verification before promoting an updated bake. The baseline header fixtures are retained in `$EXPANDED/legacy`. To regenerate them from the current source tree, copy the two named headers into that directory and apply the included reverse fixture patch there.

```sh
mkdir -p "$EXPANDED/legacy"
cp "$ATLAS/sky/src/BirdActivity.hpp" "$ATLAS/sky/src/BirdActivityModels.hpp" "$EXPANDED/legacy/"
patch -d "$EXPANDED/legacy" -p0 -i "$SCRIPTS/restore-legacy-test.patch"
clang++ -std=c++17 -O2 -I"$ATLAS/sky/src" "$SCRIPTS/verify.cpp" \
  "$ATLAS/sky/src/Land.cpp" "$ATLAS/sky/src/Weather.cpp" -o "$EXPANDED/verify"
"$EXPANDED/verify" "$CHECK" "$EXPANDED" "$BASE_RESOURCES"
work/env/bin/python "$SCRIPTS/promote.py" "$EXPANDED" "$PWD/work/moving/assets/Activity"
```

The initial expansion verifier compared 2,265,062 original encounters exactly, reproduced all 27 new field views and tested 39 model variants through multiple poses. With a 4.3 km local search, the measured mean shifted from 12.6 to 21.0 µs per scan. On repeated 1,800-frame outdoor geometry sweeps, mean preparation time ranged from 10.9 to 17.3 µs per frame. The sweep peaked at 2,592 vertices as the camera turned across representative regions. The most detailed gallery glide had 4,446 vertices. The sweep reflects the CPU layer with the tested positions and zoom. Dense close flocks can use a larger fraction of the shared per-view geometry budget. A fresh offline bake matched the released binary and dashboard bytes.

The `map.json` dashboard covers 2,316 BNG blocks, each 12 km wide. Rows list southwest easting and northing in km, June and January estimated midday scene groups × 100, then two unsigned 32-bit species presence fields. Bit 0 of the high word corresponds to variant 32. There are 196 June blocks and 402 January blocks with fewer than two expected groups. Seasonal display, terrain clearance and the live handoff can further reduce the birds visible to the player.

### Swan proportions and folded waterfowl

The length check in `swan.cpp` measures the horizontal extent of the adult in flight. It also checks the swept neck, flex and folded swimming pose. At the reference span of 2.27 m the fully extended silhouette measures about 1.53 m. This changes with individual size and posture. Compare the [Wildlife Trusts species profile](https://www.wildlifetrusts.org/wildlife-explorer/birds/waterfowl/mute-swan), [NatureSpot](https://www.naturespot.org/species/mute-swan) and a [flight profile](https://upload.wikimedia.org/wikipedia/commons/c/c7/Mute_swan_flies_arp.jpg). The swans swim with the head raised at the end of a reverse curve. The same mesh sweeps forwards from the shoulders, extending most of the way to horizontal, when aloft.

For the closed wings and lower, broader bodies of paddling birds, the lengths and spans use the [mallard](https://www.wildlifetrusts.org/wildlife-explorer/birds/waterfowl/mallard) and [greylag goose](https://www.wildlifetrusts.org/wildlife-explorer/birds/waterfowl/greylag-goose) profiles as guides. The models, feather patterns and motion are procedural. No source photographs or traces are embedded. All levels of detail follow the same section endpoints. The close male mallard adds paired tail curls and the summer moult softens its iridescent plumage. See also the habitat, wakes and family motion tests in `activity/water`.


### Four distances in flight

FlightBird, BirdPlan, BirdContour, BirdWing and BirdExtremities build a shared set of sections from 22 wing profiles. Each takes the same span, posture, colour seed and time at all four detail levels. At full settings the changes are near 19, 100 and 308 wingspans. The silhouette, fork or fan of the tail, pale leading edges and wingtip pattern carry further than feather separations, facial markings and hooked bills. The long toes, folded legs and stretched or withdrawn neck follow the bird's posture. The resident population and the regional population still use their own flight paths.

Reference spans and identification cues include the British Trust for Ornithology’s [mute swan](https://www.bto.org/learn/about-birds/birdfacts/mute-swan), [red kite](https://www.bto.org/learn/about-birds/birdfacts/red-kite) and [house martin](https://www.bto.org/learn/about-birds/birdfacts/house-martin). A nominal 282 mm martin has a very different effect at the same distance as a gannet. Shape, markings and movement remain approximations with individual variation.

From the atlas directory, run the pose check with

    clang++ -std=c++17 -O3 -DSOUTH_DOWNS_PILOT -Isky/src activity/birds/expanded/flightcheck.cpp -o /tmp/sky-flight-check
    /tmp/sky-flight-check

The revised check covers 39 species × 12 dates and seeds × five postures × eight points of the cycle × four distances. With address and undefined-behaviour checks it passed 74,880 models and 188,151,648 vertices, including span, folded wings, animation, finite and normal checks. Worst cases were 2,444 / 1,195 / 527 / 257 triangles from near to far. The regional verifier still matched 2,265,062 original encounters and found every one of the 27 added field views. It prepared at most 3,552 bird vertices in the same 1,800-frame regional sweep, with a mean cost of 10.7 µs per frame on the development Mac. Close, dense flocks can be more expensive.

