"""Small allowlist for non-domestic premise evidence."""

from __future__ import annotations


BUILDINGS = {
    "office": ("office", "building_type"),
    "industrial": ("industrial", "building_type"),
    "warehouse": ("warehouse", "building_type"),
    "school": ("school", "building_type"),
    "university": ("university", "building_type"),
    "college": ("college", "building_type"),
    "hospital": ("hospital", "building_type"),
    "clinic": ("healthcare", "building_type"),
    "public": ("public_building", "building_type"),
}

AMENITIES = {
    "school": ("school", "explicit_site"),
    "university": ("university", "campus_site"),
    "college": ("college", "explicit_site"),
    "hospital": ("hospital", "explicit_site"),
    "clinic": ("healthcare", "explicit_site"),
    "community_centre": ("community_hall", "explicit_site"),
    "townhall": ("civic_office", "explicit_site"),
}

HEALTHCARE = {"hospital": "hospital", "clinic": "healthcare", "doctors": "healthcare",
              "dentist": "healthcare", "nursing_home": "care_home", "care_home": "care_home"}


def classify(tags, is_area):
    """Return category, evidence, reason; never return a tag or identifying value."""
    building = tags.get("building", "").casefold()
    if building in BUILDINGS:
        category, reason = BUILDINGS[building]
        return category, "building_type", reason
    amenity = tags.get("amenity", "").casefold()
    if amenity in AMENITIES:
        category, reason = AMENITIES[amenity]
        return category, "explicit_site" if is_area else "business_point", reason
    healthcare = tags.get("healthcare", "").casefold()
    if healthcare in HEALTHCARE:
        return HEALTHCARE[healthcare], "explicit_site" if is_area else "business_point", "healthcare_type"
    office = tags.get("office", "").casefold()
    if office and office not in {"no", "none"}:
        return "office", "business_point", "office_business"
    craft = tags.get("craft", "").casefold()
    if craft and craft not in {"no", "none"}:
        return "workshop", "business_point", "craft_business"
    landuse = tags.get("landuse", "").casefold()
    if is_area and landuse in {"education", "institutional"}:
        return "campus", "campus_site", "broad_institutional_area"
    return None
