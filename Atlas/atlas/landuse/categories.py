"""Tag rules for physical land use and ground cover in OSM area geometry."""

CATEGORIES = (
    "industrial", "port", "storage", "railway", "commercial", "retail", "paved",
    "road", "footway", "landfill", "quarry", "construction", "military", "power",
    "residential", "sports", "golf", "recreation", "pitch", "park", "allotments",
    "garden", "orchard", "woodland", "broadleaf", "conifer", "mixed_woodland",
    "bare_rock", "beach", "mud", "sand", "heath", "scrub", "wetland", "farmland",
    "grass", "meadow", "airfield", "water", "brownfield", "farmyard", "gravel",
    "earth", "cemetery", "camping", "shingle", "parking", "marsh", "moorland",
)
BITS = {name: 1 << i for i, name in enumerate(CATEGORIES)}
ALL_BITS = (1 << len(CATEGORIES)) - 1

LANDUSE = {
    "industrial": "industrial", "port": "port", "harbour": "port", "harbor": "port",
    "depot": "storage", "storage": "storage", "storage_yard": "storage",
    "railway": "railway", "commercial": "commercial", "retail": "retail",
    "landfill": "landfill", "quarry": "quarry", "construction": "construction",
    "military": "military", "power": "power", "residential": "residential",
    "recreation_ground": "recreation", "village_green": "recreation",
    "park": "park", "garden": "garden", "allotments": "allotments",
    "orchard": "orchard", "forest": "woodland", "wood": "woodland",
    "peat_cutting": "quarry", "brownfield": "brownfield",
    "farmland": "farmland", "farm": "farmland", "greenhouse_horticulture": "farmland",
    "plant_nursery": "farmland", "vineyard": "farmland", "farmyard": "farmyard",
    "grass": "grass", "meadow": "meadow", "reservoir": "water", "basin": "water",
    "cemetery": "cemetery", "aeroway": "airfield",
}
NATURAL = {
    "wood": "woodland", "forest": "woodland", "water": "water", "wetland": "wetland",
    "bare_rock": "bare_rock", "rock": "bare_rock", "scree": "bare_rock",
    "shingle": "shingle", "beach": "beach", "sand": "sand", "dune": "sand",
    "mud": "mud", "heath": "heath", "moor": "moorland", "fell": "moorland",
    "scrub": "scrub", "grassland": "grass",
}
LEISURE = {
    "sports_centre": "sports", "sports_hall": "sports", "stadium": "sports",
    "track": "sports", "pitch": "pitch", "golf_course": "golf", "miniature_golf": "golf",
    "park": "park", "garden": "garden", "common": "recreation", "playground": "recreation",
    "recreation_ground": "recreation", "dog_park": "recreation", "nature_reserve": None,
    "marina": None,
}
LANDCOVER = {
    "trees": "woodland", "wood": "woodland", "grass": "grass", "scrub": "scrub",
    "bare_rock": "bare_rock", "sand": "sand", "shingle": "shingle", "water": "water",
}
PAVED = frozenset(("paved", "asphalt", "concrete", "concrete:plates", "concrete:lanes", "concrete:slabs",
                   "paving_stones", "sett", "cobblestone", "unhewn_cobblestone", "brick", "chipseal",
                   "metal", "rubber", "tartan", "bitumen", "tarmac", "wood"))
COVER = {
    "sand": "sand", "gravel": "gravel", "fine_gravel": "gravel", "compacted": "gravel",
    "pebblestone": "shingle", "shingle": "shingle", "ground": "earth", "dirt": "earth",
    "earth": "earth", "soil": "earth", "mud": "mud", "rock": "bare_rock", "bare_rock": "bare_rock",
    "grass": "grass", "grass_paver": "grass",
}
PORT = frozenset(("port", "harbour", "harbor", "dock", "dockyard", "container_port", "container_terminal",
                  "ferry_terminal", "shipyard", "boatyard", "marina", "wharf", "quay"))
STORAGE = frozenset(("warehouse", "depot", "storage", "storage_yard", "container_terminal",
                     "container_storage", "distribution", "logistics", "timber_yard", "scrap_yard",
                     "scrapyard", "car_storage", "vehicle_storage", "recycling", "lumber"))
GENUINE_POWER = frozenset(("plant", "substation", "generator", "station", "switchgear"))
ACTUAL_RAIL = frozenset(("yard", "depot", "workshop", "terminal", "siding"))
FOOT = frozenset(("footway", "pedestrian", "path", "steps", "cycleway", "bridleway", "corridor", "platform"))
EXCLUDE_HIGHWAY = frozenset(("bus_stop", "street_lamp", "crossing", "traffic_signals",
                             "give_way", "stop", "milestone", "motorway_junction", "proposed", "construction"))
EXCLUDE_BOUNDS = frozenset(("administrative", "protected_area", "national_park", "census",
                            "political", "historic", "statistical", "postal_code", "maritime", "region"))
KEYS = ("landuse", "natural", "leisure", "landcover", "surface", "area:highway", "highway",
        "amenity", "industrial", "railway", "power", "military", "aeroway", "man_made",
        "waterway", "water", "wetland", "golf", "harbour", "port", "tourism")


def classify(tags, from_way):
    """Return a bitmask for an assembled area. Mapped categories may overlap."""
    area = tags.get("area")
    if (area == "no" or tags.get("building", "no") != "no" or tags.get("building:part", "no") != "no" or
            tags.get("boundary") in EXCLUDE_BOUNDS or tags.get("admin_level") or
            tags.get("location") in ("underground", "underwater", "roof", "rooftop", "indoor") or
            tags.get("tunnel", "no") != "no" or tags.get("bridge", "no") != "no" or tags.get("indoor") == "yes"):
        return 0
    if not from_way and tags.get("type") not in (None, "multipolygon"):
        return 0

    landuse, natural, leisure = (tags.get(k) for k in ("landuse", "natural", "leisure"))
    highway, rail, power = (tags.get(k) for k in ("highway", "railway", "power"))
    amenity, man_made, waterway = (tags.get(k) for k in ("amenity", "man_made", "waterway"))
    aid, industry, wet = (tags.get(k) for k in ("aeroway", "industrial", "wetland"))
    cover, golf, surface = (tags.get(k) for k in ("landcover", "golf", "surface"))
    specific_road = tags.get("area:highway")
    if highway and (area == "yes" or not from_way):
        specific_road = specific_road or highway
    if leisure == "track" and from_way and area != "yes":
        leisure = None
    values = {LANDUSE.get(landuse), NATURAL.get(natural), LEISURE.get(leisure), LANDCOVER.get(cover)}
    values.discard(None)
    # Linear closed loops do not become cover merely because they close.
    # A recognized intrinsically polygonal use is an independent area cue.
    if specific_road and specific_road not in EXCLUDE_HIGHWAY:
        values.add("footway" if specific_road in FOOT else "road")

    if man_made in ("works", "wastewater_plant", "water_works", "gasworks", "pumping_station"):
        values.add("industrial")
    if industry and industry not in ("no", "disused", "abandoned") and (values or area == "yes" or not from_way):
        values.add("industrial")
    if industry in PORT or amenity == "ferry_terminal" or man_made in ("quay", "wharf", "shipyard", "boatyard"):
        if not from_way or values or area == "yes" or man_made in ("shipyard", "boatyard"):
            values.add("port")
    if tags.get("port") not in (None, "no") or tags.get("harbour") == "yes":
        # A named harbour's open-water polygon stays a water polygon.
        if "water" not in values and (not from_way or area == "yes" or values or landuse in ("industrial", "port")):
            values.add("port")
    if (industry in STORAGE and (values or area == "yes" or not from_way)) or man_made == "storage":
        values.add("storage")
    if amenity == "recycling" and tags.get("recycling_type") == "centre":
        values.add("storage")
    if rail in ACTUAL_RAIL or rail == "platform" and (area == "yes" or not from_way):
        values.add("railway")
    if power in GENUINE_POWER or man_made in ("solar_panel", "wind_farm"):
        values.add("power")
    if tags.get("military") in ("base", "barracks", "airfield", "naval_base", "school", "training_area", "range"):
        values.add("military")
    if "pitch" in values:
        values.add("sports")
    if golf in ("driving_range", "green", "fairway", "rough", "tee", "bunker"):
        values.add("golf")
        if golf == "bunker" and surface is None:
            values.add("sand")
    if "woodland" in values:
        leaf, old = tags.get("leaf_type"), tags.get("wood")
        if leaf in ("broadleaved", "broadleaf") or leaf is None and old == "deciduous":
            values.add("broadleaf")
        elif leaf in ("needleleaved", "coniferous") or leaf is None and old == "coniferous":
            values.add("conifer")
        elif leaf == "mixed" or leaf is None and old == "mixed":
            values.add("mixed_woodland")
    if wet and wet != "no":
        values.add("wetland")
        if wet in ("tidalflat", "tidal_flat", "mud", "mudflat"):
            values.add("mud")
        if wet in ("marsh", "saltmarsh", "swamp", "reedbed"):
            values.add("marsh")
    if waterway in ("riverbank", "dock") or tags.get("water") in ("dock", "river", "lake", "pond", "reservoir", "canal", "harbour", "basin"):
        values.add("water")
    if waterway == "canal" and (not from_way or area == "yes"):
        values.add("water")
    if landuse == "basin" and tags.get("basin") in ("detention", "infiltration", "dry_detention"):
        values.discard("water")
    if aid in ("aerodrome", "airstrip", "apron", "helipad") or aid in ("runway", "taxiway") and (area == "yes" or not from_way):
        values.add("airfield")
    if amenity in ("parking", "motorcycle_parking") and tags.get("parking", "surface") in ("surface", "street_side", "layby", "lane"):
        values.add("parking")
    if amenity == "grave_yard":
        values.add("cemetery")
    if tags.get("tourism") in ("camp_site", "caravan_site"):
        values.add("camping")
    if man_made in ("hardstanding", "hard_standing"):
        values.add("paved")
    inferred_linear = (highway or rail in ("rail", "light_rail", "tram", "narrow_gauge") or
                       natural in ("coastline", "cliff", "tree", "tree_row") or power in ("line", "minor_line") or
                       aid in ("runway", "taxiway") or waterway in ("ditch", "drain", "stream", "river", "canal"))
    if not values and from_way and area != "yes" and (inferred_linear or not tags.get("surface")):
        return 0
    # Surface-only geometries take an explicit area marker. This keeps
    # colour tags on loops of paths, walls and service roads out of the layer.
    if surface and (values or area == "yes" or not from_way):
        mapped_surfaces = set(surface.split(";"))
        if mapped_surfaces & PAVED:
            values.add("paved")
        values.update(COVER[s] for s in mapped_surfaces if s in COVER)
    if "water" in values:
        values.discard("port")
        values.discard("paved")
    return sum(BITS[s] for s in values)
