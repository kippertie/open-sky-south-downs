"""Structured evidence for occupied streetside services and businesses."""

from __future__ import annotations

import re

from ..annotations.tags import COLOUR_KEYS, MATERIAL, MATERIAL_ALIASES, MATERIAL_KEYS, colour, normal
from ...monuments.greens.tags import bearing, numbers

# Values are exact OSM survey types. Broad retail types share a surface
# treatment, while the specific type remains available for deduplication.
SHOP_GROUPS = {
    "supermarket": "supermarket",
    "convenience": "convenience general village_store",
    "bakery": "bakery pastry",
    "butcher": "butcher seafood",
    "grocer": "greengrocer farm deli cheese health_food food",
    "pharmacy": "chemist pharmacy",
    "kiosk": "kiosk",
    "salon": "hairdresser barber beauty nail_salon",
    "retail": """
        alcohol antiques art baby_goods bag bed beverages bicycle books
        camera candy carpet charity chocolate clothes coffee confectionery convenience_food
        copyshop cosmetics curtain delicatessen department_store doityourself dry_cleaning
        e-cigarette electrical electronics fabric fashion fashion_accessories fishmonger
        florist frame furniture garden_centre gift hardware health hearing_aids herbalist
        household interior_decoration jewelry laundry leather lighting locksmith mobile_phone
        model motorcycle music musical_instrument newsagent nutrition optician outdoor
        paint pet photo pottery second_hand sewing shoes sports stationery tailor tattoo
        tea ticket tobacco toys travel_agency trophies vacuum_cleaner variety_store
        video video_games watches wine wool
    """,
}
AMENITIES = {
    "pub": "pub", "bar": "bar", "cafe": "cafe",
    "restaurant": "restaurant", "fast_food": "takeaway",
    "ice_cream": "cafe", "bank": "bank", "bureau_de_change": "bank",
    "post_office": "post_office", "pharmacy": "pharmacy", "inn": "pub",
}
SOURCES = {
    "shop": {tag: key for key, group in SHOP_GROUPS.items() for tag in group.split()},
    "amenity": AMENITIES,
    "tourism": {"hotel": "hotel", "motel": "hotel"},
    "office": {"estate_agent": "service", "travel_agent": "service"},
}
KINDS = tuple(sorted({kind for source in SOURCES.values() for kind in source.values()}))
PAIR_FILTER = tuple((key, tag) for key, source in SOURCES.items() for tag in sorted(source))
SUBTYPES = {(key + ":" + tag, kind) for key, source in SOURCES.items() for tag, kind in source.items()}
NOT_PUBLIC = {"private", "no", "employees", "staff", "members", "restricted", "permit"}
NOT_STREET = {"underground", "roof", "rooftop", "indoor", "online", "underwater"}
NONCOMMERCIAL_BUILDING = {
    "abandoned", "barn", "bungalow", "cabin", "caravan", "construction",
    "demolished", "detached", "disused", "farmhouse", "farm_house", "garage", "garages",
    "hangar", "house", "houseboat", "industrial", "factory", "proposed", "residential",
    "ruin", "ruins", "semidetached_house", "semi_detached_house", "shed", "warehouse",
}
DORMANT = ("abandoned", "closed", "demolished", "disused", "proposed", "vacant")
FACADE_MATERIAL = ("facade:material", "building:facade:material", "façade:material")
FACADE_COLOURS = tuple(k for k in COLOUR_KEYS["wall"] if "facade:" in k or "façade:" in k)
AFFIRMATIVE = {"yes", "true", "1", "only"}
GROUND = re.compile(r"[+-]?\d+(?:\.\d+)?")
RANGE = re.compile(r"[+-]?\d+\s*-\s*[+-]?\d+")
ENTRANCE_RANK = {"yes": 1, "entrance": 1, "shop": 2, "main": 2}
NON_STREET_DOOR = {"emergency", "exit", "garage", "home", "private", "service", "staff"}


def ground_floor(tags):
    """Only include a level-relative placement if level zero is listed."""
    value = tags.get("level")
    if value is None:
        return True
    for item in value.split(";"):
        item = item.strip()
        if (GROUND.fullmatch(item) and float(item) == 0) or normal(item) in {"ground", "g"}:
            return True
        if RANGE.fullmatch(item):
            a, b = re.split(r"(?<=\d)\s*-\s*(?=[+-]?\d)", item, maxsplit=1)
            if min(int(a), int(b)) <= 0 <= max(int(a), int(b)):
                return True
    return False


def public_place(tags):
    return not (
        any(normal(value) in NOT_PUBLIC for value in (tags.get("access") or "").split(";"))
        or normal(tags.get("location")) in NOT_STREET
        or normal(tags.get("indoor")) not in {"", "no"}
        or normal(tags.get("online")) == "only"
        or normal(tags.get("online_only")) in AFFIRMATIVE
        or normal(tags.get("home_business")) in AFFIRMATIVE
        or normal(tags.get("business")) in {"home", "online"}
        or normal(tags.get("mobile")) in AFFIRMATIVE
        or not ground_floor(tags)
    )


def classify(tags):
    """Return a controlled kind and subtype for one physical public frontage."""
    if not public_place(tags):
        return None
    if any(normal(tags.get(key)) in AFFIRMATIVE for key in (*DORMANT, "industrial")):
        return None
    if normal(tags.get("landuse")) in {"industrial", "construction", "farmyard"}:
        return None
    if any(normal(tags.get(k)) in NONCOMMERCIAL_BUILDING for k in ("building", "building:part")):
        return None
    for key, candidates in SOURCES.items():
        value = normal(tags.get(key))
        kind = candidates.get(value)
        if kind and not any(normal(tags.get(f"{state}:{key}")) in {value, "yes"} for state in (*DORMANT, "historic")):
            return kind, f"{key}:{value}"
    return None


def entrance(tags):
    """Return entry priority and optional surveyed true bearing."""
    rank = ENTRANCE_RANK.get(normal(tags.get("entrance")))
    if (rank is None or not public_place(tags) or normal(tags.get("door")) in NON_STREET_DOOR
            or normal(tags.get("entrance:type")) in NON_STREET_DOOR):
        return None
    direction = bearing(tags.get("entrance:direction"))
    if direction is None:
        direction = bearing(tags.get("direction"))
    return rank, direction


def values(tags, keys, parser):
    return {
        parsed
        for key in keys
        for raw in (tags.get(key) or "").split(";")
        if (parsed := parser(raw)) is not None
    }


def parse_material(raw):
    token = normal(raw)
    token = MATERIAL_ALIASES.get(token, token)
    return token if token in MATERIAL else None


def parse_colour(raw):
    parsed = colour(raw)
    if parsed and "rgb" in parsed:
        return tuple(parsed["rgb"])
    if parsed and parsed["format"] == "descriptive":
        return parsed["label"]
    return None


def fields(tags):
    """Return only explicitly mapped physical evidence."""
    attrs = {}
    material = values(tags, FACADE_MATERIAL, parse_material) or values(tags, MATERIAL_KEYS["wall"], parse_material)
    if len(material) == 1:
        attrs["facade_material"] = material.pop()
    colours = values(tags, FACADE_COLOURS, parse_colour) or values(tags, COLOUR_KEYS["wall"], parse_colour)
    if len(colours) == 1:
        selected = colours.pop()
        if isinstance(selected, tuple):
            attrs["facade_colour"] = list(selected)
        else:
            attrs["facade_colour_name"] = selected
    height = next((parsed for key in ("height", "building:height")
                   if (parsed := numbers(tags.get(key), upper=250)) is not None), None)
    if height is not None and height >= 1:
        attrs["height_m"] = height
    storeys = tags.get("building:levels", "").strip()
    if re.fullmatch(r"[1-9][0-9]?", storeys):
        attrs["storeys"] = int(storeys)
    direction = bearing(tags.get("entrance:direction"))
    if direction is not None:
        attrs["entrance_true_deg"] = direction
    return attrs
