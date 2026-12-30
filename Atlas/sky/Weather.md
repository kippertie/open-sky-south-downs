# Weather & flight setup · Open Sky 0.28.7 (build 2807)

Press **W** in flight or while paused. On **Sky**, choose a starting point and adjust the wind, shear and cloud base. Shear is the wind change over 1,500 m. Auto base lets humidity set the condensation level. A manual target adjusts the water available to rising parcels. Moisture on **Air** still affects the chance of precipitation and deeper cloud. A target above the working height can leave a blue sky.

**Air** sets the starting temperature and moisture offsets, environmental lapse rate, large-scale ascent, ground heating, mixed-layer depth, land–sea contrast and sea-front distance inland at noon. The lapse rate describes how quickly the air cools with height. Increase it for more instability. The moisture offset is relative to the simulator’s seasonal air. Local field bubbles and the source variation number are separate controls.

**Trend** gradually changes those starting conditions. The midpoint is UTC. Half the duration falls either side of it. Ground heating changes in percentage points. **Clear trend** restores a day driven by the starting air and the solar cycle. A new preset resets the trend and wind. An existing manual base carries over when supported. Ridge wind and Single cell are fixed exercises.

Try **Building storms** on 21 June with Auto base. Scrub from 09:00 through 12:15 to 14:30 UTC, then reduce the moisture change on Trend to zero and compare. **Date** changes the date and starting time. Holding the sun fixes illumination while the weather clock advances.

## Arrange the weather screen

- Move **Flight setup**, **Soaring day**, **Air at probe** and **Section** by the dotted grip or heading. Drag any corner to resize. The chart and section have independent width and height. Setup and the probe scale in proportion to keep their controls together. Setup remains in front when panels overlap.
- Use **−** to minimise a panel and its tab at the bottom to bring it back. Click **Soaring day** for the compact time slider. Drag the dots next to the title to move the slider. **Panels** can minimise or restore the group.
- Double-click a dotted grip to reset one panel. Choose **Panels → Reset panel layout** to start over. The app remembers the layout between sessions. If space is tight, the altitude control and Find front move down to the footer.
- Click **Haze on** for a clearer view. Click **Haze off** to return to normal. This setting lasts for the current app session and affects distance haze in the weather screen only. The far edge of the mapped terrain can become visible. Rain, cloud water and the flight weather remain in place. Use normal haze to judge cockpit visibility.

## Inspecting a day

Drag across the chart to set the time. Space runs the day and the speed control changes the rate. Click the Soaring day heading to shrink or expand the chart. Click Details for the legend. The chart fills in on a background worker. Changes to the air mass start a fresh forecast, which can take several seconds. The last sky remains visible while the new one builds.

Drag in the sky to orbit, right-drag to pan, scroll to zoom. Choose **Lift** for thermal paths and use the probe height control. Select a core tag to follow it. **Section** normally cuts along the wind for 2 km either side of the probe. Layers provides the horizontal slice, cloud switch, heat sources and probe profile. U hides the instruments. After moving the probe, choose **Re-centre here** to sample a different area. This allows a stable comparison while moving the camera.

When sea-breeze convergence is active, **Find front** pauses playback and centres a section on the modelled lift axis at your current easting and probe altitude. The sea side is on the left and inland is on the right, regardless of camera heading. Arrows show air motion projected into the section, with short arrows for weak flows and a length limit for strong ones. The probe reads total vertical air motion before glider sink. Shift X exports the section and its direction.

The probe stays in place when you press Play. Change altitude and select Find front again to follow the sloping core. Try 2,000 ft over the sea-breeze start. A high probe can be above the circulation. A weak stretch, a wind blowing inland, or cloud base above the rising air can leave gaps in the line. Compare with 175° at 7 kt. The map marks the surface front. The day's core-lift bars describe thermals within the sampling area, while the section includes the sea breeze itself.

The [SkySight point forecast](https://static.skysight.io/Manual-en.pdf#page=13) and [meteoblue soaring meteogram](https://content.meteoblue.com/en/private-customers/website-help/aviation/thermal-forecast) informed the time and altitude layout. All values come from the simulator. These are simulated conditions for this flight.

- The 49 time columns represent half-hour windows centred on UTC labels. The worker samples every two simulated minutes within 8 km of the selected point. Midnight windows are shorter. The 3D scene is instantaneous.
- Colours show rising air in 100 m bins from sea level to 3,000 m. Pale shading estimates low cloud coverage from the plume volumes. The teal line is the mixed-layer lid. The blue strip at ground level shows the fraction of area and time receiving at least 0.05 mm/h of rain. Upper layers and the tops of tall storms can extend beyond the chart.
- Core lift is the mean of peak rising air in active main thermals, before glider sink. Active density counts those with at least 0.5 m/s of rising air. Formation rate counts new main plumes rising at least 150 m. Both are normalised to 100 km². Small field bubbles are excluded.
- Brokenness estimates loss of plume coherence and overlap through consecutive rising 100 m slices. The buoyancy/shear indicator divides the convective velocity scale by the vector wind change through the mixed layer, capped at 10. These are simulator diagnostics. Ridge wind and the fixed single cell retain their own time controls.
- **Apply weather** keeps your position and replay track. **New flight** opens Launch, where **Start paused** starts a fresh track. **Try at probe** starts a temporary flight. Press W there to return to the visualiser and Esc to return to your original paused flight. Turnpoint imports remain personal settings.

## Flying keys

| Pair | First key | Second key |
| --- | --- | --- |
| A / Z | Flaps up | Flaps down |
| S / X | Trim nose down | Trim nose up |
| D / C | Close airbrakes | Open airbrakes |

Trim responds while held. Airbrakes move in 10% steps and repeat. B gives momentary full brake. Q centres trim. The arrow keys control pitch and roll. Option with left or right arrow operates rudder. Backtick cycles zoom. Shift-backtick reverses it and Option-backtick switches maps in navigation view. Option-X exports CSV and Option-C toggles cockpit. WASD remains available for moving the weather camera. Replay retains its navigation keys.
