"""Classification and normalization for mapped scenery landmarks."""

import math
import re
from dataclasses import dataclass


# Keep public feature names and a defined set of structure tags. Other source
# tags, user metadata, addresses, notes and contacts never enter the catalogue.
KEYS = frozenset("""
name name:cy name:gd name:en official_name alt_name wikidata wikipedia
building building:part building:use building:material building:colour
building:levels building:min_level building:height building:architecture
building:condition building:shape
amenity religion denomination church church:type church:spire religious
man_made tower:type tower:construction historic historic:building castle_type
castle:preserved fortification_type military ruins abandoned disused
height min_height width diameter ele roof:height roof:levels roof:shape
roof:direction roof:orientation roof:angle roof:material roof:colour
material colour architectural_style start_date heritage heritage:operator
leisure sport capacity industrial power plant:source generator:source
barrier wall tourism attraction water_tower:type location place capital
type area natural
""".split())

# Filters run inside libosmium before copying a tag set into Python.
EXTRACT_KEYS = (
    "building", "building:part", "building:use", "amenity", "historic", "tourism",
    "leisure", "man_made", "tower:type", "roof:shape", "military", "industrial",
    "power", "wall", "barrier", "place", "type", "height", "building:height",
)

CHRISTIAN = frozenset(("christian", "church_of_england"))
WORSHIP = frozenset(("church", "cathedral", "chapel", "religious", "monastery",
                     "abbey", "minster", "mosque", "synagogue", "temple",
                     "pagoda", "shrine", "place_of_worship", "gurdwara"))
RELIGIOUS_TOWERS = frozenset(("church", "church_tower", "bell_tower", "belfry",
                             "campanile", "steeple"))
DEFENSIVE_TOWERS = frozenset(("defensive", "watchtower", "watch_tower"))
CASTLES = frozenset(("castle", "keep", "fort", "fortress", "tower_house",
                     "fortified_house", "manor_house", "palace"))
CIVIC = frozenset(("townhall", "town_hall", "city_hall", "courthouse", "public",
                   "market_hall", "theatre", "opera_house", "museum", "library",
                   "train_station", "transportation", "civic"))
INDUSTRIAL = frozenset(("industrial", "factory", "warehouse", "manufacture",
                        "hangar", "works", "refinery"))
INDUSTRIAL_FORMS = {
    "chimney": "chimney", "cooling_tower": "cooling_tower",
    "storage_tank": "storage_tank", "silo": "silo",
    "gasometer": "gasometer", "gas_holder": "gasometer",
    "water_tower": "water_tower",
}
SETTLEMENTS = frozenset(("city", "town", "village", "hamlet"))
LIFECYCLE_PREFIXES = ("demolished:", "destroyed:", "razed:", "removed:")
MISSING = frozenset(("demolished", "destroyed", "construction", "proposed",
                     "razed", "removed", "no", "dismantled"))
PRIVATE_BUILDINGS = frozenset(("house", "detached", "semidetached_house", "terrace",
                               "garage", "garages", "shed", "bungalow", "static_caravan"))
NAME_CASTLE = re.compile(r"\b(castle|castell|caisteal|fortress|château|citadel)\b", re.I)
NAME_HOUSE = re.compile(r"\b(palace|manor|stately home|mansion)\b", re.I)
NAME_ABBEY = re.compile(r"\b(abbey|abaty|priory|priodordy|monastery|convent|friary)\b", re.I)
NAME_MINSTER = re.compile(r"\bminster\b", re.I)
NAME_CATHEDRAL = re.compile(r"\b(cathedral|eglwys gadeiriol|cathair-eaglais)\b", re.I)
NAME_CIVIC = re.compile(r"\b(town|city|county|guild|market)\s*hall\b", re.I)
NAME_WORKS = re.compile(r"\b(works|steelworks|refinery|power station|paper mill|spinning mill|"
                        r"distillery|brewery|blast furnace|grain terminal|shipyard)\b", re.I)
NAME_TOWER = re.compile(r"\b(clock tower|bell tower|spire|steeple|campanile|"
                        r"water tower|belfry|dovecote|dovecot)\b", re.I)
NAME_MISLEADING_CASTLE = re.compile(
    r"\b(castle (inn|hotel|view|street|road|apartments|farm|model village|town trust|railway|library|park|school)|"
    r"castell (view|road)|old fort (inn|hotel)|castleton)\b", re.I
)

DISTANCE = re.compile(r"([+-]?\d+(?:[.,]\d+)?)\s*(m|metres?|meters?|cm|ft|feet|foot|in|inch(?:es)?)?")
IMPERIAL = re.compile(r"""(\d+(?:\.\d+)?)\s*(?:'|ft|feet|foot)\s*(?:(\d+(?:\.\d+)?)\s*(?:"|in|inches?))?""")


@dataclass(frozen=True)
class Classification:
    kind: str
    role: str
    priority: int


def number(text, maximum=400):
    """Return the only plausible scalar in a numeric tag or None."""
    try:
        value = float(str(text).strip().replace(",", "."))
    except ValueError:
        return None
    return value if math.isfinite(value) and 0 <= value <= maximum else None


def distance(text, *, maximum=450, minimum=0):
    if text is None:
        return None
    value = text.lower().strip().replace("′", "'").replace("″", '"').replace("’", "'")
    imperial = IMPERIAL.fullmatch(value)
    if imperial:
        feet, inches = imperial.groups()
        metres = float(feet) * .3048 + float(inches or 0) * .0254
    elif match := DISTANCE.fullmatch(value):
        raw, unit = match.groups()
        metres = float(raw.replace(",", "."))
        factor = {
            "cm": .01, "ft": .3048, "feet": .3048, "foot": .3048,
            "in": .0254, "inch": .0254, "inches": .0254,
        }.get(unit, 1)
        metres *= factor
    else:
        return None
    return round(metres, 3) if minimum <= metres <= maximum else None


def structure_tags(tags):
    result = {key: value for key, value in tags if key in KEYS and value.strip()}
    if any(tags.get(key) in MISSING - {"no"} for key in (
            "building", "man_made", "historic", "building:condition")):
        return {}
    # ruination retains fabric; demolition lifecycle prefixes describe removed fabric.
    if any(key.startswith(LIFECYCLE_PREFIXES) for key, _ in tags) and not any(
            result.get(key) not in (None, "no") for key in ("building", "historic", "man_made")
    ):
        return {}
    return result


def classification(tags, shape):
    """Select public landmark evidence and distinguish sites, solids and cues."""
    t = tags
    name = t.get("name", "")
    building = t.get("building", "")
    has_building = bool(building and building not in MISSING)
    part = t.get("building:part", "")
    has_part = bool(part and part not in MISSING)
    man_made = t.get("man_made", "")
    tower = t.get("tower:type", "")
    historic = t.get("historic", "")
    amenity = t.get("amenity", "")
    roof = t.get("roof:shape", "")
    use = t.get("building:use", "")
    ruins = historic == "ruins" or building == "ruins" or t.get("ruins") in (
        "yes", "building", "castle", "church", "abbey")
    height = distance(t.get("height") or t.get("building:height"))
    levels = number(t.get("building:levels"))
    stadium = t.get("leisure") in ("stadium", "sports_centre")
    tourism = t.get("tourism") in ("attraction", "museum", "viewpoint")
    listed = bool(t.get("heritage") or historic or t.get("architectural_style"))
    known_name = bool(name and (listed or tourism or t.get("wikidata") or t.get("wikipedia") or
                                has_building and building not in PRIVATE_BUILDINGS))
    place = t.get("place")
    if place in SETTLEMENTS:
        return Classification(place, "settlement", 3 if place in ("city", "town") else 1)
    form = "component" if has_part else "cue" if shape == "point" else "landmark"
    if t.get("location") in ("underground", "underwater"):
        return None
    if tower in ("spire", "steeple") or part == "spire" or building == "spire" or roof == "spire":
        return Classification("spire", form, 3)
    if tower in RELIGIOUS_TOWERS or building in RELIGIOUS_TOWERS - {"church"} or part in RELIGIOUS_TOWERS:
        return Classification("religious_tower", form, 3)
    if tower in DEFENSIVE_TOWERS or building in ("keep", "tower_house", "gatehouse", "bastion"):
        return Classification("castle_keep", form, 3)
    if man_made in INDUSTRIAL_FORMS or building in INDUSTRIAL_FORMS or part in INDUSTRIAL_FORMS:
        kind = next(INDUSTRIAL_FORMS[v] for v in (man_made, building, part) if v in INDUSTRIAL_FORMS)
        return Classification(kind, form, 3 if kind not in ("storage_tank", "silo") else 2)
    if tower in ("cooling", "cooling_tower") or t.get("industrial") == "cooling_tower":
        return Classification("cooling_tower", form, 3)
    if man_made in ("lighthouse", "watermill", "windmill", "observatory"):
        return Classification(man_made, form, 3)
    if building in ("lighthouse", "watermill", "windmill", "observatory"):
        return Classification(building, form, 3)
    if t.get("barrier") == "city_wall" or historic in ("citywalls", "city_wall"):
        return Classification("defensive_wall", "component", 3)
    if historic in ("city_gate", "gatehouse", "bastion"):
        return Classification("castle_gate" if historic != "bastion" else "castle_keep", form, 3)
    if ruins:
        key = "ruined_church" if building in WORSHIP or historic == "church" or NAME_ABBEY.search(name) else (
            "ruined_castle" if historic in CASTLES or building in CASTLES or NAME_CASTLE.search(name)
            else "ruin")
        role = "cue" if shape == "point" else form if has_building or has_part or shape == "line" else "site"
        if historic in CASTLES and building == "ruins":
            role = "site" if shape not in ("line", "point") else role
        return Classification(key, role, 3 if key != "ruin" or name else 1)
    if historic in CASTLES or building in CASTLES:
        lookup = {"palace": "stately_home", "manor_house": "stately_home",
                  "fortress": "fort", "fortified_house": "castle"}
        raw = historic if historic in CASTLES else building
        kind = lookup.get(raw, raw)
        role = "cue" if shape == "point" else form if has_building or has_part else "site"
        return Classification(kind, role, 4 if name else 3)
    if historic in ("manor", "palace", "stately_home") or known_name and NAME_HOUSE.search(name):
        return Classification("stately_home", form if has_building or has_part or shape == "point" else "site", 3)
    if known_name and NAME_CASTLE.search(name) and not NAME_MISLEADING_CASTLE.search(name):
        if listed or tourism:
            return Classification("castle", form if has_building or has_part or shape == "point" else "site", 3)
    if building in WORSHIP or use in WORSHIP or part in WORSHIP or amenity == "place_of_worship" or historic in (
            "church", "monastery", "abbey", "chapel", "cathedral", "religious") or known_name and (
            NAME_CATHEDRAL.search(name) or NAME_MINSTER.search(name) or NAME_ABBEY.search(name)):
        if building == "cathedral" or NAME_CATHEDRAL.search(name):
            kind = "cathedral"
        elif building == "minster" or NAME_MINSTER.search(name):
            kind = "minster"
        elif building in ("abbey", "monastery") or historic in ("abbey", "monastery") or NAME_ABBEY.search(name):
            kind = "abbey"
        elif building in ("mosque", "synagogue", "temple", "gurdwara", "pagoda", "shrine"):
            kind = building
        elif building == "chapel" or historic == "chapel":
            kind = "chapel"
        elif building == "church" or historic == "church" or t.get("religion") in CHRISTIAN:
            kind = "church"
        else:
            kind = "worship"
        if shape != "point" and not (has_building or has_part):
            form = "site"
        # A labelled chapel inside a shopping centre does not establish a freestanding building.
        if building in PRIVATE_BUILDINGS:
            form = "site"
        return Classification(kind, form, 4 if kind in ("cathedral", "minster") else 3 if kind == "abbey" else 2)
    if building in ("grandstand", "stadium", "sports_hall") or part in ("grandstand", "stadium", "stands"):
        return Classification("grandstand" if building == "grandstand" or part in ("grandstand", "stands")
                              else "stadium", form, 3)
    if stadium and (name or t.get("leisure") == "stadium"):
        capacity = number(str(t.get("capacity", "")).replace(",", ""), maximum=250000)
        return Classification("stadium" if t.get("leisure") == "stadium" else "sports_ground",
                              "cue" if shape == "point" else "site",
                              4 if capacity is not None and capacity >= 20000 else 3)
    if man_made == "tower" or tower or building == "tower" or NAME_TOWER.search(name):
        if tower == "clock" or "clock tower" in name.lower():
            kind = "clock_tower"
        elif "water tower" in name.lower():
            kind = "water_tower"
        elif tower in ("observation", "lookout"):
            kind = "observation_tower"
        elif tower in ("communication", "telecommunication", "transmission", "radio"):
            kind = "communications_tower"
        elif any(v in name.lower() for v in ("bell tower", "belfry", "campanile")):
            kind = "religious_tower"
        elif "spire" in name.lower() or "steeple" in name.lower():
            kind = "spire"
        else:
            kind = "tower"
        return Classification(kind, form, 3 if name or height else 2)
    if power := t.get("power"):
        if power == "plant" and t.get("plant:source") not in ("wind", "solar", "hydro"):
            return Classification("industrial_site", "cue" if shape == "point" else "site", 3)
    if known_name and NAME_WORKS.search(name) and (has_building or t.get("industrial") or historic or tourism):
        return Classification("industrial", form if has_building or shape == "point" else "site", 3)
    if building in INDUSTRIAL or use in INDUSTRIAL or t.get("industrial") == "yes":
        # A later area filter retains genuinely large industrial roofs.
        return Classification("industrial", form, 2)
    if (building in CIVIC or amenity in CIVIC or known_name and NAME_CIVIC.search(name)
            or man_made == "obelisk" or historic in ("monument", "memorial")):
        if NAME_CIVIC.search(name) or amenity in ("townhall", "town_hall", "city_hall"):
            kind = "town_hall"
        elif man_made == "obelisk":
            kind = "obelisk"
        elif historic in ("monument", "memorial"):
            kind = "monument"
        else:
            kind = "civic"
        if not has_building and not has_part and shape != "point" and kind in ("civic", "town_hall"):
            form = "site"
        return Classification(kind, form, 3 if name and kind != "monument" else 2)
    if t.get("military") in ("fort", "bunker") and (name or historic in ("fort", "castle")):
        return Classification("fort", form if has_building or shape == "point" else "site", 3)
    if historic == "archaeological_site" and name and (NAME_CASTLE.search(name) or NAME_ABBEY.search(name)):
        return Classification("archaeological_site", "site", 3)
    if has_part:
        return Classification("building_part", "component", 2 if height and height >= 28 else 1)
    if has_building and shape != "point" and (height is not None and height >= 33 or
                                             levels is not None and levels >= 10):
        return Classification("highrise", form, 3)
    if has_building and shape != "point" and known_name and listed and building not in PRIVATE_BUILDINGS:
        return Classification("historic_building", form, 2)
    if t.get("type") == "building":
        return Classification("building_site", "site", 1)
    return None


def condition(tags):
    if (tags.get("historic") == "ruins" or tags.get("building") == "ruins" or
            tags.get("ruins") in ("yes", "building", "castle", "church", "abbey")):
        return "ruin"
    if tags.get("abandoned") == "yes":
        return "abandoned"
    if tags.get("disused") == "yes":
        return "disused"
    return None


def heights(tags):
    result = {
        "height_m": distance(tags.get("height") or tags.get("building:height"), minimum=.15),
        "min_height_m": distance(tags.get("min_height")),
        "roof_height_m": distance(tags.get("roof:height"), maximum=160),
        "levels": number(tags.get("building:levels"), maximum=130),
        "min_level": number(tags.get("building:min_level"), maximum=130),
        "roof_levels": number(tags.get("roof:levels"), maximum=40),
        "width_m": distance(tags.get("width"), maximum=500, minimum=.1),
        "diameter_m": distance(tags.get("diameter"), maximum=350, minimum=.1),
    }
    top = result["height_m"]
    if top is not None:
        if result["min_height_m"] is not None and result["min_height_m"] > top:
            result["min_height_m"] = None
        if result["roof_height_m"] is not None and result["roof_height_m"] > top - (result["min_height_m"] or 0):
            result["roof_height_m"] = None
        if result["roof_height_m"] is not None:
            result["eaves_m"] = round(top - result["roof_height_m"], 3)
    return {key: value for key, value in result.items() if value is not None}
