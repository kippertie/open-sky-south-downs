"""Small authoring guide for distinctive coastal lights and windmills.

These are deliberately hand-authored, coarse model cues, keyed to existing
``towns.sqlite3`` feature UIDs. Dimensions are tower/body dimensions, not
elevation of the light above sea level. ``None`` means that I did not find a
clear primary-source measurement. Stripe fractions are measured from the
bottom of the shaft; the lantern and its housing are treated separately.

Tuples:
    LIGHTS[uid] = (height_m, base_radius_m, body_colour,
                   ((bottom_fraction, top_fraction, colour), ...),
                   lantern_colour, polygon_sides)
    MILLS[uid] = (tower_to_cap_m, body_colour, 'tower'|'post'|'smock', sails)

The categories are intentionally simple. They do not describe light flash
patterns, roofs, galleries, or attached buildings. A mill sail count of zero
means absent or not confidently established for the current landmark model.
See daymarks.md for the public primary references used for authoring.
"""

LIGHTS = {
    # Southern coast and Isle of Wight
    "w1115212248": (27.0, None, "white", (), "white", 8),  # St Catherine's Point
    "w128637893": (26.0, None, "white", (), "red", 16),  # Hurst Point high light
    "w272154160": (12.0, None, "white", (), "white", 16),  # Anvil Point
    "w673283498": (41.0, None, "white", ((0.36, 0.64, "red"),), "white", 16),  # Portland Bill
    "w1049367506": (33.0, None, "stone", ((0.34, 0.66, "red"),), "red", 16),  # Beachy Head
    "w971361900": (43.0, 1.8, "white", ((0.18, 0.34, "black"), (0.66, 0.82, "black")), "black", 16),  # Dungeness footprint
    "n6518689372": (28.0, 3.45, "white", (), "white", 16),  # Start Point, Devon
    "w706928908": (27.0, None, "white", (), "white", 16),  # Trevose Head
    "w845047907": (26.0, None, "white", (), "white", 8),  # Godrevy tower/daymark
    "w27301930": (5.0, None, "white", (), "white", 4),  # Berry Head compact lantern tower
    "w212790843": (26.0, None, "white", ((0.18, 0.25, "red"), (0.44, 0.51, "red"), (0.70, 0.77, "red")), "white", 16),  # Happisburgh
    "w673125459": (26.5, 4., "white", (), "white", 16),  # Flamborough Head
    # Wales: the source layer has no Bardsey tower footprint; these existing
    # St Tudwal and South Stack features are the closest useful Nefyn / Anglesey cues.
    "w355177150": (11.0, None, "white", (), "white", 16),  # St Tudwal's
    "n1583337170": (28.0, None, "white", (), "white", 16),  # Goleudy Ynys Lawd / South Stack
    "w1053071999": (17.0, 3.28, "white", (), "white", 16),  # Strumble Head
    "w138650440": (30.0, 4., "white", (), "white", 16),  # Flat Holm
}

MILLS = {
    # Sussex and Isle of Wight gliding-country landmarks
    "w591243626": (None, "brick", "tower", 0),  # Halnaker; sails absent
    "w430231562": (None, "buff", "post", 4),  # Oldland
    "w1004581853": (11.5, "black", "post", 4),  # High Salvington footprint
    "w954232944": (None, "black", "tower", 0),  # Jack, Clayton
    "w954232943": (None, "buff", "post", 0),  # Jill, current count left unknown
    "n2387351": (11.6, "stone", "tower", 4),  # Bembridge; 38 ft tower, 32 ft base diameter
    # Other highly legible English and Welsh examples
    "w348164047": (None, "brick", "tower", 8),  # Heckington, eight-sail landmark
    "n307455634": (None, "white", "post", 4),  # Saxtead Green
    "w449391181": (None, "buff", "smock", 0),  # Cranbrook Union Mill; count left unknown
    "w1391188319": (21.5, "brick", "tower", 4),  # Berney Arms drainage mill
    "w375703172": (None, "brick", "tower", 0),  # Cley; current sail count not stated by owner
    "n27732485": (None, "white", "post", 4),  # Pitstone
    "w560090333": (11.0, "stone", "tower", 4),  # Chesterton, unusual stone daymark form
    "w188801841": (None, "stone", "tower", 0),  # Melin Llynon; current sail count not stated
}

