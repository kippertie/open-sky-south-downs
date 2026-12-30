# Two-wheel silhouettes and rider fit

The fourteen types use purpose-built meshes. Dimensions are in metres in `RoadRiders.hpp` and differ by class. The reference machines supply proportions. The models use their own fairings, paint, lamps, hardware and luggage.

| Study | Reference dimensions and how they affect the shape |
|---|---|
| [Honda CB650R](https://www.honda.co.uk/motorcycles/range/street/cb650r/specifications-and-price.html) | The roadster has a 1,450 mm wheelbase and an 810 mm saddle. Exposed headers, compact tail and a headlamp close to the forks give it a different profile from the faired machines. |
| [Honda PCX125](https://www.honda.co.uk/motorcycles/range/scooter/pcx-125/specifications.html) | 1,315 mm wheelbase and a 763 mm saddle. A 110/70 tyre on a 14-inch wheel and a 130/70 on a 13-inch wheel give similar outside diameters. The space between the forward leg shield and seat is open. |
| [Yamaha Ténéré 700 technical sheet, p. 4](https://cdn2.yamaha-motor.eu/prod/product-assets/2025/XTZ700/Factsheets/2025-XTZ700_en-GB.pdf#page=4) | The adventure fit has a 1,595 mm wheelbase, 875 mm saddle, 90/90-21 front and 150/70-18 rear proportions. Look for the higher front axle, separate beak, tall lamp housing, screen and hard panniers. |
| [Trek Domane AL, size 56 geometry](https://www.trekbikes.com/gb/en_GB/bikes/road-bikes/performance-road-bikes/domane/domane-al/f/F221-5/domane-al-5-gen-4/80404/) | The road frame uses a 1,018 mm wheelbase, 78 mm crank drop, 420 mm nominal chainstay, 377 mm reach and 591 mm stack. The drops curl 121 mm below the bar top and flare below the brake hoods. Each other frame has its own bottom bracket location. |
| [Holliday and Swart on road cycling positions](https://www.sciencedirect.com/science/article/pii/S2666337621000093) | Shoulder, elbow and wrist centres give a visual posture reference for the riders on the hoods. An upright town rider or motorcyclist uses a different posture. |

Each vehicle has three torso and arm fits. Clothing, helmet finish and frame colours vary separately. Rider shape, riding position and wheel contacts persist through all four distance bands. The rigid frame and fixed rider are cached independently, with only the cyclist’s crank and legs rebuilt during a pedal turn.

## Testing

From the source directory, run the following geometry checks.

```sh
clang++ -std=c++17 -O3 -Isky/src -DSOUTH_DOWNS_PILOT -mmacosx-version-min=13 activity/roads/riders.cpp -lz -o /tmp/atlas-rider-check
/tmp/atlas-rider-check
```

The test covers 24,192 leg positions at four detail levels, including all three builds and both sides. In the current pose set the drop-bar elbows flex 25.9–27.5° and the longest hip-to-ankle reach is 834.4 mm. The centres of the arms, legs and contacts agree across detail levels. The tyre test covers 4,032 banked poses and sloping roads. The largest difference is 2 mm on the flat test and 12 mm on the sloping test.

The complete cache of uncompressed vertex data for all types, tiers and builds occupies 23.4 MB before memory allocator overhead. The closest models range from 4,378 to 6,579 triangles. The most distant use 260–366. These are diagnostic memory and geometry costs. The scenery distribution stores the model code and traffic data.

