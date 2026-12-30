"""The documented hangar group and the surveyed stepped clubhouse at Portmoak."""

from dataclasses import replace

import numpy as np
import shapely as sh

from ..model import RENDER, TAR, ZINC, polygons
from .roofs import Axes, fit, samples


REFERENCE = "https://pilots.scottishglidingcentre.co.uk/airfieldmanual/3._portmoak_airfield_and_facilities"
IDENTIFICATION = "https://pilots.scottishglidingcentre.co.uk/lib/exe/fetch.php/governance/hangar_slot_allocation_policy_dec_2020.pdf"


def supported_valley(geometry, axes, grid):
    xyz = samples(grid, geometry, absolute=True)
    if xyz is None:
        return None
    x, y, z = xyz
    u, v = axes.project(x, y)
    z = z[abs(u) < axes.length * .39]
    v = v[abs(u) < axes.length * .39]
    samples_by_band = []
    for d in np.linspace(-.44, .44, 21):
        mask = abs(v - axes.width * d) < axes.width * .031
        if mask.sum() >= 8:
            samples_by_band.append((d, float(np.median(z[mask]))))
    one = [h for d, h in samples_by_band if -.41 <= d <= -.17]
    two = [h for d, h in samples_by_band if .17 <= d <= .41]
    middle = [(h, d) for d, h in samples_by_band if abs(d) <= .115]
    if not one or not two or not middle:
        return None
    low, station = min(middle)
    if min(max(one), max(two)) - low < .76:
        return None
    return station * axes.width


def blister(model, ground, plan, feature, poly, survey, grid, envelope, Palette):
    basis = Axes.from_polygon(poly)
    seam = supported_valley(poly, basis, grid)
    palette = Palette((145, 150, 145), (132, 135, 130), ZINC, ZINC, (125, 133, 131))
    areas = [poly]
    if seam is not None:
        lo = poly.intersection(basis.polygon(-basis.length, -basis.width, basis.length, seam))
        hi = poly.intersection(basis.polygon(-basis.length, seam, basis.length, basis.width))
        areas = [lo, hi]
    results = []
    for area in areas:
        for part in polygons(area):
            profile = fit(part, "hangar", feature["tags"] | {"roof:shape": "round"}, survey, grid)
            if profile.fit_mae_m is None:
                # Keep the documented curved section and use the measured
                # crest. The small fall to the bearing roof edge is inferred.
                drop = min(1.94, max(.85, profile.axes.width * .116))
                profile = replace(profile, eave=max(2., profile.top - drop), rise=drop)
            note = envelope(model, part, ground, profile, palette, plan, feature, subgraph=poly)
            note["section"] = "blister bay" if seam is not None else "blister roof"
            note["reference"] = REFERENCE
            note["footprint_identification"] = IDENTIFICATION
            if seam is not None:
                note["paired_crest_evidence"] = "paired surface shows two crests and central longitudinal valley"
            results.append(note)
    return results


def clubhouse(model, ground, plan, feature, poly, survey, grid, envelope, Palette):
    axis = Axes.from_polygon(poly)
    a = poly.intersection(axis.polygon(-axis.length, .28, axis.length, axis.width))
    b = poly.difference(a)
    results = []
    for label, group in (("clubhouse long wing", a), ("clubhouse side wing", b)):
        for part in polygons(group):
            if part.area < 6.:
                continue
            profile = fit(part, "clubhouse", feature["tags"], survey, grid)
            if profile.top > 6.0:
                reduction = profile.top - 5.35
                profile = replace(profile, eave=max(2.4, profile.eave - reduction))
            palette = Palette((185, 183, 169), (113, 117, 114), RENDER,
                              TAR if profile.form == "flat" else ZINC, (188, 191, 180))
            note = envelope(model, part, ground, profile, palette, plan, feature, subgraph=poly)
            note.update({"section": label, "reference": REFERENCE, "height_evidence": "zonal fit within mapped footprint"})
            results.append(note)
    return results
