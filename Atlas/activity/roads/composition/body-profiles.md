# Body profiles in the road fleet

Compare the upper edge of the front wing, the metal at the nose and the start of the screen. A curved bonnet can look high even with the right roof height. Each profile now specifies the nose setback, nose height, scuttle, crown, rear glass and rear lip separately. The grille and lamp family is independent of wheelbase and style of roof.

The first two columns below are the model and its reference for proportions. The next three give nose height, the bonnet above the front axle and the front shoulder, in millimetres. Each cell shows the earlier design → current design, with the visual reference estimate in parentheses. Figures rounded to 25 mm are readings of a photograph. Allow about 50–100 mm for perspective, trim and the choice of panel break. Published dimensions constrain the scale. A reference can supply only part of the design. For example, the three-door electric car supplied roof proportions, and the old saloon supplied the period stance.

| Style | Reference | Nose | Above axle | Shoulder |
| --- | --- | ---: | ---: | ---: |
| hatch | [VW Golf VIII (2020)](https://www.volkswagen.co.uk/en/new/golf/golf-dimensions.html) · [scale](https://esperformance.net/ssp/vw/SSP_706_EN.pdf#page=35) | 830 → 731 (725) | 1034 → 942 (950) | 968 → 868 (875) |
| micro | [Fiat 500 312 (2007 launch body)](https://www.carsized.com/en/cars/fiat-500-2007-3-door-hatchback/) · [scale](https://car-place.co.uk/wp-content/uploads/2020/09/500.pdf#page=158) | 811 → 795 (800) | 1047 → 951 (950) | 980 → 889 (850) |
| small-ev | [MINI Cooper Electric J01 (2024)](https://www.carsized.com/en/cars/mini-cooper-2023-3-door-hatchback-electric/) · [scale](https://www.press.bmwgroup.com/global/article/attachment/T0450128EN/631721#page=1) | 831 → 796 (875) | 1075 → 991 (975) | 1015 → 920 (900) |
| saloon | [BMW 3 Series Saloon G20 (2019)](https://www.carsized.com/en/cars/bmw-3-2018-sedan) · [scale](https://www.press.bmwgroup.com/austria/article/attachment/T0300355DE/437538#page=29) | 860 → 770 (775) | 1037 → 928 (950) | 966 → 851 (875) |
| estate | [Škoda Octavia Combi NX (2024)](https://www.carsized.com/en/cars/compare/skoda-octavia-2024-estate-vs-volkswagen-golf-2024-5-door-hatchback/) · [scale](https://cdn.skoda-storyboard.com/2024/05/Octavia_technical_data_EN_842ba18d.pdf#page=12) | 844 → 751 (750) | 1046 → 941 (950) | 981 → 864 (850) |
| crossover | [Nissan Qashqai J12 (2021)](https://www.carsized.com/en/cars/compare/nissan-qashqai-2021-suv-vs-bmw-3-2022-sedan/) · [scale](https://europe.nissannews.com/en-GB/releases/release-73a46e6e1723cbab2b602c8f331a5700-all-new-nissan-qashqai-elevating-the-drive-1) | 999 → 904 (900) | 1161 → 1111 (1150) | 1096 → 1016 (1025) |
| utility | [Land Rover Defender 110 L663 (2020)](https://www.carsized.com/en/cars/land-rover-defender-2019-offroader-110/) · [scale](https://jlrnewsroom.media/wp-content/uploads/2019/09/20MY-Defender-Tech-Spec-110.pdf#page=1) | 1219 → 1162 (1150) | 1315 → 1288 (1350) | 1249 → 1246 (1300) |
| small-van | [VW Caddy SWB SK (2020)](https://www.carsized.com/en/cars/volkswagen-caddy-2020-4-door-van/) · [scale](https://www.volkswagen-vans.co.uk/idhub/content/dam/onehub_nfz/importers/gb/downloads/brochures/caddy-life/caddy_life-brochure.pdf#page=23) | 907 → 895 (900) | 1150 → 1081 (1075) | 1104 → 1007 (975) |
| classic | [Ford Cortina Mk II 1600 GT (1968)](https://www.retrosporting.com/ford-cortina) · [scale](https://historicdb.fia.com/sites/default/files/car_attachment/1601065801/homologation_form_number_5185_group_1.pdf#page=5) | 872 → 733 (725) | 969 → 819 (825) | 903 → 779 (800) |
| older-estate | [Volvo 850 estate (1996, R example)](https://www.ukcardata.co.uk/c/p674mrh-1996-volvo-r/) · [scale](https://volvoclub.org.uk/history/850est.shtml) | 917 → 760 (725) | 1014 → 916 (950) | 949 → 862 (800) |

Measure at nominal ride height. The crown value in the test is the maximum centreline deviation above the chord from nose to windscreen. Use the same method on both editions. Across 55 profiles the median fell from 51 mm to 15 mm. The arch check samples the actual wheel opening and requires clearance under the shoulder. The parked fleet checks all selectable styles against the bay and keeps the driver's seat empty.

From the development project root run the following checks.

```sh
for test in profile cars parking commercial
do
    clang++ -O3 -std=c++17 -DSOUTH_DOWNS_PILOT -Isky/src "activity/roads/$test.cpp" -lz -o "/tmp/atlas-$test" || exit 1
done
/tmp/atlas-profile > /tmp/atlas-body-profiles.csv
/tmp/atlas-cars /tmp/atlas-models.tsv
/tmp/atlas-parking
/tmp/atlas-commercial
```

The material used for closed passenger compartments carries local coordinates. The reflection, seats and driver are shaded through the same panes in the inspection camera and Metal flight view. Open cars have a physical cockpit and are omitted from unoccupied bays. Plates use decorative incomplete strokes and the body meshes are original.

## Wheel centres and occupants

Each of the 55 profiles selects one of 11 wheel families. A narrow tyre and polished cap, pressed van wheel, split alloy and aerodynamic wheel cover have different rim diameters as well as different faces. Bolt patterns are decorative. Two levels resolve the rotating face. Below that the profile, rubber and average centre tone do most of the work. The stock model is immutable. Only the instanced face turns, using the distance travelled divided by rolling radius. Tyre contact, concentric rings and the calliper stay put. A speed-dependent exposure approximation draws the spokes and the brake face towards the same average tone above seven spoke crossings a second. It does not simulate a camera shutter. The driver's head, seat and head restraint are shaded in the painted glazing, with distinct positions and no driver in parked cars.

Build `wheels.cpp` in the same way as the body tests and run it without arguments. The rotational sweep checks all four centres on 21,120 placements. Run `python activity/roads/spin.py /tmp/spin --render /path/to/Exhibit` from the project root to check stationary, slow and fast faces with the gallery renderer. The control is the same geometry and travel with exposure disabled. At 26 m/s over eight samples the median ratio of frame difference RMS in changing wheel pixels was 0.321. The 2 m/s sample still resolves individual spokes. This studio test measures temporal contrast at 30 fps and one camera angle. It does not guarantee freedom from aliasing in a moving view.

## Commercial wheel faces

The same principle applies to buses, lorries and emergency vehicles in `CommercialRims.hpp`. For each axle, a pair of close wheel faces keeps its own rolling radius. The trailer uses its own orientation through a bend. The eight vent holes and studs turn with distance. Their contrast against the body of the wheel falls with speed to limit strobing. The simpler levels retain circular wheels without the moving vent detail. This reuses the existing triangles. It approximates the distances travelled by the inside and outside wheels with the centreline travel of the vehicle.

`commercial.cpp` checks 25 body and chassis variants over 6,660 poses, including changing gradient and articulated combinations. At the last check 1,004,400 transformed wheel-face vertices agreed with the expected rotation to within 0.000002 metres. The maximum triangle counts across the four levels from furthest to nearest were 306, 840, 2,732 and 6,238.
