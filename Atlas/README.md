# Open Sky Atlas for Mac

**Build 280713 · 0.28.7** extends [Open Sky · South Downs by John Marchant](https://store.kippertie.com/gliding/) at commit `e9b770fb86e200cfa98a3636a2d053ce0a7e35c3`. Atlas brings the gliding simulator to mainland Great Britain and the Isle of Wight. The original South Downs scenery remains in use. The complete Atlas app runs independently of South Downs.

[First flights](sky/Notices/Lasham%20XC.txt) · [Airspace](airspace/README.md) · [Software licence](LICENSE) · [Scenery credits](sky/Notices/Data-licences.txt) · [Council credits](sky/Notices/Rights%20of%20way.txt)

This edition adds the Grob G 109 B, national traffic and wildlife, and the Tennyson Monument above the cliffs of West Wight. It includes the road correction at survey boundaries. The source kit excludes personal imagery, chart downloads and recordings.

## Install the alternate edition

**Apple silicon · macOS 13 or later · about 229.5 GB to download for a new installation.** Use a fast APFS SSD with at least 485 GB free to hold the download and the expanded app. Atlas occupies about 236.4 GB after installation. You can leave the 1.12 GB [South Downs edition](../README.md) installed.

[Atlas release and download availability](https://github.com/kippertie/open-sky-south-downs/releases/tag/atlas-280713) · [Flying notes](sky/Notices/Lasham%20XC.txt)

1. Start with the national scenery base **Open Sky Atlas.app, build 280709**. If you already have it, skip the 228.8 GB download. South Downs alone cannot supply the national scenery.
2. Download the **Open-Sky-Atlas-280713.zip** update, about 622 MB. Check both downloads against the SHA-256 values in the release. Quit Atlas. Expand the base ZIP and the update on the same APFS volume. Put the extracted **Open Sky Atlas Touring 280713** folder beside **Open Sky Atlas.app** in a writable folder.
3. Open **Restore Touring.command** from the update folder. The installer verifies the source, clones its scenery, adds the new files and checks the new app. Allow time for two full scans. On APFS, the two applications share unchanged disk blocks. Other filesystems may require another 237 GB.
4. Open **Open Sky Atlas 280713.app**. It has a local signature and has not been notarised by Apple. Check the source and read [Apple’s guidance](https://support.apple.com/en-gb/102445) if macOS asks about the developer. Keep the original until you have tested a flight.

## Fly

Choose **Flight → Aircraft…** to fly the LAK-17B FES or G‑CHIG, a Grob G 109 B. For a quick start, pick the warm runway at Lasham and the light westerly. Start with Return and hold **]** for power. The simulator can help with the ground roll and initial climb while the controls are centred. **E** opens the engine panel. **K** stops the engine and feathers the propeller or starts it again. See the [first flights guide](sky/Notices/Lasham%20XC.txt) and the [model references](activity/air/g109b/reference.md).

Keep the whole app on a fast SSD. Under **Flight → Flight setup… → Launch**, select **Airborne release**. Choose any of the 22 Soaring start points and start paused. Press Return to fly. Set the wind to suit the slope. To explore without changing your flight, try the **Ridges and coasts**, **Britain** and **Low-level** scenery tours. Press M to hold a viewpoint, arrow keys to move between stops and Esc to return to your flight.

**Flight → Airspace map… → Download & open map** fetches the current full UK AIP edition directly from NATS, with a prompt and a link to the terms. The app keeps a local copy for the current 28-day cycle. Renew or remove it in **Flight → UK airspace data…**. The map, planner and cockpit share this source. The airspace layer stays off without a valid current file. No UK chart ships with this build. See [coverage and limitations](sky/Notices/Airspace.txt) and [distribution notes](airspace/Reuse.md). This is a simulation. Never use it for real flight planning, navigation or training.

## National activity

The [activity guide](activity/README.md) covers the traffic, animals, water, sports and human figures. Inspect individual designs with the [model gallery tools](activity/gallery/rebuild.py) and repeat a take with the [countryside camera](activity/film/README.md). The [film guide](activity/film/edition/README.md) covers full-width portrait capture, the 85-chapter edit and G-CHIG’s first flight. The [data notices](activity/credits/Activity%20credits.txt) describe the source datasets. The two aircraft movement notices apply separately from the optional UK AIP download.

## Compile on macOS

Use a Metal-capable Mac, macOS 13 or later, the Apple compiler and SDK and Python 3.12. From the folder containing this README, compile the native program and readers with

```sh
make -C sky -j5 all xcmetal xcviews xcplanner xcairspace xcoutlook xcdepartures aipcheck pavecheck streetcheck cropcheck prefetchcheck edgecheck
```

The executable in `sky/build/verify` needs the scenery and Mac application bundle. The simplest way to develop is to point the build at a complete, signed **Open Sky Atlas.app** from this release and select a new destination. Substitute paths on your drive.

```sh
export SKY_RESOURCES="/Volumes/Scenery/Open Sky Atlas 280713.app"
export ATLAS_DESTINATION="/Volumes/Scenery/Development/Open Sky Atlas.app"
make -C sky -j5 app
codesign --verify --strict --deep "$ATLAS_DESTINATION"
bash sky/Tests/check.sh "$ATLAS_DESTINATION/Contents/Resources" build/verify
```

Keep the original app intact. Each app build creates a separate bundle, updates the executable, shaders, notices and licence, signs locally and verifies the result. Use a fresh output path for another build. On the same APFS volume the builder tries to share unchanged storage using copy-on-write. Budget space for another full app where this is unavailable. The local signature is ad hoc. It provides integrity checks and does not provide Apple notarisation.

## Check the two aircraft

Run `make -C sky -j4 touring-check` for the headless flight, engine, sound, contact, glide, session and replay checks. Run `make -C sky touring-ui` on a Mac with an active graphical session for the offscreen controls check. The optional `make -C sky touring-field SKY_RESOURCES="$ATLAS_DESTINATION/Contents/Resources"` runs the mapped flight trials. Use `make -C sky touring-lasham SKY_RESOURCES="$ATLAS_DESTINATION/Contents/Resources"` to test the apron, hangar obstacles and runway in each of the four launch configurations. Reports are in `sky/build/verify/touring`.

## Check the running landscape

From the project root, use the app you built above. The street checks scan all mapped junctions and the pavement reader exercises occupied pages. The visual check uses the simulator’s own Metal renderer. It produces 114 PPM files and a report in an empty folder. The separate pilot sequence advances the flight model. Both image checks are local and use no flight records or airspace. Allow 1 GB of free space and install NumPy for the tour report.

```sh
resources="$ATLAS_DESTINATION/Contents/Resources"
sky/build/tests/AtlasStreets "$resources"
sky/build/tests/AtlasPavements "$resources"
sky/build/tests/AtlasPrefetch "$resources"
sky/build/tests/AtlasRoadEdges "$resources" 2400
sky/build/AtlasCereals "$resources"
MTL_DEBUG_LAYER=1 python3 -m atlas.tour_check ./AtlasTours --resources "$resources"
MTL_DEBUG_LAYER=1 python3 sky/Tools/Inspect.py "$resources" atlas/final_pilot.txt ./AtlasFlights
MTL_DEBUG_LAYER=1 python3 sky/Tools/Inspect.py "$resources" atlas/wheel_passes.txt ./AtlasWheels
MTL_DEBUG_LAYER=1 python3 sky/Tools/Inspect.py "$resources" atlas/hill_passes.txt ./AtlasLighting
```

AtlasPrefetch builds both detail layers in parallel with the background loader at 22 sites. The result must agree down to the vertices of each road, garden, building and tree. AtlasRoadEdges follows the four lines west of Basingstoke and a repeatable sample of the national road and rail network. It checks how two adjoining surveys project the same route onto their own terrain, including changes in grid spacing. Pass the sample size per group as the second argument. The test also checks all 256 combinations of wet and dry neighbours on shared edges and corners. It requires both sides of the previously interrupted road to produce real geometry.

The cereal check compares 262,144 positions against the ground image generator, checks the shoulders of paired wheel tracks and measures moving plants at fixed viewpoints. Run `sky/build/AtlasCereals` without a resource folder to run just the wheel geometry test. The 12 wheel views look along and across tracks at six sites. These marks are inferred from field bearings. Their exact locations and dates are artistic choices.

The lighting test holds the time fixed and moves by the smallest representable camera steps on either side of each terrain light boundary. It checks the whole frame and its four quarters. This includes a low pass over a bridleway where rounding used to displace a shadow for one frame. The graphics chip now reads both map centres from the same values used to draw the maps.

To run individual tours add `--tour ridge`, `--tour britain` or `--tour low`. Use a different output folder for each run. The camera tests check loading and image content. Inspect the saved views for aesthetic judgement. See [airspace development](airspace/README.md) for the separate download and geometry checks.

## How Atlas builds the landscape

* The [national grid](atlas/domain.py) retains the original XC block IDs and extends them to 1,968 blocks of 12 × 12 km. The [terrain builder](atlas/terrain.py) combines satellite colour, ground and surface surveys, mapped roads, water, vegetation, fields, settlements and coasts. Offshore and mixed coastal blocks include sea.
* [Survey selection](atlas/sight_review.py) considers terrain visible from simulated flight heights. It uses a private current AIP extraction and aggregate route evidence, including several years of BGA Ladder flights. These are production inputs. A pilot never needs to provide a track or airspace file to use the scenery.
* [Fine relief](atlas/native.py) and the [relief codec](atlas/codec/) preserve local terrain and vegetation returns where available. The [coverage check](atlas/preflight.py) measures those areas separately from the national layer. Surface and ground coverage varies, especially in Scotland.
* [Crops seen up close](sky/src/FieldLife.hpp) use seasonal side shoots, a wind response, and shorter growth in the worn part of a track. The [wheel positions](sky/src/AtlasTramlines.hpp) use the same rules as the [ground imagery](atlas/surface/drill.hpp). These changes affect the appearance of the crop. Landing behaviour still uses the mapped field classes.
* [Surface pages](atlas/surface/) combine measured colour and generated features across seasons. One metre describes a sample spacing in the close rendering. Satellite dates, crop types, path wear, house divisions, individual gardens, landmarks and trees all include approximations. The close and distant views use different resolutions.
* See [paths and boundaries](atlas/turf/README.md), [crops](atlas/crops/README.md), [gliding clubs](atlas/clubs/README.md), [towns](atlas/towns/README.md), [house materials](atlas/houses/vernacular/README.md) and [coastal features](atlas/monuments/maritime/README.md). [Release checks](atlas/delivery.py) tie the finished resources to the build reports. [ZIP verification](atlas/archive.py) reads each file back and checks its digest, size and permissions.

This kit includes the native source and production tools. Building the app from existing scenery uses the Python standard library. Rebuilding the landscape is a separate project requiring the original assets, compatible source editions, package dependencies in `requirements.txt`, prior survey caches and substantial working storage. Some scripts describe earlier stages in the series. No raw survey cache, private flight record, private AIP file or previous installation is bundled in this source kit. Paths under `/Volumes/Scenery` in examples refer to your own working drive.

### Roads, paths and aerial agreement

The following checks apply to a full scenery production tree. Set `XC_CACHE` to the working survey cache, `XC_ORIGINAL` to the original resources and `ATLAS_PACK` to the working Atlas directory inside the pack. Run against a development copy. The first two commands write the pedestrian layer under the working tree. They expect licensed regional OpenStreetMap extracts under `$XC_CACHE/vector` and the matching block grid. The path audit checks a previously generated Access.bin. The registration test samples real encoded ground panels, measures tramline contrast over mapped crop rows, and checks both horizontal and vertical boundaries.

```sh
python -m atlas.pavements --jobs 4
python -m atlas.pavement_pack "$XC_CACHE/../pack/Houses/Pavements.bin"
python -m atlas.path_audit
python -m atlas.surface.test_registration --release
```

## Sharing

Keep the software licence and all data credits with the app and source. The Open Sky non-commercial licence and the separate licences of the data sources both apply. Respect the database licences described in the scenery credits. Keep any downloaded AIP copy on the user's device. Review the [distribution notes](airspace/Reuse.md) before sharing or changing how airspace is loaded.
