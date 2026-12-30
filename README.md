# Open Sky · South Downs

[Watch the film and download the simulator](https://store.kippertie.com/gliding/) · [Earlier Mac downloads](https://github.com/kippertie/open-sky-south-downs/releases/tag/v0.28) · [Licence](LICENSE) · [How to contribute](CONTRIBUTING.md)

I’m John Marchant. I made this sim with AI because I wanted to fly the places I know. What interests me is deciding whether to stay on the ridge, go looking for a climb under a developing cloud, or start picking out a field.

## Open Sky 0.28.7 (build 2807)

[**Download Open Sky 0.28.7 for Mac**](https://github.com/kippertie/open-sky-south-downs/releases/download/v0.28.7/South-Downs-Open-Sky-0.28.7.zip) · [Release notes](https://github.com/kippertie/open-sky-south-downs/releases/tag/v0.28.7) · [Weather and controls](Weather.md)

Quit Open Sky and drag **South Downs Open Sky.app** from the expanded download into Applications. Move your older copy aside first if you want to keep it. The app includes the scenery and has a local signature. Apple has not notarised it. See the [installation guide](https://store.kippertie.com/gliding/) for details.

Try **Flight → Cloud flights → Sea-breeze front**. Press **Return** to fly along the line of lower clouds. Press **W** and choose **Find front** to see where the air is rising. Drag the time chart to watch the clouds change. **Apply weather** keeps your position and track.

- In the weather visualiser, drag the panel headings and corners to move and resize them. The app remembers the layout. **Haze on** clears the distance haze in this view only.
- Press **Y** for Display. High uses Fine clouds. Use the cloud switch to compare the current clouds with those from 0.28.1 in the same view.
- Use **A/Z** for flaps, **S/X** for trim, **D/C** for airbrakes and **Option + left/right arrow** for rudder. Backtick cycles zoom. Press **H** for the full keyboard guide.

### Alternate edition for Great Britain

[**Open Sky Atlas for Mac**](Atlas/README.md) covers mainland Great Britain and the Isle of Wight. Fly the LAK-17B FES or the Grob G 109 B from Lasham and explore another 22 ridge and coastal starts. Atlas is a separate application. You can keep the South Downs installation.

**Large download** · About **229.5 GB** including the national scenery and build 280713 update. Allow **485 GB free** on a fast APFS SSD during installation. The finished Atlas app occupies about **236.4 GB**. The 1.12 GB South Downs download above is still the standard edition.

## What’s covered in South Downs

The South Downs edition of Open Sky 0.28.7 is a single-player sim for Apple silicon Macs running macOS 13 or later. It concentrates on the South Downs and the route north to Lasham. Fly an 18 m flapped glider with an electric sustainer, take an aerotow or start in the air, and try different seasons, winds and cloud conditions. Press **H** for controls and **Y** for detail settings.

There’s plenty I’ve left out. You won’t find a fleet of selectable gliders, winch launches, online multiplayer or worldwide scenery. Weather and traffic are simulated. Some places have had a lot more attention than others. The cockpit is inspired by a LAK-17B FES and the flight model is experimental. Neither the handling nor the instruments reproduce a particular aircraft exactly.

For recreation only. Don’t use this for flight training, navigation, flight planning or performance calculations.

## Build on a Mac

Install Apple’s Command Line Tools and Python 3. Download the [0.28.7 Mac ZIP](https://github.com/kippertie/open-sky-south-downs/releases/download/v0.28.7/South-Downs-Open-Sky-0.28.7.zip) and leave it in Downloads. It supplies the scenery, models and guides. The build compiles the simulator locally and uses the shaders in this checkout. It checks the ZIP before reading the resources. No Git LFS or private workspace is needed.

```sh
git clone https://github.com/kippertie/open-sky-south-downs.git
cd open-sky-south-downs
make -j3 app
open "build/South Downs Open Sky.app"
```

If Safari has expanded the ZIP, or you already have the app, point the build at the installed application instead. For example, with the app in Applications, run the following to build and test.

```sh
SKY_RESOURCES="/Applications/South Downs Open Sky.app" make -j3 test
```

You can also set `SKY_RESOURCES` to the full path of a published 0.28, 0.28.1 or 0.28.7 ZIP. The [cloud tools](Bake/) regenerate the lighting volumes and turbulence field in `build/`. The default build is signed locally. The original app is left untouched. The tests cover launch dynamics, walking and trotting, runner movement automatic detail, terrain, the glider model and woodland. Run `make starts weatherlayout keys cloudbase haze` after building to check the new flight starts, layout, controls and atmosphere. They don’t measure sustained frame rates.

### Where to start

- [Flight](src/Flight.cpp), [aerodynamics](src/Aero.hpp) and [weather](src/Weather.cpp) handle the flight model.
- [Main](src/Main.mm) connects controls, cockpit, flight setup and rendering. [Metal shaders](Data/) control how the scene is drawn.
- [Tools](Tools/) includes selected scenery processing scripts for reference. They need separate survey inputs and Python libraries. Some read Python pickle files, so only use intermediates you created yourself. They are outside the normal build. The full original survey workspace and art projects are not included.

## Sharing and credit

Anyone can use, modify and redistribute this simulator **non-commercially with credit** under the [Open Sky Non-Commercial Licence](LICENSE). Keep the notices and identify changes when sharing. The licence replaces the test-group wording in earlier downloads. A suitable credit is “Open Sky · South Downs by John Marchant — https://store.kippertie.com/gliding/”.

[Map and survey data](Notices/Data-licences.txt), [people](Notices/Crew%20credits.txt), [hands](Notices/Hand%20credits.txt) and [motion](Notices/Motion%20credits.txt) have separate notices. Map features © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Existing third-party permissions remain in place.

## Support

If you enjoy flying here, you can [contribute via PayPal](https://www.paypal.com/donate/?business=john%40Kippertie.com&currency_code=GBP&item_name=Open%20Sky%20%E2%80%93%20AI%20token%20costs) to help cover my AI token costs. The recipient is john@Kippertie.com. It’s entirely optional.
