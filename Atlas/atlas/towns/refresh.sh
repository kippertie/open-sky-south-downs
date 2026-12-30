#!/bin/bash
# Begin after checking the paired coverage of the selected elevation tiles.
set -eu
cd "$(dirname "$0")/../.."
T=atlas/towns
C=atlas/clubs
G=cache/towns
pairs=( --ea cache/elevation "${XC_CACHE%/Atlas/cache}/elevation" --ceh cache/ceh --wales cache/wales --scotland cache/scotland )
case "$1" in
    civic)
        python -u "$T/survey.py" "$G/towns.sqlite3" "$G/heights.sqlite3" "${pairs[@]}"
        python -u "$T/validate.py" "$G/towns.sqlite3" --surveys "$G/heights.sqlite3" --report "$G/coverage.json" --full
        ;;
    bridges)
        python -u "$T/crossing_profiles.py" "$G/crossings.sqlite3" "$G/crossing-profiles.sqlite3" "${pairs[@]}" --terrain50 cache/vector/terr50_gagg_gb.zip --vector cache/vector
        python -u "$T/validate_crossings.py" "$G/crossings.sqlite3" --profiles "$G/crossing-profiles.sqlite3" --output "$G/crossing-coverage.json"
        python -u "$T/crossing_targets.py" "$G/missing.geojson" "$G/crossings.sqlite3" "$G/crossing-profiles.sqlite3" cache/ceh ../coverage/countries.geojson "$G/missing.geojson" "$G/crossing-landmarks.json" --preserve-areas
        ;;
    clubs)
        python -u "$C/club_heights.py" cache/clubs/clubs.sqlite3 cache/clubs/club-heights.sqlite3 "${pairs[@]}" --terrain50 cache/vector/terr50_gagg_gb.zip
        python -u "$C/validate_clubs.py" cache/clubs/clubs.sqlite3 cache/clubs/club-heights.sqlite3 cache/sites/matches.json cache/clubs/club-coverage.json
        ;;
    *) exit 2;;
esac
