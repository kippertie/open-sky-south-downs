"""Select publicly mapped maritime structures without names or vessel identities."""

from dataclasses import dataclass
import math
import re


KEYS = ("leisure", "mooring", "moorings", "berth", "seamark:type", "man_made",
        "waterway", "water", "harbour", "port", "industrial", "landuse")
GEO = frozenset(("point", "axis", "area"))
ACTUAL = frozenset(("yes", "designated", "public", "visitors", "visitor", "commercial", "private",
                    "permissive", "temporary", "operational", "paid", "free", "alongside", "buoy", "swing",
                    "jetty", "pontoon", "finger", "stern_to", "fore_and_aft", "permanent"))
MOOR = {
    "visitor": "visitor", "visitors": "visitor", "swing": "swing", "buoy": "swing",
    "mooring_buoy": "swing", "buoy_mooring": "swing", "alongside": "alongside",
    "jetty": "alongside", "pontoon": "alongside", "finger": "finger",
    "fore_and_aft": "fore_and_aft", "pile": "pile", "post": "pile",
    "stern_to": "stern_to", "stern-to": "stern_to", "mediterranean": "stern_to",
    "bollard": "fixed_fitting", "dolphin": "fixed_fitting", "tie_up_wall": "fixed_fitting",
    "chain": "fixed_fitting", "commercial": "commercial",
}
TYPES = {
    "small_craft": "small_craft", "yacht": "sailing", "sailboat": "sailing",
    "sailing": "sailing", "sail": "sailing", "sailing_yacht": "sailing",
    "motorboat": "motor", "motor_boat": "motor", "motor_yacht": "motor",
    "motor": "motor", "powerboat": "motor", "rowing": "rowing",
    "rowing_boat": "rowing", "canoe": "paddle", "kayak": "paddle",
    "dinghy": "dinghy", "fishing": "small_fishing",
    "commercial": "large_commercial", "freighter": "large_commercial", "cargo": "large_commercial",
    "container": "large_commercial", "tanker": "large_commercial", "bulk": "large_commercial",
    "cruise": "large_commercial", "ro_ro": "large_commercial", "ro-ro": "large_commercial",
    "ferry": "ferry", "passenger": "ferry", "houseboat": "residential_vessel",
}
SOFT = frozenset(("wood", "timber", "metal", "steel", "concrete", "stone", "brick", "plastic",
                  "asphalt", "paved", "gravel", "earth", "grass"))
STRUCTURE = {
    "pier": "pier", "jetty": "jetty", "pontoon": "pontoon", "floating_dock": "pontoon",
    "landing_stage": "jetty", "landing-stage": "jetty", "quay": "quay", "wharf": "quay",
    "breakwater": "breakwater", "groyne": "breakwater", "slipway": "slipway", "dolphin": "mooring_fitting",
}
SMALL_SCHEMES = frozenset(("marina", "visitor_marina", "moorings", "mooring", "berthing", "boat_harbour",
                          "boat_slip", "boat_ramp", "slipway", "club", "yacht_club", "sailing_club"))
PORT_USE = frozenset(("port", "harbour", "harbor", "dockyard", "container_terminal", "shipyard",
                     "ferry_terminal", "cargo_terminal", "boatyard", "wharf"))
_METRIC = re.compile(r"^\s*([+]?[\d]+(?:\.[\d]+)?)\s*(m|metres?|meters?|ft|feet|')?\s*(?:([\d]+(?:\.[\d]+)?)\s*\")?\s*$", re.I)


@dataclass(frozen=True)
class Classification:
    kind: str
    status: str
    mooring_class: str | None = None
    craft_class: str | None = None
    surface: str | None = None
    material: str | None = None
    floating: bool | None = None
    mapped_length_m: float | None = None
    mapped_width_m: float | None = None
    vessel_limit_m: float | None = None


def metres(value, maximum=6000.):
    if not value:
        return None
    parsed = _METRIC.fullmatch(str(value))
    if not parsed:
        return None
    number = float(parsed[1])
    unit = (parsed[2] or "m").lower()
    if unit in ("ft", "feet", "'") or parsed[3]:
        number = number * .3048 + float(parsed[3] or 0.) * .0254
    return number if .1 <= number <= maximum and math.isfinite(number) else None


def piece(value, options):
    if value:
        for item in value.lower().split(";"):
            if item.strip() in options:
                return options[item.strip()]


def classify(tags, mode):
    """Interpret physical structures and facility cues without retaining raw tags."""
    if mode not in GEO:
        raise ValueError(mode)
    if (tags.get("location") in ("underground", "underwater") or tags.get("building") in ("houseboat", "static_caravan") or
            tags.get("mooring") in ("houseboat", "residential") or tags.get("boat") == "houseboat" or
            tags.get("aeroway") == "runway" or tags.get("placement") == "roof"):
        return None
    if mode == "area" and (tags.get("area") == "no" or tags.get("admin_level") or tags.get("boundary") in (
            "administrative", "statistical", "protected_area", "national_park")):
        return None
    leisure, physical, seamark = (tags.get(k) for k in ("leisure", "man_made", "seamark:type"))
    mooring, berth, waterway, water = (tags.get(k) for k in ("mooring", "berth", "waterway", "water"))
    facility = tags.get("seamark:small_craft_facility:category", "")
    harbour = tags.get("harbour")
    commercial_port = tags.get("industrial") in PORT_USE or tags.get("landuse") in ("port", "harbour", "harbor")
    pier = tags.get("pier") or tags.get("pier:type")
    float_tag = tags.get("floating") or tags.get("structure")
    floating = True if float_tag in ("yes", "floating", "pontoon") else False if float_tag in ("no", "fixed") else None

    if leisure == "marina":
        kind = "marina"
    elif leisure in ("moorings", "mooring") or tags.get("moorings") in ("yes", "designated"):
        kind = "mooring_area" if mode == "area" else "mooring"
    elif seamark in ("berth", "berthing") or berth in ACTUAL:
        kind = "berth"
    elif physical == "pier" and (pier in ("pontoon", "floating") or floating):
        kind, floating = "pontoon", True
    elif physical == "pier" and pier in ("jetty", "landing_stage"):
        kind = "jetty"
    elif physical in STRUCTURE:
        kind = STRUCTURE[physical]
    elif leisure == "slipway":
        kind = "slipway"
    elif physical in ("mooring", "mooring_buoy") or seamark in ("mooring", "mooring_buoy"):
        kind = "mooring_area" if mode == "area" else "mooring"
    elif seamark == "small_craft_facility" and any(k in SMALL_SCHEMES for k in facility.split(";")):
        kind = "marina" if mode == "area" and "marina" in facility else "small_craft_facility"
    elif mooring in ACTUAL:
        kind = "mooring_area" if mode == "area" else "mooring"
    elif waterway in ("dock", "boatyard") or water in ("dock", "harbour", "marina"):
        kind = "dock_basin"
    elif mode == "area" and (water in ("lake", "loch", "reservoir") or tags.get("landuse") == "reservoir"):
        kind = "lake"
    elif harbour not in (None, "no") or commercial_port or seamark == "harbour":
        kind = "harbour"
    elif seamark in ("fairway", "navigation_line", "recommended_track", "restricted_area") or waterway == "lock_gate":
        kind = "waterway_guard"
    else:
        return None
    if kind == "pontoon" and floating is None:
        floating = True
    if mode == "point" and kind in ("dock_basin", "waterway_guard") and seamark is None:
        return None
    if mode == "axis" and kind in ("marina", "harbour", "dock_basin") and physical not in STRUCTURE:
        return None

    inactive = (tags.get("abandoned") == "yes" or tags.get("disused") == "yes" or
                tags.get("ruins") == "yes" or tags.get("construction") not in (None, "no"))
    restricted = (tags.get("access") in ("private", "no") or mooring == "private" or berth == "private")
    status = "inactive" if inactive else "restricted" if restricted else "mapped"
    if restricted and kind in ("mooring", "berth", "mooring_fitting"):
        # Individual private fittings and household berths are outside this survey.
        return None

    selected = None
    for value in (tags.get("mooring:type"), tags.get("seamark:mooring:category"), mooring, berth):
        if selected := piece(value, MOOR):
            break
    if kind == "mooring_fitting" and selected is None:
        selected = "fixed_fitting"
    if kind == "mooring" and (physical == "mooring_buoy" or seamark == "mooring_buoy"):
        selected = "swing"

    craft = None
    for value in (tags.get("vessel"), tags.get("boat:type"), tags.get("mooring:vessel"), tags.get("seamark:berth:category"),
                  tags.get("harbour:type"), tags.get("seamark:harbour:category"), tags.get("seamark:small_craft_facility:category")):
        if craft := piece(value, TYPES):
            break
    if craft == "residential_vessel":
        return None
    if kind in ("harbour", "dock_basin") and (commercial_port or harbour in ("commercial", "ferry", "container")):
        craft = craft or "large_commercial"
    if kind in ("marina", "small_craft_facility"):
        craft = craft or piece(tags.get("sport"), TYPES) or "small_craft"
    material = tags.get("material")
    surface = tags.get("surface")
    length = metres(tags.get("length"))
    width = metres(tags.get("width"), 1000.)
    limit = metres(tags.get("seamark:berth:maximum_length") or tags.get("maxlength") or
                   tags.get("max_length") or tags.get("max_vessel_length"), 550.)
    return Classification(kind, status, selected, craft, surface if surface in SOFT else None,
                          material if material in SOFT else None, floating, length, width, limit)
