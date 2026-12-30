"""Select public civic geometry and controlled physical OSM attributes."""

from __future__ import annotations

import math
import re

from ...landuse import categories as landuse

KINDS = (
    "village_green", "public_square", "pedestrian_area", "churchyard", "cemetery",
    "lychgate", "market_cross", "wayside_cross", "war_memorial", "monument",
    "clock_tower", "bandstand", "fountain", "telephone_kiosk", "post_box",
    "village_pump", "public_well", "maypole", "village_sign", "stocks", "milestone",
    "wayside_shrine",
)
GROUND = frozenset(KINDS[:5])
FORMS = frozenset("""
    obelisk statue bust stele column pillar cross celtic_cross stone cairn cenotaph
    sculpture arch stone_cross market_cross wayside_cross pedestal standing_stone
    commemorative_stone wall_aedicule pillar_box wall_box lamp_box octagonal circular
    rectangular square drinking decorative wellhead pump historic bell four_sided
""".split())
MEMORIAL_FORMS = frozenset("""
    obelisk statue bust stele column pillar cross celtic_cross stone cairn cenotaph
    sculpture arch stone_cross market_cross wayside_cross pedestal standing_stone
    commemorative_stone
""".split())
MEMORIAL_EXCLUDED = frozenset("""
    grave gravestone tomb crypt burial burial_vault plaque brass tablet bench tree
    stolperstein blue_plaque memorial_plaque marker flower flowers individual_grave
    grave_marker grave_stone headstone footstone mausoleum funerary_urn funerary_monument
""".split())
SURFACES = frozenset("""
    grass grass_paver lawn paving_stones sett cobblestone unhewn_cobblestone stone brick
    slate flagstone flagstones asphalt tarmac concrete concrete_slabs paved compacted
    gravel fine_gravel pebblestone loose_gravel sand ground earth dirt wood decking
    unpaved turf shingle resin_bound_gravel
""".split())
MATERIALS = frozenset("""
    stone brick red_brick limestone sandstone granite flint iron cast_iron wrought_iron
    steel corten_steel bronze brass copper timber oak wood marble slate concrete render
    stucco glass ceramic terracotta aluminium zinc local_stone ashlar composite yorkstone
    portland_stone purbeck_stone bath_stone gritstone ironstone
""".split())
ROOFS = frozenset("""
    gabled hipped half_hipped pyramidal flat conical cone onion dome skillion
    round gambrel mansard saltbox pitched
""".split())
KIOSK = frozenset(("k1", "k2", "k3", "k4", "k5", "k6", "k7", "k8", "k9", "k10", "k11"))
BOX = {
    "pillar": "pillar", "pillar_box": "pillar", "wall": "wall", "wall_box": "wall",
    "lamp": "lamp", "lamp_box": "lamp", "meter": "meter", "rv": "rv", "parcel": "parcel",
}
COLOURS = frozenset(("red", "dark_red", "green", "blue", "black", "white", "grey", "cream",
                     "gold", "silver", "brown", "bronze", "purple", "yellow", "orange"))
COLOUR_HEX = re.compile(r"#[0-9a-f]{3}(?:[0-9a-f]{3})?")
DIMENSION = re.compile(r"(\d+(?:[.,]\d+)?)\s*(m|cm|mm|ft|')?")
BEARING = re.compile(r"(\d+(?:\.\d+)?)\s*(?:°|deg)?")
COMPASS = {v: i * 22.5 for i, v in enumerate("n nne ne ene e ese se sse s ssw sw wsw w wnw nw nnw".split())}
DROP_LOCATION = {"underground", "underwater", "roof", "rooftop", "indoor"}
VILLAGE_GREEN = {"village_green", "town_green", "town_or_village_green", "registered_village_green"}
ACCESS = {"yes", "public", "permissive", "private", "no", "customers", "destination", "restricted"}
REGISTRATION = {
    "registered_village_green", "town_or_village_green", "village_green", "town_green",
    "scheduled_monument", "listed_building", "conservation_area", "registered_park_and_garden",
}
REF_KEYS = {
    "ref:nhle": "nhle", "ref:he": "nhle", "ref:cadw": "cadw",
    "ref:hes": "hes", "ref:historic_scotland": "hes", "ref:scheduled_monument": "scheduled_monument",
}
SAFE_REF = re.compile(r"[A-Z]{0,4}[ -]?\d{1,12}")
GRADE = {
    "i": "I", "1": "I", "ii": "II", "2": "II", "ii*": "II*", "2*": "II*",
    "a": "A", "b": "B", "c": "C",
}
GATES = {"lychgate", "lych_gate"}
SMALL_CIVIC = {
    "maypole", "may_pole", "village_sign", "town_sign", "stocks", "pillory",
    "milestone", "milepost", "mile_stone",
}
TAGS = {
    "landuse": VILLAGE_GREEN | {"cemetery", "churchyard", "church_yard"},
    "leisure": VILLAGE_GREEN | {"bandstand"},
    "place": VILLAGE_GREEN | {"square"},
    "designation": VILLAGE_GREEN,
    "amenity": SMALL_CIVIC | {"grave_yard", "churchyard", "church_yard", "cemetery", "burial_ground",
                             "marketplace", "bandstand", "fountain", "drinking_fountain", "drinking_water", "telephone",
                             "post_box", "water_pump"},
    "area:highway": {"pedestrian"},
    "highway": {"pedestrian"},
    "historic": SMALL_CIVIC | GATES | {
        "market_cross", "wayside_cross", "clock_tower", "war_memorial", "monument", "memorial",
        "water_pump", "water_well", "pump", "well", "wayside_shrine",
    },
    "building": GATES | {"clock_tower", "bandstand", "telephone_box", "telephone_kiosk"},
    "man_made": SMALL_CIVIC | GATES | {
        "market_cross", "clock_tower", "bandstand", "fountain", "telephone_box", "water_well", "water_pump",
        "obelisk", "wayside_shrine",
    },
    "barrier": GATES,
    "gate:type": GATES,
    "memorial": {"market_cross", "war_memorial"},
    "memorial:type": {"market_cross", "war_memorial"},
    "monument": {"market_cross", "wayside_cross", "war_memorial"},
    "tower:type": {"clock", "clock_tower"},
    "cemetery": {"churchyard", "church_yard"},
}
PAIRS = tuple((key, value) for key, values in TAGS.items() for value in sorted(values))
KIOSK_KEYS = ("telephone:kiosk", "booth", "booth:type", "kiosk:type", "model")
PAIRS += tuple((key, code) for key in KIOSK_KEYS[:-1] for value in sorted(KIOSK) for code in (value, value.upper()))


def norm(value):
    return (value or "").strip().lower().replace(" ", "_").replace("-", "_")


def in_tokens(tags, key, choices):
    return sorted({norm(item) for item in (tags.get(key) or "").split(";")} & choices)


def numbers(value, upper=1000.):
    value = value or ""
    matched = DIMENSION.fullmatch(value.strip().lower())
    if not matched:
        return None
    text, unit = matched.groups()
    factor = {None: 1., "m": 1., "cm": .01, "mm": .001, "ft": .3048, "'": .3048}[unit]
    result = float(text.replace(",", ".")) * factor
    return round(result, 3) if math.isfinite(result) and .01 <= result <= upper else None


def bearing(value):
    value = (value or "").strip().lower()
    if value in COMPASS:
        return COMPASS[value]
    parsed = BEARING.fullmatch(value)
    if parsed:
        degrees = float(parsed[1])
        if 0. <= degrees <= 360.:
            return degrees % 360.
    return None


def kind(tags, role):
    amenity, historic, building = (norm(tags.get(k)) for k in ("amenity", "historic", "building"))
    man_made, memorial, monument = (norm(tags.get(k)) for k in ("man_made", "memorial", "monument"))
    land, leisure, place = (norm(tags.get(k)) for k in ("landuse", "leisure", "place"))
    subtype = norm(tags.get("memorial:type"))
    if (tags.get("location") in DROP_LOCATION or tags.get("indoor") in {"yes", "room", "area"}
            or tags.get("demolished") == "yes" or historic in {"tomb", "grave", "gravestone"}
            or any(in_tokens(tags, key, MEMORIAL_EXCLUDED)
                   for key in ("memorial", "memorial:type", "monument", "monument:type", "historic"))
            or burial_feature(tags)):
        return None
    if role == "line" and not (
        "lychgate" in {building, historic, man_made, norm(tags.get("barrier")), norm(tags.get("gate:type"))}
        or "lych_gate" in {building, historic, man_made, norm(tags.get("barrier")), norm(tags.get("gate:type"))}
    ):
        return None
    open_area = role != "line" and building in {"", "no", "churchyard"} and tags.get("area") != "no"
    if open_area:
        if land in VILLAGE_GREEN or leisure in VILLAGE_GREEN or place in VILLAGE_GREEN or (
                norm(tags.get("designation")) in VILLAGE_GREEN and role == "area"):
            return "village_green"
        if (amenity in {"grave_yard", "churchyard", "church_yard"} or land in {"churchyard", "church_yard"}
                or norm(tags.get("cemetery")) in {"churchyard", "church_yard"}):
            return "churchyard"
        if land == "cemetery" or amenity in {"cemetery", "burial_ground"}:
            return "cemetery"
        if norm(tags.get("access")) not in {"private", "no", "customers", "destination", "restricted"}:
            if place == "square" or amenity == "marketplace":
                return "public_square"
            if role == "area" and (tags.get("area:highway") == "pedestrian" or (
                    tags.get("highway") == "pedestrian" and
                    (tags.get("area") == "yes" or tags.get("type") == "multipolygon"))):
                return "pedestrian_area"
    variants = {building, historic, man_made, norm(tags.get("barrier")), norm(tags.get("gate:type"))}
    if variants & {"lychgate", "lych_gate"}:
        return "lychgate"
    if "market_cross" in {historic, memorial, monument, man_made, subtype}:
        return "market_cross"
    if historic == "wayside_cross" or monument == "wayside_cross":
        return "wayside_cross"
    if "wayside_shrine" in {historic, man_made}:
        return "wayside_shrine"
    if historic == "war_memorial" or "war_memorial" in {memorial, subtype, monument}:
        return "war_memorial"
    if ("clock_tower" in {man_made, historic, building, norm(tags.get("tower:type"))}
            or tags.get("tower:type") == "clock"):
        return "clock_tower"
    if (historic == "monument" or man_made == "obelisk" or
            (historic == "memorial" and {memorial, subtype, monument} & MEMORIAL_FORMS)):
        return "monument"
    if "bandstand" in {amenity, man_made, leisure, building}:
        return "bandstand"
    if (amenity in {"fountain", "drinking_fountain"} or man_made == "fountain"
            or amenity == "drinking_water" and tags.get("fountain") == "yes"):
        return "fountain"
    models = {norm(tags.get(k)) for k in KIOSK_KEYS}
    if (amenity == "telephone" or building in {"telephone_box", "telephone_kiosk"}
            or man_made == "telephone_box" or models & KIOSK):
        if (models & KIOSK or "booth" in {norm(tags.get("covered")), norm(tags.get("booth"))}
                or models & {"yes", "telephone_box", "phone_box"}
                or building in {"telephone_box", "telephone_kiosk"} or man_made == "telephone_box"):
            return "telephone_kiosk"
    if amenity == "post_box":
        return "post_box"
    if (man_made in {"water_well", "water_pump"} or amenity == "water_pump"
            or historic in {"water_pump", "pump", "water_well", "well"}):
        if historic in {"water_pump", "pump"} or tags.get("pump") in {"manual", "hand", "yes"}:
            return "village_pump"
        if historic in {"well", "water_well"} or tags.get("access") in {"yes", "public"}:
            return "public_well"
    for civic, variants in (
        ("maypole", {"maypole", "may_pole"}), ("village_sign", {"village_sign", "town_sign"}),
        ("stocks", {"stocks", "pillory"}), ("milestone", {"milestone", "milepost", "mile_stone"}),
    ):
        if variants & {historic, man_made, amenity}:
            return civic
    return None


def burial_feature(tags):
    """Exclude individual burial features without reading names or inscriptions."""
    return (norm(tags.get("grave")) not in {"", "no"} or
            norm(tags.get("tomb")) not in {"", "no"} or
            norm(tags.get("burial")) not in {"", "no"} or
            norm(tags.get("cemetery")) in MEMORIAL_EXCLUDED)


def fields(tags, selected, role, from_way):
    fields = {}
    forms = set()
    for key in ("memorial", "memorial:type", "monument", "shape", "shape:plan", "fountain:type",
                "war_memorial:type"):
        forms.update(in_tokens(tags, key, FORMS))
    if selected == "wayside_cross" and not forms:
        forms.add("cross")
    if selected == "market_cross":
        forms.add("market_cross")
    if tags.get("man_made") == "obelisk":
        forms.add("obelisk")
    if selected == "fountain" and tags.get("amenity") in {"drinking_water", "drinking_fountain"}:
        forms.add("drinking")
    if forms:
        fields["form"] = sorted(forms)
    for label, keys, allowed in (
        ("surface", ("surface",), SURFACES),
        ("material", ("material", "building:material", "memorial:material", "fountain:material"), MATERIALS),
        ("roof_material", ("roof:material",), MATERIALS | {"tile", "tiles", "thatch", "lead", "shingle"}),
        ("roof_shape", ("roof:shape",), ROOFS),
    ):
        tokens = sorted({v for key in keys for v in in_tokens(tags, key, allowed)})
        if tokens:
            fields[label] = tokens
    colour = set()
    for key in ("colour", "color", "building:colour", "building:color", "kiosk:colour", "post_box:colour"):
        for item in (tags.get(key) or "").split(";"):
            val = norm(item).replace("gray", "grey")
            if val in COLOURS or COLOUR_HEX.fullmatch(val):
                colour.add(val)
    if colour:
        fields["colour"] = sorted(colour)
    dimensions = {}
    for key in ("height", "width", "length", "diameter", "roof:height"):
        d = numbers(tags.get(key), 250. if "height" in key else 1500.)
        if d is not None:
            dimensions[key.replace(":", "_")] = d
    if dimensions:
        fields["tagged_dimensions_m"] = dimensions
    direction = bearing(tags.get("direction"))
    if direction is not None and selected not in GROUND:
        fields["direction_true_deg"] = direction
    access = norm(tags.get("access"))
    if access in ACCESS:
        fields["access"] = access
    if selected == "telephone_kiosk":
        options = {norm(tags.get(k)) for k in KIOSK_KEYS}
        if options & KIOSK:
            fields["kiosk_model"] = sorted(v.upper() for v in options & KIOSK)
    if selected == "post_box":
        options = {norm(tags.get(k)) for k in ("post_box:type", "post_box:mounting", "post_box:design")}
        designs = sorted({BOX[option] for option in options if option in BOX})
        if designs:
            fields["post_box_type"] = designs
    if selected == "public_square":
        if tags.get("amenity") == "marketplace":
            fields["square_type"] = "marketplace"
        elif tags.get("place") == "square":
            fields["square_type"] = "mapped_square"
    registration = {}
    designation = norm(tags.get("designation"))
    if designation in REGISTRATION:
        registration["designation"] = designation
    heritage = tags.get("heritage")
    if heritage and heritage.strip(" ") in "123456789" and len(heritage.strip(" ")) == 1:
        registration["heritage_level"] = int(heritage)
    for key in ("listed_status", "heritage:listed_status"):
        raw = (tags.get(key) or "").strip().lower().removeprefix("grade ").removeprefix("category ")
        if raw in GRADE:
            registration["grade"] = GRADE[raw]
    for key, prefix in REF_KEYS.items():
        ref = (tags.get(key) or "").strip().upper()
        if SAFE_REF.fullmatch(ref):
            registration.setdefault("register_refs", {})[prefix] = ref
    if registration:
        fields["registration"] = registration
    if role == "area":
        mask = landuse.classify(tags, from_way)
        groups = ("recreation", "cemetery", "footway", "paved", "grass", "gravel")
        overlap = [g for g in groups if mask & landuse.BITS[g]]
        if overlap:
            fields["landuse_classes_expected"] = overlap
    return fields
