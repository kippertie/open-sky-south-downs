# Current UK AIP viewer

[Flight guide](../sky/Notices/Airspace.txt) · [Scope and terms](Reuse.md)

The release contains no airspace. Flight → Airspace map offers the user the UK ICAO AIP dataset published by NATS. The app makes a single HTTPS request for the current full file only after the pilot selects Download. It calculates the current 28-day interval in UTC. It never follows a “latest” link, fetches an AIRAC delta, imports a sample chart or silently switches to an expired edition.

The native reader in sky/src/AtlasAIP.mm bounds both compressed and expanded sizes. It checks the expected full XML and SHA-256 member names and contents, disallows entities and network lookups, and reads AIXM 5.1 baseline features using the system XML library. It reads the AirspaceVolume bounds separately from associated class levels and preserves their units. The loader enforces coverage thresholds and rejects unresolved geometry. AtlasGeodesy.hpp interpolates geodesics, WGS84 arcs and circles before converting to the same local grid as the terrain. Shared coastal paths are clipped at their published joins. The map, height pin, route profile, task planner and cockpit read the same immutable chart.

## Checks

Build on macOS with the command line tools.

    make -C sky aipcheck
    sky/build/tests/AtlasAIP <private-archive> /dev/null <UTC-unix-time-within-cycle>

The default test date is 24 December 2026. For UI checks supply a locally obtained current archive and existing scenery.

    make -C sky xcairspace
    sky/build/XCAirspace <resources> <private-test-output-directory> <private-archive>

The UI test exercises twenty height settings, filtered intersections in three directions through each layer, task, map and N1 views. Keep the previews private. Tests should fail if a future, damaged, partial or unsupported edition would be accepted. The optional tabular output from the first check is for local verification and the terrain visibility study only. Neither the table nor the study inputs belong in a release.

Before distribution run python airspace/audit.py against the complete application, the source kit and any release archives. Inspect any additional files and documentation manually. No test or build requires a historical Open Sky installation for its airspace.

## Testing what can be seen from soaring height

The viewer and the build use the same date-aware native parser. When renewing the scenery review, use a current full archive you obtained under the publisher's terms. A copy downloaded in Atlas is suitable. Run from the source root, with the project’s private build cache, merged aggregate route counts, gliding-site inventory, regional block lists, terrain and Python dependencies in place.

```sh
make -C sky aipcheck
export XC_ORIGINAL="/Volumes/Scenery/Open Sky Atlas.app/Contents/Resources"
export XC_CACHE="/Volumes/Scenery/Atlas/cache"
python -m atlas.sight_review "$HOME/Library/Caches/OpenSkyAtlas/UK-AIP.zip"
```

The review reads the 50 m terrain and uses a 1.2 km sampling grid, 28 bearings, intervening terrain and Earth curvature. Four height and visibility pairs model local ridge flight through high cross-country flight.

| Height above local terrain | Reach | Weight |
| ---: | ---: | ---: |
| 150 m | 7 km | 24% |
| 500 m | 19 km | 32% |
| 1,050 m | 35 km | 31% |
| 1,600 m | 43 km | 13% |

Both runs exclude viewpoints in the selected controlled, prohibited and restricted areas at the simulated altitude. The first run discounts danger areas. The more cautious run removes those viewpoints and those inside ATZs, RMZs and TMZs. The survey selection combines the two results in a 76 to 24 ratio. These are scenery design choices. They make no claim about clearance, availability, activation or pilots’ rights of access. Ground beneath a controlled shelf can still earn detail when it appears in views from elsewhere.

The reader writes the working geometry to a private temporary folder. Two aggregate grids and a verification record stay in the build cache. The coverage check rejects mismatched grids and an expired edition. Neither grid belongs in the app or a shared map. A later airspace update in the app changes its map and section. It does not require the pilot to regenerate the landscape.

