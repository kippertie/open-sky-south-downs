# Walls, front gardens and club terraces

The close layer follows the individual faces from the same building plan as the outer shell. It keeps the shape, entrance, windows, party walls and collision volumes of the house. Most of the work is generated when scenery enters the close range. These are plausible local details. The simulator does not claim a plant, bin or parked car occupies a particular real address.

* WallFoot.hpp follows the terrain along the wall and out across a narrow drip line. It subdivides over changes of slope. Local texture and separate masks give turf, loose stones and earth different edges and an occluded inner strip. Small planting groups, pots, pipes, climbing plants and refuse bins use the free portions of the wall. A door, projected bay or party wall can remove room for a group.
* DownsWallRoom.hpp indexes the local buildings and paths. ReachBuild.hpp checks the national plan, approach, paving and airfield exclusions. The ground at a plant comes from the triangle under the actual root. No building collision shape was enlarged to include a shrub.
* ClubEdges.hpp also handles the gliding club buildings. Service cabinets stay away from aircraft doors. At Lasham, planters stand on paving at the height of the veranda. The oak-coloured benches stand independently on the grass. The variations in cloth, shade, guests and seating are illustrative.
* PlacesRecords.hpp shares the activity catalogue with PlayingFields.hpp. A pitch or court remains a constraint on generated gardens even between games. Evaluate the oriented footprint on adjoining pages, with an ellipse for a cricket oval. Reject an intrusive strip of property paving even when both ends are beyond the boundary. These checks leave the independent public right of way data intact.
* StreetVisibility.hpp subdivides a dense 600 m upload into a 2 × 2 or 4 × 4 grid. Each group includes all three vertices of each face. The 4 m guard covers motion and line expansion. Grouping leaves the CPU geometry and the collision map in place. Close wall fittings have their own 300 m range in national pages. A change in zoom still adjusts the range of the architecture.

## Checks on the development build

WallCheck.cpp rebuilds the close layer with and without space for objects, compares the two and examines the packed vertex fields. Its 30 December run covered 17,581 local buildings and 192,038 buildings from 390 other 600 m blocks around the two lists of camera anchors. This deliberately favours settled areas. Each had a soil, turf or gravel transition. Some form of small furnishing or plant was possible at 13,989 out of 14,347 local homes and 130,943 out of 141,909 homes in the wider sample. These are object counts. The proportion visible from any single camera is smaller.

All 4,691,744 strip triangle centres were between 11 mm below and 88 mm above the sampled ground. Of 23,458,720 extra probe positions, 3,679 fell outside that range. None were more than 135 mm below or 212 mm above the terrain. No zero-area triangles were found in the sampled strips and foliage. The shell test covers 47,925 pairs and the synthetic plan cases.

Fields.cpp tests ground coverage at 1,492,351 points in 61,099 mapped sports areas, including 59,572 probes across page joins. It compares the actual generated gardens with the exclusion disabled and enabled. The count concerns garden triangle centres at least 44 cm inside a pitch. The test cannot detect all edge or canopy intrusions. Supply 1 to sweep all eligible national pages. A larger stride selects a sample plus five retained problem cases. The full run covered 38,282 pages and 859,859,830 resulting garden triangles. The number of overlapping triangle centres dropped from 12,834 on 145 pages to zero across those pages, including the flower bed at Bognor and an obstructing doorstep on page 491027.

Visibility.cpp tried 44,974,080 synthetic camera and group pairs. All 3,021,972 conservatively visible pairs remained in the draw list. The 1080p Full setting in FrameSurvey was measured across twelve matched passes of 84 frames each on an M1 Ultra. Comparing the first wall pass with adaptive fitting and grouping, median submissions for regional scenery fell from 3.91 to 2.05 million triangles. Median GPU time moved from 18.95 to 19.07 ms, and the 95th percentile from 25.50 to 24.69 ms. This is an offscreen, synchronous test after the initial load, before the finishing pass on pipes, terraces and courts. It does not predict the user's display refresh rate or guarantee shorter frame times.

## Repeating the checks

From the source root, point RESOURCES to the full simulator Resources directory, including Activity. Use a private output directory in CHECK.

```sh
make -j6 -C sky common frame-survey atlas-prefetch
for name in WallCheck Fields Visibility
do
    clang++ -std=c++17 -fblocks -O3 -mmacosx-version-min=13 -DSOUTH_DOWNS_PILOT -Isky/src \
        "activity/residences/$name.cpp" sky/build/verify/Land.cpp.o \
        -framework Foundation -lcompression -lz -o "$CHECK/$name"
done
"$CHECK/WallCheck" "$RESOURCES" activity/residences/streets.list activity/residences/towns.list > "$CHECK/houses.csv"
"$CHECK/Fields" "$RESOURCES" 1 > "$CHECK/grounds.csv"
"$CHECK/Visibility"
sky/build/AtlasPrefetch "$RESOURCES"
python3 sky/Tests/Render.py sky/build/FrameSurvey "$RESOURCES" activity/residences/study.list "$CHECK/frames.csv"
```

