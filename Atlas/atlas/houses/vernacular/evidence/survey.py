"""Curated offline roof test targets; coordinates are BNG metres (EPSG:27700).
Generated from the existing OSM .bld cache and inspected stage/Houses previews.
No OSM identifiers, addresses, or occupant information are included.
"""

# A tagged source roof: OSM roof:material=thatch/thatched (cover code 3).
# status refers only to the available preview stage, not the final runtime.
THATCH = [
    {"place": "Mildenhall, Wiltshire", "e": 420939, "n": 169621,
     "source": "residential thatch tag in cached .bld", "preview": "cover=3 present"},
    {"place": "Mildenhall, Wiltshire", "e": 421078, "n": 169748,
     "source": "residential thatch tag in cached .bld", "preview": "cover=3 present"},
    {"place": "Ramsbury, Wiltshire", "e": 427274, "n": 171598,
     "source": "residential thatch tag in cached .bld", "preview": "cover=3 present"},
    {"place": "Aldbourne, Wiltshire", "e": 426453, "n": 175704,
     "source": "residential thatch tag in cached .bld", "preview": "cover=3 present"},
    {"place": "Froxfield, Wiltshire", "e": 429719, "n": 167881,
     "source": "residential thatch tag in cached .bld", "preview": "cover=3 present"},
    {"place": "Hungerford, Berkshire", "e": 433754, "n": 168312,
     "source": "residential thatch tag in cached .bld", "preview": "cover=3 present"},
    {"place": "Brighstone area, Isle of Wight", "e": 442699, "n": 82931,
     "source": "residential thatch tag in cached .bld", "preview": "tile not in available preview"},
    {"place": "Lyme Regis area, Dorset", "e": 334083, "n": 92004,
     "source": "residential thatch tag in cached .bld", "preview": "tile not in available preview"},
]

# Clusters of explicit OSM building=terrace footprints meeting area >=180 m2,
# long dimension >=22 m, and aspect ratio >=2.2. Group radius 130 m; clusters
# are spatially connected components of at least four qualifying footprints.
# angle_deg is each component's median footprint long-axis angle, degrees CCW
# from BNG east, modulo 180. The centre and count are for selecting camera views.
TERRACES = [
    {"place": "Sherborne St John / Basingstoke edge, Hampshire",
     "e": 463427, "n": 153982, "footprints": 200,
     "spread_m": [1278, 762], "median_axis_deg": 94},
    {"place": "Liss, Hampshire", "e": 478219, "n": 127474,
     "footprints": 31, "spread_m": [642, 442], "median_axis_deg": 39},
    {"place": "Minchinhampton, Gloucestershire", "e": 387583, "n": 200923,
     "footprints": 7, "spread_m": [130, 87], "median_axis_deg": 113},
    {"place": "Broadway, Worcestershire", "e": 410055, "n": 237970,
     "footprints": 4, "spread_m": [72, 50], "median_axis_deg": 90},
    {"place": "Wyke Regis / Weymouth, Dorset", "e": 366861, "n": 76996,
     "footprints": 91, "spread_m": [387, 1215], "median_axis_deg": 72},
    {"place": "Newport, Isle of Wight", "e": 449568, "n": 89776,
     "footprints": 5, "spread_m": [180, 196], "median_axis_deg": 121},
    {"place": "Caerphilly, Wales", "e": 315549, "n": 186718,
     "footprints": 40, "spread_m": [530, 233], "median_axis_deg": 100},
]


def validate():
    errors = []
    for label, rows in (("thatch", THATCH), ("terrace", TERRACES)):
        seen = set()
        for row in rows:
            point = (row["e"], row["n"])
            if point in seen:
                errors.append(f"{label}: duplicate centre {point}")
            seen.add(point)
            if not (0 <= row["e"] <= 700000 and 0 <= row["n"] <= 1300000):
                errors.append(f"{label}: centre outside plausible BNG range {point}")
    return errors
