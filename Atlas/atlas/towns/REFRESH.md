# Refresh paired elevation observations

Run after the local DTM and DSM collectors complete their paired coverage audit. The UKCEH reader can also sample the current sparse snapshot during an active download. For a final build, wait until both offset tables and raster payloads stop changing. The complete Welsh mosaic pair consists of `wales_dtm.tif` and `wales_dsm.tif`. The Scottish footprint inventory should describe the completed tiles to be sampled.

The following commands run from the Codex workspace. The supplementary Environment Agency path is the project's existing previous-release cache.

```sh
PY=work/env/bin/python
A=work/atlas/cache
T=work/atlas/atlas/towns
C=work/atlas/atlas/clubs
G="$A/towns"
PREVIOUS="/Volumes/Scenery"

"$PY" "$T/survey.py" "$G/towns.sqlite3" "$G/heights.sqlite3" \
  --ea "$A/elevation" "$PREVIOUS/elevation" --ceh "$A/ceh" --wales "$A/wales" --scotland "$A/scotland"
"$PY" "$T/validate.py" "$G/towns.sqlite3" --surveys "$G/heights.sqlite3" \
  --report "$G/coverage.json" --full

"$PY" "$T/crossing_profiles.py" "$G/crossings.sqlite3" "$G/crossing-profiles.sqlite3" \
  --ea "$A/elevation" "$PREVIOUS/elevation" --ceh "$A/ceh" --wales "$A/wales" --scotland "$A/scotland" \
  --terrain50 "$A/vector/terr50_gagg_gb.zip" --vector "$A/vector"
"$PY" "$T/validate_crossings.py" "$G/crossings.sqlite3" \
  --profiles "$G/crossing-profiles.sqlite3" --output "$G/crossing-coverage.json"
"$PY" "$T/crossing_targets.py" "$G/missing.geojson" "$G/crossings.sqlite3" \
  "$G/crossing-profiles.sqlite3" "$A/ceh" work/atlas/coverage/countries.geojson \
  "$G/missing.geojson" "$G/crossing-landmarks.json" --preserve-areas

"$PY" "$C/club_heights.py" "$A/clubs/clubs.sqlite3" "$A/clubs/club-heights.sqlite3" \
  --ea "$A/elevation" "$PREVIOUS/elevation" --ceh "$A/ceh" --wales "$A/wales" --scotland "$A/scotland" \
  --terrain50 "$A/vector/terr50_gagg_gb.zip"
"$PY" "$C/validate_clubs.py" "$A/clubs/clubs.sqlite3" "$A/clubs/club-heights.sqlite3" \
  "$A/sites/matches.json" "$A/clubs/club-coverage.json"
```

The town and bridge jobs can run concurrently, with the club job following. Each database replaces its previous snapshot atomically and records the geometry catalogue hash. Shape UIDs and existing reader interfaces continue to work. Check that `coverage.json` and `crossing-coverage.json` refer to the refreshed outputs before selecting measurements for a bake. The bridge summary reuses the same published elevation request areas.
