# Gliding-field scenery addition

The addition turns mapped and surveyed club facilities into the same scenery format as the rest of the Atlas. It uses British National Grid and Ordnance Datum metres. Runway evidence is for simulator scenery.

| Output in `cache/monuments/airfields` | Contents |
| --- | --- |
| `Index.bin` | Atlas monument pages with building shapes, close detail, tree and roof masks, and verified building contacts |
| `exclude.json` | Town catalogue UIDs for structures represented by the addition |
| `audit.json` | Input hashes, site evidence, fitted heights, near-detail counts, contact checks, and source credits |
| `perimeters.json.gz` | Local OSM fence, wall, gate and marking evidence used to regenerate the addition |

## Build and merge

Run these from `work/atlas` with the existing club-plan databases and the Atlas Python environment.

```sh
export PYTHONDONTWRITEBYTECODE=1
PY=../env/bin/python
"$PY" -m atlas.monuments.airfields.perimeters \
    cache/clubs/clubs.sqlite3 cache/vector cache/monuments/airfields/perimeters.json.gz --jobs 2
"$PY" -m atlas.monuments.airfields.build --require-perimeters
```

The perimeter extractor reuses its cache while the club database and PBF inputs match. Rebuild the club height sidecar after new paired CEH or other surveys arrive. Then run only the scenery build if the club plans and perimeter inputs are current. The height refresh command is in the [club-plan documentation](../../clubs/README.md).

For the final scenery pack, point `ATLAS_PACK` at the final 10 m terrain directory and pass the final `--native /path/to/Atlas/pack/Ridges`. The compiler otherwise uses the available pack or staged inputs and records its ground support in the audit. `--marks` accepts the `XC/Airfields.tsv` used by the target build and defaults to the installed baseline file. `--legacy` can select an alternate installed resources directory. For a smaller check, pass `--only "Dunstable" --only "Portmoak" --only "Talgarth"` to write into `cache/monuments/airfields/trial`.

Use `--addition cache/monuments/airfields` with the national monument build. Merge the JSON list into the exclusions for other additions before passing the combined list to `region --exclude`. The existing renderer accepts the index. Building envelopes use existing roof, vegetation and contact flags. Narrow vegetation clearances use the vegetation flag. Ground paint and small fixtures are in the close compartment.

The existing animated windsocks and runway markings take precedence where positions coincide. A small number of newly mapped windsocks have fixed relaxed cloth. To animate those later, use the audited BNG coordinates in the existing windsock system and remove their static cloth in the compiler.

## How the scene follows the evidence

- Club structures use mapped OSM and OpenMap Local lines and outlines. A paired bare-earth and surface raster supplies roof heights where available. The fitter reopens the original local surface tile for absolute roof levels across slopes. Tagged height and a compact use-based roof model are fallbacks.
- The verified clubhouse and hangar at Dunstable have a stepped main range, corrugated hangar roof, curved lower terrace, window bands and brick stair range. Portmoak has two long mapped metal hangars, the adjacent documented blister hangar and the measured wings of the clubhouse. Talgarth has separately surveyed clubhouse and hangar outlines. Feshiebridge uses the documentary combined facility identified against a mapped footprint.
- Existing hand-built sites and architecture keep their original placement. This includes the authored ground at Lasham, Parham and Ringmer. The baseline strip and windsock table is checked separately for overlap.
- Apron edge skins follow mapped material and geometry on compatible terrain. Added grass edge cues use tagged or surveyed widths. Other mapped centrelines can carry narrow vegetation clearance. An outline or width is required to place a broader strip mask.
- Fences, walls and gates use actual OSM alignments or anchors. Materials and dimensions follow mapped tags where available. Explicit parking positions and mapped parking surfaces constrain the placement of original static aircraft and trailer shapes. The clearance check uses the entire footprint of each model.
- The audit distinguishes LiDAR-supported heights, field and building use inferred from mapping, and original close details. Publications and source images stay out of the geometry bundle. The daily state of aircraft, trailers, door openings and field markings varies.

## Source acknowledgements

- Map geometry © OpenStreetMap contributors, available under the [Open Database License 1.0](https://www.openstreetmap.org/copyright). Preserve provenance and the applicable ODbL terms for source-derived databases.
- Contains OS data © Crown copyright and database right 2026. OpenMap Local and Terrain 50 are available under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).
- The audit records the selected UKCEH, Environment Agency, Welsh Government and Scottish LiDAR source and licence for each fitted survey. Keep these credits alongside the Atlas credits. [Atlas procedural scenery sources](../../towns/SCENERY_SOURCES.md)
- Contains Historic England public sector information licensed under the Open Government Licence v3.0. The Dunstable assembly uses the listed building's description and mapped footprint. [Historic England listing 1236160](https://historicengland.org.uk/listing/the-list/list-entry/1236160)
- The Portmoak hangar group draws on the operator's facility description and identification of the original blister hangar beside the clubhouse. [Scottish Gliding Centre facilities](https://pilots.scottishglidingcentre.co.uk/airfieldmanual/3._portmoak_airfield_and_facilities) · [Hangar identification](https://pilots.scottishglidingcentre.co.uk/lib/exe/fetch.php/governance/hangar_slot_allocation_policy_dec_2020.pdf)
