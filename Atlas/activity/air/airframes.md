# Aircraft shapes and motion

The flow tables choose a generic category, speed and route. A stable synthetic number then picks a related airframe, colours and trim. This keeps the same aircraft in view as time, distance and direction change. These are original approximations. Aircraft dimensions guide the geometry, while the airline mix, local paint and the timing of gear and flaps are illustrative. No real flight identity, in-service airline art or manufacturer's drawing ships in the meshes.

## Reference sizes

| Profile | Length × span in metres | Features used in the model |
| --- | --- | --- |
| [ATR 72](https://www.atr-aircraft.com/wp-content/uploads/2020/07/Factsheets_-_ATR_72-600.pdf) | 27.17 × 27.05 | High wing, short nacelles, narrow track and wheel fairings next to the belly |
| [Dash 8](https://dehavilland.com/wp-content/uploads/2025/01/DHC_Dash8_SpecSheet_v9_DIGITAL.pdf) | 32.83 × 28.42 | Six-blade propellers, narrow cabin and main gear folding back into long engine pods |
| [A320](https://www.aircraft.airbus.com/en/aircraft/a320-family/a320neo) and [A321](https://www.airbus.com/sites/default/files/2024-07/Airbus-A320%20Family-Facts-and-Figures-July-2024.pdf) | 37.57 or 44.51 × 35.80 | Stretched cabin with common nose, windscreen, fin and upturned wingtips |
| [A330](https://www.aircraft.airbus.com/sites/default/files/2025-12/AC_A330_20251201.pdf) | 63.66 × 64.00 | Wider track, two-axle bogies, low-slung engines and a long tail taper |
| [A350](https://www.aircraft.airbus.com/en/aircraft/a350/a350-900) | 66.80 × 64.75 | Deeper cabin, swept tips, rounded radome and dark cockpit surround |
| [Skyhawk](https://cessna.txtav.com/-/media/cessna/files/product-cards/piston/skyhawk_product_card.pdf) | 8.31 × 11.00 | Sloping engine cover, right and left doors, rear quarter glazing, flattened lift struts, fixed gear |
| DR400 tug | 7.10 × 8.72 | Existing launch model shared with light traffic. Closed end sections and the rounded leading edges meet at single vertices |
| [ASK 21 training family](https://www.alexander-schleicher.de/en/flugzeuge/ask-21-b/) | 8.34 × 17.00 | Long tandem canopy, broad wing and close-fitting tip rollers. The other single and tandem club models are generic 18 m designs |

## Distance and contact

The airliner mesh has three resolutions before the atmospheric renderer takes over. The latter receives the selected wingspan, bank and grade. The near and middle levels share the principal section positions, wing breaks and wheel centres. An approach extends the first stage of flap from 18.4 km out, begins lowering the gear at 11.64 km, and finishes flap extension about 6.65 km out. Departing aircraft retract the gear between 403 m and 1.13 km of progress. The maintenance apron uses a rigid three-point fit to local ground with the same nose and axle stations as the single-aisle model.

The sailplane cabin loft goes through the rail, canopy and nose in one continuous surface. The wing uses a separate airfoil, a flush brake cover and a replaceable tip skid or wheel. The launch grid keeps the previous alignment of the main, tail and dropped tip. Full detail includes a vent, pressure probe and rear controls. The gallery uses opaque inspection glass for a consistent outline. Transparent panes and seated pilots enter in close simulator views. The gallery counts geometry before placement, lighting, the pilot and the optical propeller effect.

## Verification

* `check.cpp` visits all 18 exhibits at three resolutions. It also checks 900 poses, including the transparent cabin, gear travel, control deflections, moving propellers and contact heights. The run covered 2,525,911 triangles with zero collapsed or non-finite results. Ground fits use 100 combinations of heading, slope, side and airframe.
* `verify.cpp` tests the installed tables, reciprocal flow, motion continuity, terrain, night and day occupancy, sky and near meshes. On this machine the latest central London drawing test peaked at 4,662 vertices. This is a preparation measurement and does not measure display frame time.
* `sightings.cpp` samples the existing schedule. `cameras.py` chooses an indexed encounter, saves its actual mode and writes a camera relative to the aircraft. When a requested mode is absent it selects another sighting of that airframe at that location. Use the recorded mode when captioning.
* The gallery includes four views per subject, three additional distance views and 12 pairs using the same earlier camera. Four-direction silhouette overlap at medium detail averaged about 97 percent and at distant detail about 93 percent. A low score calls for inspection of the affected view.

