"""Physical OSM annotation tags only. Raw names and free text are never exported."""

from __future__ import annotations

import re

from PIL import ImageColor


def colour_keys(*prefixes):
    return tuple(prefix + suffix for prefix in prefixes for suffix in ("colour", "color"))


COLOUR_KEYS = {
    "wall": colour_keys("building:", "wall:", "building:wall:", "facade:", "building:facade:", "façade:"),
    "roof": colour_keys("roof:", "building:roof:"),
    "general": colour_keys(""),
}
PRESENCE = ("roof:solar_panels", "roof:solar_panel", "roof:solar:panels",
            "building:solar_panels", "roof:solar", "solar_panel")
PANEL_KEYS = (
    *PRESENCE, "generator:source", "generator:method", "generator:type", "plant:source", "man_made",
)
KEYS = tuple(dict.fromkeys((*sum(COLOUR_KEYS.values(), ()), *PANEL_KEYS)))
MATERIAL_KEYS = {
    "wall": ("building:material", "wall:material", "building:wall:material", "facade:material"),
    "roof": ("roof:material", "building:roof:material"),
}
MATERIAL = frozenset("""
    brick red_brick stone limestone sandstone flint granite basalt local_stone ashlar rubble_stone
    render pebble_dash concrete plaster paint painted stucco roughcast harling
    timber wood half_timbered wattle_and_daub adobe cob bamboo cement metal concrete_block
    steel aluminium glass plastic slate tile clay concrete_tile terracotta thatch bitumen
    asphalt tar_paper felt lead zinc copper roofing_felt fibre_cement shingle wood_shingle
""".split())
MATERIAL_ALIASES = {
    "half_timber": "half_timbered", "timber_frame": "half_timbered", "pebble_dashed": "pebble_dash",
    "bricks": "brick", "tiles": "tile", "roof_tiles": "tile", "thatched": "thatch",
    "aluminum": "aluminium", "fiber_cement": "fibre_cement",
}
HOMES = frozenset("""
    residential house bungalow detached semidetached_house semi_detached semi_detached_house
    terrace terraced_house apartments flats farmhouse farm_house cottage maisonette dwelling
    static_caravan caravan mobile_home
""".split())
EXCLUDED_BUILDINGS = frozenset("""
    no proposed construction demolished abandoned disused ruins ruin houseboat underground
""".split())
INDUSTRIAL_BUILDINGS = frozenset("""
    industrial warehouse factory hangar service transformer_tower train_station transportation
    airport_terminal digester storage_tank water_tower silo
""".split())
PUBLIC_BUILDINGS = frozenset("""
    retail shop commercial supermarket office hotel guest_house hostel museum theatre pavilion
    church cathedral chapel shrine temple mosque synagogue religious civic public government
    hospital clinic school college kindergarten university sports_hall stadium grandstand
    library fire_station police community_centre townhall gatehouse castle historic tower
""".split())
EXEMPT_AUX = frozenset("""
    garage garages shed garage_shed carport garden_shed hut greenhouse barn farm_auxiliary
    cowshed stable farm sty roof shelter canopy kiosk cabin chalet
""".split())
CIVIC_AMENITIES = frozenset("""
    place_of_worship hospital clinic doctors police fire_station townhall library school college
    university kindergarten community_centre theatre cinema arts_centre courthouse prison
    public_building marketplace restaurant cafe pub bar supermarket fuel
""".split())
LANDMARKS = frozenset(("castle", "manor", "monument", "ruins", "abbey", "fort", "city_gate"))
TOURISM = frozenset(("hotel", "hostel", "guest_house", "museum", "gallery", "theme_park", "zoo"))
YES = frozenset(("yes", "true", "1", "present"))
ROOF_MOUNT = frozenset(("roof", "rooftop", "roof_top", "roof_mounted", "building_roof"))
GROUND_MOUNT = frozenset((
    "ground", "ground_mounted", "surface", "floating", "water", "field", "wall", "facade", "canopy",
    "parking", "carport", "building_facade", "terrace", "garden", "balcony",
))
MOUNT_KEYS = (
    "location", "generator:location", "solar:location", "generator:mount", "mount", "plant:location",
)
GENERATORS = frozenset(("photovoltaic", "solar_photovoltaic_panel", "solar_thermal_collector"))
# Phrases are intentionally literal. No approximate numbers are assigned to descriptive colours.
DESCRIPTIVE = frozenset({
    "cream", "off-white", "terracotta", "ochre", "yellow ochre", "buff", "eggshell", "charcoal",
    "slate", "slate grey", "lead grey", "brick red", "brown red", "red brown", "olive green",
    "bottle green", "sage green", "moss green", "racing green", "navy blue", "neutral grey",
    "warm grey", "cold grey", "pale yellow", "pale cream", "bright red", "pale orange", "sandy",
    "dark brown", "light brown", "medium brown", "dark beige", "light beige", "medium grey",
    "dark red", "light red", "dark grey", "light grey", "medium blue", "dark blue", "light blue",
    "pale blue", "pale grey", "deep red", "dark green", "light green", "powder blue", "pale pink",
    "dark pink", "light pink", "dark purple", "light purple", "silver grey", "steel grey",
    "dark orange", "light yellow", "dark yellow", "black brown", "light orange", "dirty white",
    "ivory white", "stone grey", "brick orange",
})
HEX = re.compile(r"#[\da-f]{3}(?:[\da-f]{3})?", re.ASCII)
RGB = re.compile(r"rgb\(\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})\s*\)", re.ASCII)
RAL = re.compile(r"ral\s*-?\s*(\d{4})", re.ASCII)


def normal(value):
    return (value or "").strip().lower().replace("-", "_").replace(" ", "_")


def colour(value):
    value = " ".join(value.lower().strip().replace("gray", "grey").replace("_", " ").split())
    value = {"off white": "off-white", "terra cotta": "terracotta"}.get(value, value)
    if HEX.fullmatch(value):
        return {"format": "hex", "rgb": list(ImageColor.getrgb(value))}
    rgb = RGB.fullmatch(value)
    if rgb and all(int(component) <= 255 for component in rgb.groups()):
        return {"format": "rgb", "rgb": list(map(int, rgb.groups()))}
    ral = RAL.fullmatch(value)
    if ral:
        return {"format": "ral", "label": f"RAL {ral.group(1)}"}
    if value in DESCRIPTIVE:
        return {"format": "descriptive", "label": value}
    css = value.replace(" ", "").replace("-", "")
    if css in ImageColor.colormap:
        return {"format": "palette", "label": css, "rgb": list(ImageColor.getrgb(css))}
    return None


def colours(tags):
    values = {}
    uncertain = 0
    for surface, keys in COLOUR_KEYS.items():
        options = []
        groups = []
        unknown = False
        for key in keys:
            raw = tags.get(key)
            if raw is None:
                continue
            group = []
            for item in raw.split(";"):
                parsed = colour(item)
                if parsed is None:
                    unknown = True
                else:
                    token = tuple(parsed.get("rgb", ())) or parsed["label"]
                    group.append(token)
                    if parsed not in options:
                        options.append(parsed)
            if group:
                groups.append(frozenset(group))
        uncertain += unknown
        if not options:
            continue
        if len(set(groups)) > 1:
            status = "conflicting"
        elif len(groups[0]) > 1:
            status = "multiple"
        elif unknown:
            status = "partial"
        else:
            status = "single"
        values[surface] = {"status": status, "options": options}
    return values, uncertain


def materials(tags):
    result = {}
    for surface, keys in MATERIAL_KEYS.items():
        options = set()
        for key in keys:
            for token in (tags.get(key) or "").split(";"):
                token = normal(token)
                token = MATERIAL_ALIASES.get(token, token)
                if token in MATERIAL:
                    options.add(token)
        if options:
            result[surface] = sorted(options)
    return result


def building_scope(tags):
    building = normal(tags.get("building"))
    part = normal(tags.get("building:part"))
    kind = part if part not in {"", "no", "yes"} else building
    if (tags.get("aeroway") in {"aerodrome", "terminal", "hangar", "control_tower", "apron"}
            or kind in INDUSTRIAL_BUILDINGS or tags.get("industrial")):
        return "airport_industrial"
    if (kind in PUBLIC_BUILDINGS or tags.get("amenity") in CIVIC_AMENITIES
            or tags.get("historic") in LANDMARKS or tags.get("tourism") in TOURISM
            or tags.get("shop") not in {None, "no", "vacant"}
            or tags.get("office") not in {None, "no", "vacant", "home_office"}):
        return "civic_commercial"
    if kind in HOMES:
        return "home"
    if kind in EXEMPT_AUX:
        return "auxiliary"
    return "unclassified"


def classify(tags):
    building = normal(tags.get("building"))
    part = normal(tags.get("building:part"))
    eligible = ((building not in EXCLUDED_BUILDINGS and (building or part not in {"", "no"}))
                and tags.get("location") != "underground" and tags.get("demolished") != "yes")
    values, unknown = colours(tags) if eligible else ({}, 0)
    mounts = {normal(tags.get(key)) for key in MOUNT_KEYS}
    roof, ground = bool(mounts & ROOF_MOUNT), bool(mounts & GROUND_MOUNT)
    source = normal(tags.get("generator:source"))
    method = normal(tags.get("generator:method"))
    generator_type = normal(tags.get("generator:type"))
    facility = tags.get("power") == "plant" and tags.get("plant:source") == "solar"
    solar = (source == "solar" or method in GENERATORS or generator_type in GENERATORS
             or tags.get("man_made") == "solar_panel" or facility)
    roof_types = {normal(tags.get(key)) for key in PRESENCE if key.startswith("roof:")}
    presence = (eligible and (any(normal(tags.get(key)) in YES for key in PRESENCE)
                             or bool(roof_types & {"photovoltaic", "thermal"})))
    if not (values or presence or solar):
        return None, unknown
    meta = {
        "scope": building_scope(tags), "building": bool(eligible),
        "part": part not in {"", "no"} and not building,
    }
    if values:
        meta["colours"] = values
    if presence or solar:
        meta["solar"] = {
            "mount": "conflict" if roof and ground else "roof" if roof else "non_roof" if ground else None,
            "presence": bool(presence),
            "direct": solar,
            "facility": facility,
            "technology": ("thermal" if method in {"thermal", "solar_thermal_collector"}
                           or generator_type == "solar_thermal_collector" or "thermal" in roof_types
                           else "photovoltaic" if method == "photovoltaic"
                           or generator_type == "solar_photovoltaic_panel"
                           or "photovoltaic" in roof_types else None),
        }
    if eligible:
        mats = materials(tags)
        if mats:
            meta["materials"] = mats
    return meta, unknown
