# Local and mainline rail

The appearance and operating lengths approximate British stock. Liveries and formations are illustrative. A line class selects plausible equipment, without claiming a specific train, operator or timetable uses a particular line. Existing service limits, rack direction tags, gauge buckets and mapped route restrictions still apply.

## References for proportions

* The [Class 158](https://eversholtrail.co.uk/fleet/class-158-freight-same-category/) provides the proportions of the 23.23 m regional two-cab set, end doors and split front glazing. The [Class 357](https://angeltrains.co.uk/fleet/class-357/) informed the wide windscreen, the two double doors, the line of the roof and the 20.02 m spacing. The Arun Valley service uses the latter body without an overhead collector.
* [Hitachi intercity stock](https://www.hitachirail.com/products-and-solutions/rolling-stock/intercity-trains/class-800-series-800-810/) informed the tapered windscreen, long nose and window spacing. The simulator uses a common 25.94 m pitch. The leading, centre and cab cars have separate forms.
* The [Croydon Variobahn data sheet](https://foi.tfl.gov.uk/FOI-4043-2324/Stadler%20Website%20Croydon%20Variobahn%20Spec%20Sheet.pdf) provides overall length and proportions. The five parts span 32.37 m. Modules 1, 3 and 5 have wheelsets, while the two door sections hang between them. The joins are short corrugated bellows. A pantograph appears over the short centre section on overhead sections.
* [DB Cargo](https://uk.dbcargo.com/rail-uk-en/our-company/our-fleet) and [VTG](https://uk.vtg.com/products-and-services/fleet) guided the Co-Co locomotive, skeletal wagons, covered cylinders and sloped discharge doors. One deterministic load family per service keeps axle spacing, wagon intervals, bodywork and load consistent. A train can carry several sizes of container. The deck remains open beyond a part load.
* [Swanage Railway U class](https://www.swanagerailway.co.uk/uploads/do_not_delete/sr_31806_colouring_sheet.pdf) informed the 2-6-0 with 6 ft drivers and six-wheel tender. The tender is rigidly positioned behind the engine, an approximation on tight curves. The three large axles share a wheel phase. The connecting rods are constant in length and the pins are a quarter turn apart.
* The [Snowdon Mountain Railway](https://snowdonrailway.co.uk/discover/trains/) provided visual references for the cab, smokebox angle, side tanks and carriage ends. The engine stays downhill. Steam and diesel use different wheel arrangements, roofs and carriages. The centre rack drive and independent running wheels are a visual approximation of the mechanism. Conventional narrow gauge lines have a level boiler, three coupled wheelsets and short carriages. Very small gauges use scaled versions.

Source links are for visual and dimensional reference. No drawings, decals, photographs or models from these pages are bundled.

## Checks

The layout is shared by `RailDimensions.hpp`, `TrafficPlayback.hpp` and the model builders. The leading and trailing bodies are placed on their own route chords. The road and rail survey counts remain separate. Keep the broad-phase search margin at least as long as the largest lead-to-tail centre distance.

Run from the project root on macOS.

```sh
clang++ -std=c++17 -O2 -fblocks -DSOUTH_DOWNS_PILOT -mmacosx-version-min=13 \
    -fsanitize=address,undefined -fno-sanitize-recover=all -Isky/src \
    activity/roads/rail.cpp -lz -o /tmp/sky-rail-check
/tmp/sky-rail-check
```

The test covers 706,998 vehicle positions, 49,152 crank and slider pairs and 9,013,944 vertices at four detail levels. It exercises both directions of rack travel and both overhead and unwired tram variants. A separate run of `audit.cpp` on the installed development data covered 113 areas and 420 clocks each. All road, trail and railway actors combined produced 12,170,394 consecutive positions a frame apart and 12,180,055 identical repeats after a reverse seek. That checks deterministic playback and abrupt position changes. It does not establish a real timetable or conflict-free routing. Gallery comparisons reuse the in-flight meshes, isolating the vehicles and using a fixed light, seed and pose.
