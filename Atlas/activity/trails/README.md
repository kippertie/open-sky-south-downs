# Trail users and gallery

The existing trail and bridleway geometry supplies position, direction, distance travelled and the ground slope. Walker and hiker outfits use stable seeds for coat, trousers, hat, boots, body build and pack fittings. Roadside and trail gear includes open and raised hoods, fleece and waxed layers, small day packs, framed long-distance packs, rain covers, fitted straps, bottles and mats. Trekking poles match the slope and hold position during contact. A minority of suitable national walking parties include a shorter follower. National hiking routes favour hill packs and cold-weather layers.

Solo runners use the scheduled route speed. Suitable national public or popular trails can stage them, with a stable departure selection, straight-path pacing and the original route visibility and terrain checks. The bridleway rider follows a four-beat walk. Each stance fixes the hoof on the local grade and a two-link leg solution follows the hoof through the swing. The bit, reins, rider’s hands, seat, stirrups and boots share the saddle pose. The walk follows the [IFCE description of the horse’s gaits](https://equipedia.ifce.fr/en/equipedia-the-universe-of-the-horse-ifce/equestrian-instruction-and-teaching/didactics-and-equestrian-techniques/interdisciplinary-principles/the-horses-gaits-definitions-and-figures). Local walkers still animate on the same distance clock and use the recorded walking cycles.

The eight dog forms have distinct anatomical proportions, ears, tails and coat patterns. Representative examples include a collie’s brush, a Labrador’s thicker tail, a spaniel’s feathered drop ears, a short-legged corgi and a fine-boned whippet. Their trot is driven by route distance and breed-sized steps. National companions sample their own lead position and tangent along the route, including around bends. They use the same land, walkable surface, building and ground-height checks as before. Their sniffing, collar, ear and tail cues vary with a stable seed and simulation time. Swept skin sections carry the limb joints and shoulder mass, with separate profiles for the brisket, head, paws and tail. The coat modeller splits close triangles at curved marking boundaries. A lead connects the live hand and collar on a subset of walks. It moves with the individual poses even on bends. Walkers already using both poles let dogs run free. The gallery pair uses the same lead. In the closest field views, new soft contact shadows underneath supporting feet, hooves and paws fade during the lift.

Close trail users, packs and dogs outside the original area subtract the camera position in double precision before putting vertices into the main scene mesh. Camera, terrain and path queries use absolute positions. The renderer restores its close-creature lighting for prelit trims, cloth, and fur. Original local scenes retain their scanned wardrobe and ground-contact shadows.

## Fitting the clothing

The British body dimensions in Pheasant, *Bodyspace*, table 2.3 distinguish outside shoulder breadth from the distance between the shoulder joints. The procedural coat, sleeve socket, upper arm and strap now use the same body measurements. Build, depth, width and shoulder padding vary independently. The child has a relatively larger head and narrower shoulders, with less bulk in the arms. The posed upper shoulder band for the young hiker measures 328 mm in the review pose, and that of the runner measures 455 mm. Measure the upper shoulder band in matching poses with `measure.cpp`. That slice of a clothed figure is a modelling check. It is sensitive to pose and clothing.

Clothing seeds derive from party identity and member number, independently of visibility. A small deterministic search avoids a second member choosing an indistinguishable jacket. In a sample of 50,000 groups of four, 21,378 of 300,000 within-group pairs shared the same base colour before this adjustment. None shared it in the revised sample. The visual combinations remain approximations.

## Gallery

Include `TrailExhibit.hpp` and link `Life.cpp` with `Land.cpp`. Call `trailshow::draw(mesh, variant, seed, phase)`. The function appends production geometry in metres, with +X forward, +Y left and +Z up. Ground is Z=0. Phase 0–1 describes one repeat. The `Style` overload takes an origin, heading, scale and sun vector. IDs 0–11 cover walkers, one runner, the dog-walking pair, a family group and the bridleway rider. IDs 16–23 cover dogs. The dog-walking exhibit adds a lead from the walker’s posed hand to the collar.

The [gallery manifest](../../../check/trails/gallery.json) records all 20 subjects, stable trail-prefixed codes, suggested seeds and poses, alternate seeds and measured bounds. The [walkers](../../../check/trails/walkers-proof.jpg) and [dogs](../../../check/trails/dogs-proof.jpg) appear in CPU proof sheets.

| Variant | Subject | Seed | Pose |
|---:|---|---:|---:|
| 2 | Long-distance hiker | 2157 | .29 |
| 3 | Raised rain hood | 675 | .33 |
| 5 | Trekking-pole walker | 7194 | .40 |
| 7 | Fell runner | 1130 | .49 |
| 9 | A walker with a dog | 2389 | .37 |
| 10 | Family on a trail | 3292 | .39 |
| 16 | Border collie | 120 | .22 |
| 17 | Labrador retriever | 301 | .58 |
| 18 | English springer spaniel | 677 | .35 |
| 22 | Beagle | 1097 | .43 |
| 23 | Dachshund | 751 | .44 |

## Build and validation

From the Atlas checkout, a standalone test or manifest generator can be linked with C++17 through the same source entry point as the simulator.

```sh
clang++ -O2 -std=c++17 -fblocks -DSOUTH_DOWNS_PILOT -I sky/src -I sky/Data activity/trails/gallery.cpp \
  sky/src/Life.cpp sky/src/Land.cpp -lz -Wl,-dead_strip -o ../check/trails/gallery_manifest
../check/trails/gallery_manifest > ../check/trails/gallery.json
```

For the geometry and precision checks, compile `verify.cpp` in place of `gallery.cpp`. The test samples 29 phases at three seeds for all 20 gallery entries. It verifies normals, reference geometry, animation, repeatable seeks, placement at high northings and mesh budgets. In the 735 km simulator-northing example, camera-relative coordinates avoided up to 44.8 mm of roundoff. The latest run checked 27.65 million vertices. The sample walker used 18,096 vertices under close zoom and 594 at cruise distance.

- The planted shoe contacts on checked slopes up to 39% agreed to within 2 mm of the test plane. Pole lengths stayed within 1.124–1.205 m. The planted tips and 30,040 planted hoof samples stayed fixed as the subject advanced.
- Across 480 companion draws, the dogs used up to 588 vertices at 280 m, 2,634 at 95 m and 11,118 at 20 m. The largest gallery dog used 11,214 vertices. The 512 planted paw samples agreed with the local plane within 1.40 mm. The 8,192 tests of leg lengths included the short-legged breeds and the 320 lead samples spanned 0.86–1.54 m from hand to collar.
- The plane tests isolate the gait from terrain sampling. Close views in the simulator check for differences between the local plane and the rendered path, for example across a steep bank.

The standalone `verify_schedule.cpp` can be compiled with the same include paths and zlib. Pass the Atlas Resources directory with Activity/Routes.bin and Activity/Movements.bin. The check samples the installed national scheduler directly. The 640-block run observed 75,439 walker draws, 64,252 hiker draws and 1,506 solo runner draws, at 2.09–3.05 m/s for runners.

A future national path resurvey can improve continuity at tile transitions by joining matched endpoints that share a mapped public route, preserving the existing shore, tunnel, roof and airfield checks. Trail actors can use those longer connections through the current route and movement inputs.

The original canine models use the [Royal Kennel Club breed standards](https://www.royalkennelclub.com/breed-standards/) as silhouette and coat references. Path data is © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. The Atlas walking cycles and the runner’s 08_01/09_01 blend use the [Carnegie Mellon Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/), supported by NSF EIA-0196217.
