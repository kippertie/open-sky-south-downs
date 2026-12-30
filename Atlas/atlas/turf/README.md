# Turf ground evidence

`from atlas.turf import read` returns complete BNG polygon parts intersecting
the requested window. Coordinates and lengths are metres in EPSG:27700. The
polygon lists are `airfield`, `grass`, `tarmac`, `concrete`, `apron`,
`taxiway`, `gravel`, `parking`, `marks`, and `disputed`; `strips` and
`taxiway_axes` carry line evidence, material, and any supported width.

```python
from atlas.turf import read
data = read(west, south, east, north)
```

Runway widths are drawn from OSM width tags, mapped runway outlines, the
installed `XC/Airfields.tsv`, or named published evidence already represented
in the club catalogue. Widths with no supporting evidence stay `None`. A
separate 18 m corridor follows an OSM grass runway when no cross-section is
mapped, to give the renderer a narrow mowing cue. Each such strip has
`mown_source` set to `provisional 18 m narrow mowing cue; runway width unmapped`;
its `width_m` remains `None` and must not be treated as a measured runway
width.

Only mapped surfaces or those narrow grass cues enter `airfield`. The package
does not turn an airfield boundary into a large mowing polygon. Surface
materials are retained only when explicitly mapped. An unspecified apron does
not become hard surface. The 20,982 m² Dunstable OSM apron is returned under
`disputed`: the current visual proof shows a broad artificial hard rectangle,
and this polygon is excluded from every material list. Review before using it.

`audit()` returns aggregate counts. The local sources are `cache/clubs/clubs.sqlite3`
and, when present, the installed `XC/Airfields.tsv`. The catalogue source notes
and licence distinctions are in `atlas/clubs/README.md`: OSM-derived geometry
is © OpenStreetMap contributors under ODbL 1.0, while installed scenery data
retains its original attribution and licence in the app's `Data-licences.txt`
and `Regional credits.txt`.
