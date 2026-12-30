"""Scenery envelopes and close architectural detail for club buildings."""

from dataclasses import dataclass
from math import atan2, ceil
from types import SimpleNamespace

import numpy as np
import shapely as sh

from .. import fabric, members
from ..model import (CASEMENT, CLOSE, DOOR, FAR, LOCAL, PANES,
                     RENDER, ROOF, SHIPLAP, SOLID, TAR, TREE, ZINC,
                     between, frame, lens, polygons, tone, tri, z)
from .roofs import fit


SWATCH = {
    "white": (210, 212, 205), "grey": (141, 144, 140), "gray": (141, 144, 140),
    "beige": (194, 181, 154), "cream": (206, 198, 173), "green": (105, 119, 100),
    "dark_green": (78, 93, 77), "red": (150, 87, 75), "brown": (122, 105, 90),
    "blue": (96, 121, 136), "silver": (171, 175, 174), "black": (79, 80, 78),
}
METAL_WALLS = ((154, 158, 151), (167, 169, 162), (124, 135, 122), (151, 155, 150),
               (132, 143, 146), (159, 151, 136), (120, 128, 117))
METAL_ROOFS = ((120, 127, 127), (138, 143, 141), (114, 120, 111), (152, 155, 149),
               (104, 107, 106), (130, 133, 125), (111, 123, 123))
LEAD = (99, 105, 108)
STEEL = (145, 151, 147)
GLASS = (114, 134, 137)


def colour(value, usual):
    if isinstance(value, str) and value.startswith("#") and len(value) == 7:
        try:
            return tuple(int(value[j:j + 2], 16) for j in (1, 3, 5))
        except ValueError:
            return usual
    return SWATCH.get(value, usual)


@dataclass(frozen=True)
class Palette:
    wall: tuple
    roof: tuple
    wall_mat: int
    roof_mat: int
    joinery: tuple

    @staticmethod
    def for_building(feature, profile):
        role = feature["site_role"]
        tags = feature["tags"]
        data = SimpleNamespace(uid=feature["uid"], easting=feature["easting"], northing=feature["northing"],
                               kind=role, tags=tags)
        hangar = role in ("hangar", "candidate_hangar")
        wall, roof, mat, lid = fabric.colours(data)
        seed = fabric.hashkey(data)
        material = tags.get("building:material")
        roof_material = tags.get("roof:material")
        joinery = (189, 188, 175)
        if hangar:
            if roof_material not in ("tile", "tiles", "roof_tiles", "terracotta", "slate", "copper", "lead"):
                roof = METAL_ROOFS[(seed >> 4) % len(METAL_ROOFS)]
                lid = ZINC
            if material in ("wood", "timber"):
                mat, wall = SHIPLAP, (141, 125, 103)
            elif material not in ("brick", "stone", "concrete"):
                wall = METAL_WALLS[seed % len(METAL_WALLS)]
                mat = ZINC
            joinery = tone(wall, .76)
        elif material in ("wood", "timber"):
            mat, wall = SHIPLAP, (145, 128, 105)
        elif material in ("metal", "steel"):
            mat, wall = ZINC, (159, 163, 157)
        if profile.form == "flat":
            roof, lid = ((133, 137, 132), ZINC) if hangar else (LEAD, TAR)
        roof_col = tags.get("roof:colour") or tags.get("roof:color")
        wall_col = tags.get("building:colour") or tags.get("colour") or tags.get("building:color")
        return Palette(colour(wall_col, wall), colour(roof_col, roof), mat, lid, joinery)


def rim(poly, step=5.):
    for ring in (poly.exterior, *poly.interiors):
        for p, q in zip(ring.coords, list(ring.coords)[1:]):
            n = max(1, ceil(lens(p, q) / step))
            for j in range(n):
                yield between(p, q, j / n)


def anchors(ground, poly):
    points = list(rim(poly))
    # Infill at mesh vertices catches an interior hump under a broad hangar.
    a, b, c, d = poly.bounds
    step = 5. if (c - a) * (d - b) < 25000. else 10.
    x, y = np.meshgrid(np.arange(a, c, step), np.arange(b, d, step))
    test = sh.contains_xy(poly, x, y)
    points.extend(zip(x[test], y[test], strict=True))
    heights = [ground.mesh(*p) for p in points]
    centre = poly.representative_point()
    _, source = ground.labelled(centre.x, centre.y)
    centre_level = ground.mesh(centre.x, centre.y)
    return min(heights), centre_level, max(heights), source


def wall_segments(ring, cuts, axis):
    ring = list(ring.coords)
    for p, q in zip(ring, ring[1:]):
        _, v = axis.project(*p)
        _, w = axis.project(*q)
        splits = {0., 1.}
        for v0 in cuts:
            if (v - v0) * (w - v0) < 0.:
                splits.add((v0 - v) / (w - v))
        n = max(1, ceil(lens(p, q) / 65.))
        splits.update(i / n for i in range(1, n))
        points = [between(p, q, s) for s in sorted(splits)]
        for a, b in zip(points, points[1:]):
            if lens(a, b) > .06:
                yield a, b


def add_wall(model, p, q, bottom, profile, palette, lod):
    h = profile.z(p), profile.z(q)
    uv_scale = 2.7 if palette.wall_mat == ZINC else 4.2
    model.wall(p, q, bottom, h, palette.wall, palette.wall_mat, lod, scale=uv_scale)
    if lens(p, q) > .8:
        local, length = frame(p, q)
        model.wall(local(0., -.065), local(length, -.065),
                   (h[0] - .16, h[1] - .16), (h[0] + .035, h[1] + .035),
                   tone(palette.roof, .82), ZINC, CLOSE, scale=3.1, ao=False)


def add_roof(model, poly, profile, palette, lod):
    axes = profile.axes
    for zone in profile.areas(poly):
        for panel in polygons(zone):
            if panel.area < .025:
                continue
            for face in tri(panel):
                local = [axes.project(*p) for p in face]
                model.face([z(p, profile.z(p)) for p in face], palette.roof, palette.roof_mat, lod,
                           uv=[(u / 6., -v / 4.6) for u, v in local])
    if profile.form in ("gable", "hip") and profile.rise > .22:
        cut = sh.LineString([axes.point(-axes.length * .63, profile.station),
                             axes.point(axes.length * .63, profile.station)])
        for part in sh.get_parts(poly.intersection(cut)):
            if part.geom_type != "LineString" or part.length < 3.:
                continue
            a, b = part.coords[0], part.coords[-1]
            extra = .1
            if profile.form == "hip":
                extra = axes.length * profile.hip_fraction
            if part.length <= 2. * extra + .15:
                continue
            a, b = between(a, b, extra / part.length), between(b, a, extra / part.length)
            members.beam(model, z(a, profile.top + .055), z(b, profile.top + .055), .19,
                         tone(palette.roof, 1.14), d=.10, lod=CLOSE, tile=ZINC)


def masks(model, poly, profile, bottom, guard):
    axes = profile.axes
    masks = 0
    # Short transverse slabs resolve irregular footprint edges and holes.
    subdivisions = min(24, max(1, ceil(axes.width / 4.5)))
    width = axes.width / subdivisions
    rect = poly.area >= axes.length * axes.width * .955 and not len(poly.interiors)
    if rect:
        model.mask(axes.x, axes.y, axes.angle, axes.length + .45, axes.width + .45,
                   bottom, profile.top + 1.2, ROOF | TREE)
        masks += 1
    for j in range(subdivisions):
        s = (j + .5) * width - axes.width * .5
        trace = sh.LineString((axes.point(-axes.length, s), axes.point(axes.length, s)))
        for part in sh.get_parts(poly.intersection(trace)):
            if part.geom_type != "LineString" or part.length < .45:
                continue
            ends = part.coords[0], part.coords[-1]
            mid = part.interpolate(.5, normalized=True)
            angle = atan2(ends[1][1] - ends[0][1], ends[1][0] - ends[0][0])
            if not rect:
                model.mask(mid.x, mid.y, angle, part.length + .35, width + .32, bottom,
                           profile.top + .8, ROOF | TREE)
                masks += 1
            rect_foot = sh.Polygon(fabric.quad((mid.x, mid.y), angle, part.length, width))
            height = min(profile.z(p) for p in rect_foot.exterior.coords)
            intersection = poly.intersection(rect_foot).area / rect_foot.area
            if height > bottom + 1.8 and intersection >= .82 and not rect_foot.intersects(guard):
                model.mask(mid.x, mid.y, angle, part.length, width, bottom, height, SOLID)
                masks += 1
    return masks


def wall_centre_floor(ground, p, length, margins=5):
    samples = [ground.mesh(*p(length * (i + .5) / margins, -.14)) for i in range(margins)]
    return max(samples)


def feature_facade_score(plan, p, q, other):
    w, length = frame(p, q)
    probe = sh.Point(*w(.5 * length, -7.))
    inner = sh.Point(*w(.5 * length, -1.2))
    if other.intersects(inner):
        return -1000.
    if plan.aprons:
        paved = min(r["geometry"].distance(probe) for r in plan.aprons)
    else:
        paved = min(plan.movement.distance(probe), 90.) + 10. if not plan.movement.is_empty else 105.
    # If a runway/flying area is the only orientation cue, use the field
    # side. This predicts a facing, not the surveyed position of a door.
    if paved > 28.:
        if not plan.runway.is_empty:
            paved = min(paved, .35 * plan.runway.distance(probe) + 24.)
        elif plan.exterior.geom_type != "GeometryCollection":
            paved = min(paved, max(25., 83. - plan.exterior.distance(probe)))
    return 54. - paved + 7. * np.log1p(length)


def long_edges(poly):
    fast = poly.simplify(.36, preserve_topology=True)
    nodes = list(fast.exterior.coords)
    return [(a, b) for a, b in zip(nodes, nodes[1:]) if lens(a, b) >= 3.8]


def wall_panel(model, p, left, right, lower, upper, rgb, mat, depth=.095):
    if upper > lower + .07 and right > left + .06:
        model.pane(p(left, -depth), p(right, -depth), lower, upper, rgb, mat, CLOSE)


def detail_hangar(model, plan, ground, poly, profile, palette, feature, subgraph):
    role = feature["site_role"]
    if plan.profile == "shared" and role == "candidate_hangar":
        return "none"
    other = plan.built.difference(poly.buffer(1.6))
    possible = []
    for a, b in long_edges(poly):
        length = lens(a, b)
        m = sh.Point(*between(a, b, .5))
        if length <= 6.5 or (subgraph is not None and not subgraph.boundary.dwithin(m, .2)):
            continue
        score = feature_facade_score(plan, a, b, other)
        if feature["uid"] == "w348329362":
            # Doors in the short end of each documented curved shelter.
            if abs(profile.axes.project(*a)[0] - profile.axes.project(*b)[0]) > .24 * length:
                continue
        if feature["uid"] == "w248877903" and length > .67 * profile.axes.length:
            # The clubhouse takes a portion of the mapped combined long
            # building. Park the large opening at one short hangar end.
            score -= 22.
        possible.append((score, a, b))
    if not possible:
        return "none"
    rating, a, b = max(possible, key=lambda item: item[0])
    if rating < 8.:
        return "none, uncertain frontage"
    p, length = frame(a, b)
    floor = wall_centre_floor(ground, p, length)
    linear = feature["uid"] in ("w348329359", "w348329361") or (
        profile.axes.length > 63. and profile.axes.width < 16. and length > 35.)
    bays = min(13, max(1, round((length - 2.4) / (8.0 if linear else 18.))))
    door_width = min((length - (.35 if linear else 1.2)) / bays * .9, 9.2 if linear else 19.7)
    pitch = (length - 1.4) / bays
    base = tone(palette.wall, .67 if linear else .73)
    facelight = tone(palette.wall, 1.08)
    for j in range(bays):
        d = .7 + (j + .5) * pitch
        bottom = min(floor, wall_centre_floor(ground, lambda s, u: p(s + d - .5 * door_width, u), door_width)) + .07
        crown = min(profile.z(p(d - .5 * door_width, 0.)), profile.z(p(d + .5 * door_width, 0.)))
        top = min(crown - .24, bottom + (3.15 if linear else 5.55))
        if top < bottom + 1.25:
            continue
        wall_panel(model, p, d - .5 * door_width, d + .5 * door_width, bottom, top, base, DOOR)
        for off in (-.5, 0., .5):
            s = d + off * door_width
            wall_panel(model, p, s - .033, s + .033, bottom, top, STEEL, RENDER, .145)
        for h in (bottom + .18, top - .08):
            wall_panel(model, p, d - .52 * door_width, d + .52 * door_width, h, h + .095,
                       tone(base, .81), RENDER, .15)
        if not linear and top - bottom > 2.55 and door_width > 8.:
            for s in (-.32, -.22, .22, .32):
                x = d + s * door_width
                wall_panel(model, p, x - .34, x + .34, top - .68, top - .42, GLASS, PANES, .16)
    if length > 12.:
        wall_panel(model, p, .38, 1.32, floor + .04, min(floor + 2.05, profile.z(p(.8, 0.)) - .24),
                   facelight, DOOR, .100)
    return "mapped apron frontage with inferred doors" if plan.aprons else "inferred field-facing doors"


def detail_club(model, plan, ground, poly, profile, palette, feature, subgraph, combined=False):
    levels = 0
    other = plan.built.difference(poly.buffer(1.8))
    candidates = [(feature_facade_score(plan, a, b, other), a, b) for a, b in long_edges(poly)]
    if not candidates:
        return "none"
    chosen = sorted(candidates, key=lambda item: -item[0])[:4]
    for wall_index, (score, a, b) in enumerate(chosen):
        if score < 8.:
            continue
        middle = between(a, b, .5)
        if combined and lens(a, b) < 16.:
            continue
        if subgraph is not None and not subgraph.boundary.dwithin(sh.Point(middle), .22):
            continue
        p, length = frame(a, b)
        base = wall_centre_floor(ground, p, length)
        top = min(profile.z(a), profile.z(b), profile.z(middle))
        height = top - base
        if height < 2.18:
            continue
        bands = min(3, max(1, int((height + .25) / 2.72)))
        band_h = height / bands
        n = min(14, max(1, round(length / 3.1)))
        step = length / n
        width = min(step * .66, 2.28)
        levels = max(levels, bands)
        for i in range(bands):
            for j in range(n):
                if combined and j >= min(4, ceil(n * .38)):
                    continue
                x = (j + .5) * step
                bottom = base + i * band_h + min(.85, band_h * .32)
                upper = min(bottom + 1.32, base + (i + .8) * band_h)
                appearance = GLASS
                if feature["site_role"] == "control_tower":
                    width = min(step * .85, 3.2)
                    bottom = max(bottom, top - 1.48)
                    appearance = (100, 123, 126)
                if i == 0 and j == 0 and wall_index == 0 and length > 6.:
                    wall_panel(model, p, x - .48, x + .48, base + .06, min(top - .18, base + 2.14), palette.joinery, DOOR)
                    continue
                wall_panel(model, p, x - .5 * width, x + .5 * width, bottom, upper, appearance, CASEMENT)
                wall_panel(model, p, x - .55 * width, x + .55 * width, bottom - .07, bottom + .025,
                           palette.joinery, RENDER, .158)
    return f"inferred fenestration, {levels} visible levels"


def envelope(model, geometry, ground, profile, palette, plan, feature, *, adorn=True, subgraph=None):
    poly = sh.orient_polygons(geometry)
    low, normal, high, ground_source = anchors(ground, poly)
    bottom = low - .43
    origin = normal
    if profile.reference_odn is not None:
        # Absolute elevations are valuable on sloping airfield edges.
        # Allow a local offset for an older terrain pack until its refresh.
        allowance = .62 if ground_source == "preliminary_5m_or_terrain50" else 1.1
        origin = min(normal + allowance, max(normal - allowance, profile.reference_odn))
    minimum = .99 if profile.reference_odn is not None else 1.46
    if feature["site_role"] in ("control_tower", "clubhouse", "terminal"):
        minimum += .26
    gaps = [(origin + profile.z(p)) - ground.mesh(*p) for p in rim(poly, step=3.)]
    gap = min(min(gaps), origin + profile.eave + .75 * profile.rise - high)
    lift = max(0., minimum - gap)
    actual = profile.moved(origin + lift)
    lod = FAR if poly.area > 75. or feature["site_role"] in ("clubhouse", "control_tower") else LOCAL
    for ring in (poly.exterior, *poly.interiors):
        for a, b in wall_segments(ring, actual.roof_bands(), actual.axes):
            add_wall(model, a, b, bottom, actual, palette, lod)
    add_roof(model, poly, actual, palette, lod)
    cmasks = masks(model, poly, actual, bottom, plan.safety)
    facade = "specific documentary geometry"
    if adorn:
        if feature["site_role"] in ("hangar", "candidate_hangar"):
            facade = detail_hangar(model, plan, ground, poly, actual, palette, feature, subgraph)
        else:
            facade = detail_club(model, plan, ground, poly, actual, palette, feature, subgraph)
    return {"form": actual.form, "height_eave_m": round(actual.eave - normal, 2),
            "height_top_m": round(actual.top - normal, 2), "z_floor_odn": round(normal, 2),
            "z_eave_odn": round(actual.eave, 2), "z_top_odn": round(actual.top, 2),
            "base_odn": round(bottom, 2), "floor_range_m": round(high - low, 2),
            "ground_source": ground_source, "foundation_lift_m": round(lift, 2),
            "survey_reference_odn": profile.reference_odn, "minimum_eave_clearance_m": round(gap + lift, 2),
            "roof_source": profile.source, "roof_fit_mae_m": round(profile.fit_mae_m, 2) if profile.fit_mae_m is not None else None,
            "roof_fit_samples": profile.retained_samples, "facade": facade, "masks": cmasks}


def dunstable(model, ground, plan, feature, poly, survey, grid):
    from .dunstable import build
    return build(model, ground, plan, feature, poly, survey, grid, envelope, Palette)


def emit(model, ground, plan, feature, survey, grid):
    shape = feature["geometry"]
    output = []
    for poly in polygons(shape):
        if poly.area < 15.:
            continue
        poly = sh.orient_polygons(poly.simplify(.075, preserve_topology=True))
        if feature["uid"] == "w316209559":
            output.extend(dunstable(model, ground, plan, feature, poly, survey, grid))
            continue
        if feature["uid"] in ("w348329362", "w348329364"):
            from . import portmoak
            build = portmoak.blister if feature["uid"] == "w348329362" else portmoak.clubhouse
            output.extend(build(model, ground, plan, feature, poly, survey, grid, envelope, Palette))
            continue
        profile = fit(poly, feature["site_role"], feature["tags"], survey, grid)
        palette = Palette.for_building(feature, profile)
        if feature["uid"] == "w248877903":
            note = envelope(model, poly, ground, profile, palette, plan, feature, adorn=False)
            built_profile = profile.moved(note["z_eave_odn"] - profile.eave)
            hangar_detail = detail_hangar(model, plan, ground, poly, built_profile, palette, feature, poly)
            club_detail = detail_club(model, plan, ground, poly, built_profile, palette, feature,
                                      poly, combined=True)
            note["facade"] = {"hangar": hangar_detail, "club_rooms": club_detail}
            note["section"] = "combined hangar and clubrooms, doors inferred"
            output.append(note)
        else:
            output.append(envelope(model, poly, ground, profile, palette, plan, feature))
    return output
