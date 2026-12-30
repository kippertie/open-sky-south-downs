"""Read mapped airfield ground surfaces and strip axes in British National Grid.

``read(west, south, east, north)`` returns polygon parts that intersect the
query (the returned polygons themselves are not clipped) plus mapped or
authored runway axes and widths. Unknown widths remain unknown rather than
being inflated into a guessed landing rectangle.
"""

from functools import lru_cache
import json
import math
import os
from pathlib import Path

import shapely as sh
from shapely.geometry import LineString

from ..clubs import club_catalogue as clubs
from .widths import WIDTHS


KEYS = ("airfield", "grass", "tarmac", "concrete", "apron", "taxiway",
        "gravel", "parking", "marks", "disputed")
HARD = frozenset(("asphalt", "grooved_asphalt", "tarmac", "bitumen"))
CONCRETE = frozenset(("concrete", "concrete:plates", "paving_stones", "sett"))
GRASS = frozenset(("grass", "meadow", "turf"))
GRAVEL = frozenset(("gravel", "fine_gravel", "pebblestone"))
FRAME = (502000., 108000.)


def _root():
    return Path(__file__).resolve().parents[2]


def _db_path():
    return Path(os.environ.get("XC_CACHE", _root() / "cache")) / "clubs" / "clubs.sqlite3"


def _legacy_path():
    original = os.environ.get("XC_ORIGINAL")
    if original:
        p = Path(original) / "XC" / "Airfields.tsv"
        if p.is_file():
            return p
    for p in (_root().parent.parent / "outputs" / "Open Sky Lasham XC Britain.app" /
              "Contents" / "Resources" / "XC" / "Airfields.tsv",
              _root().parent / "outputs" / "Open Sky Lasham XC Britain.app" /
              "Contents" / "Resources" / "XC" / "Airfields.tsv"):
        if p.is_file():
            return p
    return None


def _line_parts(g):
    if g is None or g.is_empty:
        return
    if g.geom_type == "LineString":
        yield g
    elif hasattr(g, "geoms"):
        for part in g.geoms:
            yield from _line_parts(part)


def _polygon_parts(g):
    if g is None or g.is_empty:
        return
    if g.geom_type == "Polygon":
        yield g
    elif hasattr(g, "geoms"):
        for part in g.geoms:
            yield from _polygon_parts(part)


def _legacy_marks():
    path = _legacy_path()
    if path is None:
        return ()
    result = []
    for line in path.read_text().splitlines():
        vals = line.split()
        if len(vals) != 7:
            continue
        kind, x, y, u, v, width, _ = map(float, vals)
        if kind == 0 or width <= 0:
            continue
        result.append((LineString(((x + FRAME[0], y + FRAME[1]),
                                   (u + FRAME[0], v + FRAME[1]))), width, int(kind)))
    return tuple(result)


def _old_width(axis, marks):
    a, b = axis.coords[0], axis.coords[-1]
    if axis.length < 1:
        return None, None
    angle = math.atan2(b[1] - a[1], b[0] - a[0])
    best = None
    for old, width, kind in marks:
        mid = axis.interpolate(.5, normalized=True)
        if old.distance(mid) > .5 * width + 8:
            continue
        oa, ob = old.coords[0], old.coords[-1]
        other_angle = math.atan2(ob[1] - oa[1], ob[0] - oa[0])
        if abs(math.cos(angle - other_angle)) < .965:
            continue
        common = axis.intersection(old.buffer(max(7., .55 * width), cap_style="square")).length
        if common >= .62 * min(axis.length, old.length):
            score = (common / min(axis.length, old.length), -axis.distance(old))
            if best is None or score > best[0]:
                best = score, width, kind
    return (best[1], f"installed Airfields.tsv width; kind {best[2]}") if best else (None, None)


def _material(f):
    return (f.get("surface") or "").strip().lower()


def _kind(surface):
    if surface in GRASS:
        return "grass"
    if surface in HARD or surface == "paved":
        return "tarmac"
    if surface in CONCRETE:
        return "concrete"
    if surface in GRAVEL:
        return "gravel"
    return None


def _inactive(state):
    return bool(state and ("disused" in state or "abandoned" in state))


@lru_cache(maxsize=1)
def _catalogue():
    """Build conservative mapped polygon and centreline records once."""
    result = {key: [] for key in KEYS}
    site_notes = []
    marks = _legacy_marks()
    with clubs.connect(_db_path()) as db:
        for loc in clubs.iter_bbox(db, (0, 0, 700000, 1300000)):
            features = list(clubs.features(db, loc["id"]))
            feature_by_uid = {f["uid"]: f for f in features}
            records = []
            # Axis surfaces stay as lines unless a real width or associated
            # mapped strip outline supplies the exact cross-section.
            for strip in clubs.strips(db, loc["id"]):
                if _inactive(strip["state"]):
                    continue
                axis = strip["geometry"]
                if axis is None or axis.is_empty or axis.length < 30:
                    continue
                surface = (strip["surface"] or "").lower()
                width = strip["width_m"]
                source = strip["width_source"]
                if not width:
                    width, source = _old_width(axis, marks)
                outline = strip["strip_geometry"]
                if strip["uid"] in WIDTHS:
                    width = float(WIDTHS[strip["uid"]]["width_m"])
                    source = "club or operator documentation"
                if not width and outline is not None and not outline.is_empty:
                    width = float(outline.area / axis.length)
                    source = "mapped runway outline area / centreline length"
                polygon = outline
                if polygon is None and width and width > 0:
                    polygon = axis.buffer(width * .5, cap_style="flat", join_style="mitre")
                # A narrow mown cue follows an explicitly grass centreline
                # only when its actual cross-section is unmapped. Keep the
                # unknown operational width separate in width_m; this 18 m
                # ribbon just gives renderers an evidence-labelled minimum
                # mowing footprint and cannot spill onto adjoining fields.
                mow_source = None
                if polygon is None and surface in GRASS:
                    polygon = axis.buffer(9., cap_style="flat", join_style="mitre")
                    mow_source = "provisional 18 m narrow mowing cue; runway width unmapped"
                row = {"site": loc["label"], "axis": axis, "uid": strip["uid"],
                       "surface": surface or None, "width_m": float(width) if width else None,
                       "width_source": source, "evidence": strip["evidence"],
                       "geometry": polygon, "mown_source": mow_source,
                       "kind": _kind(surface)}
                records.append(row)
                if polygon is not None and row["kind"]:
                    result[row["kind"]].extend(_polygon_parts(polygon))
                    result["airfield"].extend(_polygon_parts(polygon))

            # Material polygons are direct evidence. A mapped apron with no
            # surface remains in the general apron list, never silently
            # becomes tarmac/concrete.
            for f in features:
                role = f["site_role"]
                g = f["geometry"]
                if g is None or g.is_empty or _inactive(f["state"]):
                    continue
                if role == "apron" and loc["label"] == "London Gliding Club" and f["uid"] == "w316211877":
                    # The mapped 20,982 m² Dunstable apron is a known false
                    # broad hard patch in the current scenery proof. Keep it
                    # visible for review but never hand it to material layers.
                    result["disputed"].extend(_polygon_parts(g))
                elif role == "apron":
                    parts = list(_polygon_parts(g))
                    result["apron"].extend(parts)
                    material = _material(f)
                    kind = _kind(material)
                    if kind:
                        result[kind].extend(parts)
                        result["airfield"].extend(parts)
                elif role in ("vehicle_parking", "trailer_parking", "aeronautical_parking"):
                    material = _material(f)
                    kind = _kind(material)
                    if kind == "grass" or kind == "gravel" or kind == "tarmac" or kind == "concrete":
                        result["parking"].extend(_polygon_parts(g))
                        result[kind].extend(_polygon_parts(g))
                        result["airfield"].extend(_polygon_parts(g))
                elif role == "taxiway":
                    material = _material(f)
                    width = f.get("tagged_width_m")
                    if g.geom_type in ("Polygon", "MultiPolygon"):
                        parts = list(_polygon_parts(g))
                        result["taxiway"].extend(parts)
                        kind = _kind(material)
                        if kind:
                            result[kind].extend(parts)
                            result["airfield"].extend(parts)
                    elif width and 3 <= width <= 35:
                        corridor = g.buffer(width / 2, cap_style="flat", join_style="mitre")
                        kind = _kind(material)
                        result["taxiway"].extend(_polygon_parts(corridor))
                        if kind:
                            result[kind].extend(_polygon_parts(corridor))
                            result["airfield"].extend(_polygon_parts(corridor))
                elif role == "runway" and g.geom_type in ("Polygon", "MultiPolygon"):
                    material = _material(f)
                    kind = _kind(material)
                    if kind and g.area <= 1500000:
                        result[kind].extend(_polygon_parts(g))
                        result["airfield"].extend(_polygon_parts(g))
            site_notes.append({"site": loc["label"], "location_id": loc["id"],
                               "axes": records})
    # Preserve axes in a separate list; query code only spatially filters them.
    return result, site_notes


def read(west, south, east, north):
    """Return intersecting airfield ground polygons in EPSG:27700 metres.

    Polygon objects are complete source shapes; only selection is by query
    intersection. ``strips`` contains axis geometry and width evidence for
    every active, mapped runway, including strips whose width is unresolved.
    """
    if not (west < east and south < north):
        raise ValueError("Expected west < east and south < north")
    box = sh.box(west, south, east, north)
    surfaces, site_notes = _catalogue()
    out = {key: [p for p in shapes if p.intersects(box)] for key, shapes in surfaces.items()}
    out["strips"] = [row for site in site_notes for row in site["axes"] if row["axis"].intersects(box)]
    out["taxiway_axes"] = []
    with clubs.connect(_db_path()) as db:
        for loc in clubs.iter_bbox(db, (west, south, east, north)):
            for f in clubs.features(db, loc["id"]):
                if f["site_role"] == "taxiway" and not _inactive(f["state"]):
                    for axis in _line_parts(f["geometry"]):
                        if axis.intersects(box):
                            out["taxiway_axes"].append({"site": loc["label"], "axis": axis,
                                "uid": f["uid"], "surface": _material(f) or None,
                                "width_m": f["tagged_width_m"], "width_source": "OSM width tag" if f["tagged_width_m"] else None})
    return out


def audit():
    """Return compact provenance and coverage counts for QA."""
    surfaces, sites = _catalogue()
    strips = [x for site in sites for x in site["axes"]]
    return {"coordinate_system": "EPSG:27700; metres", "source": "local clubs.sqlite3 and XC/Airfields.tsv",
            "locations": len(sites), "strip_axes": len(strips),
            "strip_width_known": sum(x["width_m"] is not None for x in strips),
            "strip_width_unknown": sum(x["width_m"] is None for x in strips),
            "width_sources": {source: sum(x["width_source"] == source for x in strips)
                              for source in sorted({x["width_source"] for x in strips if x["width_source"]})},
            "provisional_grass_mow_cues": sum(x["mown_source"] is not None for x in strips),
            "unknown_width_axes": [{"site": x["site"], "uid": x["uid"],
                                    "surface": x["surface"], "length_m": round(x["axis"].length, 2),
                                    "evidence": x["evidence"]}
                                   for x in strips if x["width_m"] is None],
            "known_width_axes": [{"site": x["site"], "uid": x["uid"],
                                  "surface": x["surface"], "length_m": round(x["axis"].length, 2),
                                  "width_m": round(x["width_m"], 2),
                                  "width_source": x["width_source"]}
                                 for x in strips if x["width_m"] is not None],
            "disputed_aprons": [{"site": "London Gliding Club", "uid": "w316211877",
                                 "area_m2": 20982.0,
                                 "reason": "broad false hard rectangle in current proof; excluded from material keys"}],
            "polygons": {key: len(value) for key, value in surfaces.items()}}


__all__ = ["read", "audit"]
