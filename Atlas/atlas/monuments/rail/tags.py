"""Conservative feature and render-attribute selection for railway evidence."""

from __future__ import annotations

from dataclasses import dataclass
import math
import re


TRACK_MODES = frozenset({
    "rail", "narrow_gauge", "light_rail", "subway", "tram", "monorail",
    "funicular", "miniature", "preserved",
})
RAIL_MODES = ("train", "light_rail", "subway", "tram", "monorail", "funicular")
NON_RAIL_MODES = ("bus", "trolleybus", "coach", "ferry", "aerialway", "share_taxi")
STATES = ("proposed", "construction", "disused", "abandoned", "dismantled", "razed")
STATION_RAILWAY = frozenset({"station", "halt", "tram_stop", "subway_entrance", "train_station_entrance"})
PLATFORM_RAILWAY = frozenset({"platform", "platform_edge"})
LANDMARKS = {
    "signal_box": "signal_box",
    "signal": "signal",
    "level_crossing": "level_crossing",
    "crossing": "pedestrian_crossing",
    "railway_crossing": "rail_crossing",
    "switch": "switch",
    "buffer_stop": "buffer_stop",
    "turntable": "turntable",
    "roundhouse": "engine_shed",
    "engine_shed": "engine_shed",
    "workshop": "engine_shed",
    "water_crane": "water_crane",
    "water_tower": "water_tower",
    "shelter": "shelter",
    "platform_shelter": "shelter",
    "platform_canopy": "canopy",
    "station_canopy": "canopy",
    "canopy": "canopy",
}
POINT_ONLY = frozenset({
    "signal", "level_crossing", "pedestrian_crossing", "rail_crossing", "switch", "buffer_stop",
    "station_entrance",
})
BUILDINGS = {
    "train_station": "station_building",
    "railway_station": "station_building",
    "signal_box": "signal_box",
    "train_station_roof": "canopy",
    "railway_platform_canopy": "canopy",
    "railway_platform_shelter": "shelter",
    "train_shed": "engine_shed",
    "engine_shed": "engine_shed",
    "roundhouse": "engine_shed",
    "railway_depot": "engine_shed",
}
ROOF_TYPES = frozenset({"roof", "canopy"})
AREA_ROLES = frozenset({"station", "station_building", "platform", "signal_box", "turntable",
                        "engine_shed", "water_tower", "water_crane", "canopy", "shelter",
                        "canopy_candidate", "shelter_candidate"})
AREA_RAILWAY = ("station", "halt", "tram_stop", "platform") + tuple(
    tag for tag, kind in LANDMARKS.items() if kind in AREA_ROLES
)
AREA_PAIRS = tuple(
    [(key, tag) for key in ("railway", *(f"{state}:railway" for state in STATES)) for tag in AREA_RAILWAY]
    + [(key, tag) for key in ("building", "building:part") for tag in sorted(BUILDINGS.keys() | ROOF_TYPES)]
    + [("public_transport", "station"), ("public_transport", "platform"), ("amenity", "shelter")]
)
SCAN_PAIRS = tuple(dict.fromkeys(
    AREA_PAIRS
    + tuple(("railway", tag) for tag in sorted(TRACK_MODES | STATION_RAILWAY | PLATFORM_RAILWAY | LANDMARKS.keys() | set(STATES)))
    + tuple((f"{state}:railway", tag) for state in STATES for tag in sorted(TRACK_MODES | STATION_RAILWAY | PLATFORM_RAILWAY | LANDMARKS.keys()))
))

RAW_KEYS = frozenset("""
name name:en name:cy name:gd ref ref:crs local_ref railway:ref railway railway:preserved
public_transport station train light_rail subway tram monorail funicular tourism heritage historic
usage service gauge tracks tracktype passing_loop railway:track_ref
electrified electrified:contact_line electrified:rail voltage frequency electrification
bridge bridge:structure bridge:material bridge:height bridge:clearance tunnel covered cutting embankment
location layer level indoor height min_height width length ele platform:height railway:platform:height
side platform:side railway:platform:side railway:platform:edge direction
building building:part building:material building:colour building:levels building:min_level
amenity shelter_type roof:shape roof:height roof:material roof:colour roof:levels roof:direction
material colour surface tactile_paving platform:width wheelchair lit bench area
crossing crossing:barrier crossing:light crossing:bell railway:crossing:barrier
railway:crossing:light railway:crossing:bell railway:signal:direction
""".split() + [f"{state}:railway" for state in STATES] + list(STATES))
RAW_PREFIXES = ("railway:signal:main", "railway:signal:distant", "railway:signal:combined",
                "railway:signal:shunting", "railway:signal:minor", "railway:signal:speed_limit")
SIGNAL_SUFFIXES = ("", ":form", ":states", ":deactivated", ":height", ":direction", ":type")
SIGNAL_KEYS = frozenset(prefix + suffix for prefix in RAW_PREFIXES for suffix in SIGNAL_SUFFIXES)
POSITIVE_EXCLUSIONS = (None, "", "no", "false", "0")
DIMENSION = re.compile(r"([+-]?\d+(?:\.\d+)?)\s*(m|cm|mm|ft|feet)?\Z", re.I)
FEET_INCHES = re.compile(r"""([+-]?\d+)\s*'\s*(\d+(?:\.\d+)?)?\s*"?\Z""")


@dataclass(frozen=True, slots=True)
class Classification:
    kind: str
    mode: str | None
    state: str
    heritage: bool


def truth(value):
    return value not in POSITIVE_EXCLUSIONS


def eligible_modes(tags):
    railway = tags.get("railway")
    if railway == "tram_stop":
        return "tram"
    if railway == "subway_entrance":
        return "subway"
    station = tags.get("station")
    if station in RAIL_MODES[1:]:
        return station
    for mode in RAIL_MODES:
        if tags.get(mode) == "yes":
            return "rail" if mode == "train" else mode
    return None


def other_transport(tags):
    return any(tags.get(mode) in ("yes", "designated") for mode in NON_RAIL_MODES) or (
        tags.get("highway") == "bus_stop" or tags.get("amenity") in ("bus_station", "ferry_terminal")
        or tags.get("railway") == "bus_stop")


def lifecycle(tags):
    railway = tags.get("railway")
    if railway in STATES:
        # Bare historic alignments lack the previous track mode.
        previous = tags.get(railway)
        if previous in TRACK_MODES | STATION_RAILWAY | PLATFORM_RAILWAY | LANDMARKS.keys():
            return previous, railway
        return railway, railway
    for state in STATES:
        old = tags.get(f"{state}:railway")
        if old and old != "no" and (not railway or old == railway):
            return old, state
    for state in STATES:
        if tags.get(state) == "yes":
            return railway, state
    if tags.get("ruins") == "yes" or tags.get("building") == "ruins":
        return railway, "abandoned"
    return railway, "active"


def classify(tags, role, closed=False):
    railway, state = lifecycle(tags)
    mode = eligible_modes(tags)
    public = tags.get("public_transport")
    building = tags.get("building") or tags.get("building:part")
    roof = building in ROOF_TYPES or tags.get("building:part") in ROOF_TYPES
    heritage = (
        railway == "preserved" or tags.get("railway:preserved") == "yes"
        or tags.get("usage") == "tourism" or tags.get("heritage") == "railway"
    )

    if railway in TRACK_MODES or railway in STATES:
        if role != "line" or tags.get("area") == "yes":
            return None
        return Classification("track", "rail" if railway == "preserved" else
                              railway if railway in TRACK_MODES else mode, state, heritage)
    if railway in STATION_RAILWAY and building in BUILDINGS and role == "area":
        kind = BUILDINGS[building]
        mode = mode or "rail"
    elif railway in STATION_RAILWAY:
        kind = "station_entrance" if railway.endswith("_entrance") else "station"
        mode = mode or "rail"
    elif railway in PLATFORM_RAILWAY:
        kind = railway
    elif railway in LANDMARKS:
        kind = LANDMARKS[railway]
    elif building in BUILDINGS:
        kind = BUILDINGS[building]
    elif public in ("station", "platform") and mode:
        kind = public
    elif tags.get("amenity") == "shelter" and not other_transport(tags):
        kind = "shelter" if mode else "shelter_candidate"
    elif roof and not other_transport(tags):
        kind = "canopy" if mode else "canopy_candidate"
    else:
        return None

    if role != "point" and kind in POINT_ONLY:
        return None
    if role == "area" and (kind not in AREA_ROLES or tags.get("area") == "no"):
        return None
    if role == "line" and closed and tags.get("area") != "no" and kind in AREA_ROLES:
        return None
    if kind == "canopy_candidate" and role != "area":
        return None
    return Classification(kind, mode, state, heritage)


def metres(value):
    """Read unambiguous OSM dimensions, returning metres or None."""
    if value is None:
        return None
    value = value.strip()
    feet = FEET_INCHES.fullmatch(value)
    if feet:
        whole, inches = int(feet[1]), float(feet[2] or 0)
        if inches >= 12:
            return None
        return (-1 if whole < 0 else 1) * (abs(whole) * .3048 + inches * .0254)
    length = DIMENSION.fullmatch(value)
    if not length:
        return None
    number = float(length[1]) * {None: 1, "m": 1, "cm": .01, "mm": .001,
                                "ft": .3048, "feet": .3048}[length[2].lower() if length[2] else None]
    return number if math.isfinite(number) else None


def integer(value):
    if value is None or not re.fullmatch(r"[+-]?\d{1,5}", value.strip()):
        return None
    return int(value)


def attributes(tags, selected, role):
    candidate = selected.kind.endswith("_candidate")
    retained = {
        key: value for key, value in tags
        if (key in RAW_KEYS or key in SIGNAL_KEYS) and len(value) <= 220
        and not (candidate and (key.startswith("name") or key.endswith("ref")))
    }
    widths = ("platform:width", "width") if selected.kind in PLATFORM_RAILWAY else ("width",)
    width = next((v for key in widths if (v := metres(tags.get(key))) is not None and v > 0), None)
    gauges = sorted({
        int(value) for value in tags.get("gauge", "").split(";")
        if re.fullmatch(r"\d{2,5}", value.strip()) and 50 <= int(value) <= 5000
    })
    parsed = {
        "height_m": metres(tags.get("height")),
        "min_height_m": metres(tags.get("min_height")),
        "width_m": width,
        "roof_height_m": metres(tags.get("roof:height")),
        "layer": integer(tags.get("layer")),
        "gauge_mm": gauges or None,
    }
    return {
        "tags": retained,
        "dimensions": {key: value for key, value in parsed.items() if value is not None},
        "underground": tags.get("location") in ("underground", "underwater") or tags.get("indoor") == "underground",
        "tunnel": truth(tags.get("tunnel")),
        "bridge": truth(tags.get("bridge")),
        "covered": truth(tags.get("covered")),
        "source": "platform_overlap_pending" if candidate else "osm_tags",
        "geometry_role": role,
    }
