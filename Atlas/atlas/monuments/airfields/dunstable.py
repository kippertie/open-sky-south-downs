"""London Gliding Club's listed 1936 clubhouse and hangar."""

from math import cos, sin, tau

import numpy as np
import shapely as sh

from .. import members
from ..model import (BRICK, CLOSE, DOOR, PANES, RENDER, TAR, ZINC, between, frame, lens, polygons, tone, z)
from .roofs import Axes, Profile, fit, samples


CONCRETE = (209, 207, 191)
BRICK_RED = (151, 97, 76)
GLAZING = (108, 129, 134)
IRON = (113, 120, 115)
COVER = (124, 128, 124)
RECORD = "https://historicengland.org.uk/listing/the-list/list-entry/1236160"


def zone_top(grid, zone, default, bound):
    xyz = samples(grid, zone)
    if xyz is None:
        return default
    return float(np.clip(np.quantile(xyz[2], .76), *bound))


def show_clock(model, wall, along, level):
    if level < 3.:
        return
    r = .29
    centre = z(wall(along, -.143), level)
    circle = [z(wall(along + r * cos(tau * j / 12), -.143), level + r * sin(tau * j / 12)) for j in range(12)]
    model.face(circle, (214, 212, 199), RENDER, CLOSE)
    for turn, extent in ((.33, .225), (.04, .152)):
        end = z(wall(along + extent * sin(tau * turn), -.178), level + extent * cos(tau * turn))
        members.beam(model, (centre[0], centre[1], centre[2]), end, .04, (66, 69, 65), d=.036, lod=CLOSE)


def finish_facade(model, ground, poly, basis, levels, terrace):
    outline = list(poly.exterior.coords)
    for a, b in zip(outline, outline[1:]):
        w, length = frame(a, b)
        if length < .28:
            continue
        mid = w(length * .5)
        u, v = basis.project(*mid)
        # Explicit apron-facing projection of the two-storey front block.
        # The side walls stay corrugated or masonry, following their role.
        east_face = basis.project(*w(length * .5, -.3))[0] >= u + .06
        north_south_face = abs(basis.project(*w(length * .5, -.3))[1] - v) >= .1
        if u < 12.1 or not (east_face or (u > 15. and north_south_face)):
            continue
        lower = max(ground.mesh(*a), ground.mesh(*b), ground.mesh(*mid))
        p = sh.Point(mid)
        rows = [(poly.distance(p), top, label) for poly, top, label in levels if poly.dwithin(p, .03)]
        if not rows:
            continue
        _, high, label = max(rows, key=lambda item: item[1])
        stop = high - .53
        start = lower + (1.22 if label == "terrace" else 3.44)
        usable = (stop - start) >= .41
        if label == "front" and east_face and v < 9.6 and v > -9.8 and length > 9.:
            step = min(length, 18.3)
            l, r = (length - step) * .5, (length + step) * .5
            model.pane(w(l, -.095), w(r, -.095), lower + .07, min(lower + 3.24, high - .95),
                       (109, 114, 113), DOOR, CLOSE)
            for i in range(1, 4):
                x = l + step * i / 4.
                model.wall(w(x - .046, -.16), w(x + .046, -.16), lower + .07, lower + 3.02,
                           IRON, ZINC, CLOSE, ao=False)
            show_clock(model, w, min(length - .5, l + .78), min(high - .37, lower + 3.43))
        if usable and length > .43:
            model.pane(w(.08, -.115), w(length - .08, -.115), start, stop, GLAZING, PANES, CLOSE)
            bars = min(24, max(1, round(length / 1.14)))
            for i in range(1, bars):
                x = length * i / bars
                model.wall(w(x - .026, -.148), w(x + .026, -.148), start - .04, stop + .04,
                           (186, 190, 176), RENDER, CLOSE, ao=False)
            model.wall(w(0., -.15), w(length, -.15), start - .11, start + .025,
                       tone(CONCRETE, .93), RENDER, CLOSE, ao=False)
        if label == "front":
            brick_high = min(lower + 2.88, start - .14)
            model.wall(w(0., -.036), w(length, -.036), lower - .23, brick_high, BRICK_RED, BRICK,
                       CLOSE, ao=False)
    for poly, top in terrace:
        edge = poly.boundary.intersection(sh.LineString(poly.exterior.coords))
        for line in sh.get_parts(edge):
            if line.geom_type != "LineString":
                continue
            for a, b in zip(line.coords, list(line.coords)[1:]):
                if lens(a, b) < .6:
                    continue
                p, length = frame(a, b)
                # Roof parapet on the outer curved terrace only.
                if basis.project(*p(length * .5))[0] < 18.7:
                    continue
                for above in (.36, .69):
                    members.beam(model, z(p(0., .08), top + above), z(p(length, .08), top + above),
                                 .078, IRON, d=.08, lod=CLOSE, tile=ZINC)
                for j in range(max(1, round(length / 2.1))):
                    post = p(length * (j + .25) / max(1, round(length / 2.1)), .08)
                    members.beam(model, z(post, top -.08), z(post, top + .72), .10, IRON, d=.1, lod=CLOSE)


def build(model, ground, plan, feature, outline, survey, grid, envelope, Palette):
    # The mapped angle of the long back wall is about 25 degrees clockwise
    # from grid east. Cross-check the frontage step against the zonal 1 m
    # roof points and preserve the rounded east projection in the outline.
    c = outline.centroid
    view = Axes(c.x, c.y, -.416, 57., 48.)
    terrace = outline.intersection(view.polygon(18.25, 8.15, 40., 26.))
    front = outline.intersection(view.polygon(11.65, -18., 36., 23.)).difference(terrace)
    stair = outline.intersection(view.polygon(-22., -32., 11.65, -13.7))
    hangar = outline.difference(sh.union_all([terrace, front, stair]))
    sections = (
        ("hangar", hangar, 5.75, (4.5, 6.2), (157, 158, 150), COVER, ZINC, ZINC),
        ("front", front, 5.75, (4.7, 6.1), CONCRETE, (114, 117, 114), RENDER, TAR),
        ("stairs", stair, 4.30, (3.1, 5.55), BRICK_RED, (106, 110, 108), BRICK, TAR),
        ("terrace", terrace, 3.27, (2.7, 3.9), CONCRETE, (119, 123, 118), RENDER, TAR),
    )
    levels = []
    terrace_edges = []
    audit = []
    for label, zone, default, bound, wall, roof, wall_mat, roof_mat in sections:
        for part in polygons(sh.orient_polygons(zone)):
            if part.area < 2.:
                continue
            high = zone_top(grid, part, default, bound)
            axes = Axes.from_polygon(part)
            profile = Profile(axes, "flat", high, 0., 0., "documentary stepped roof with zonal LiDAR height")
            if label == "hangar":
                roof_fit = fit(part, "hangar", {"building:material": "metal"}, survey, grid)
                if roof_fit.form in ("barrel", "gable", "shed") and .32 < roof_fit.rise < 2.6:
                    profile = roof_fit
                    profile = Profile(profile.axes, profile.form, high - profile.rise, profile.rise,
                                      profile.station, "documentary corrugated hangar, fitted roof panels",
                                      profile.fit_mae_m, retained_samples=profile.retained_samples)
            palette = Palette(wall, roof, wall_mat, roof_mat, CONCRETE)
            report = envelope(model, part, ground, profile, palette, plan, feature, adorn=False, subgraph=outline)
            report.update({"section": label, "reference": RECORD})
            audit.append(report)
            levels.append((part, report["z_top_odn"], label))
            if label == "terrace":
                terrace_edges.append((part, report["z_top_odn"]))
    finish_facade(model, ground, outline, view, levels, terrace_edges)
    return audit
