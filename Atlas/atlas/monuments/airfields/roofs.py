"""Fit simple, continuous roof surfaces to club footprints and survey grids."""

from dataclasses import dataclass, replace
from math import cos, sin, radians
import re

import numpy as np
import shapely as sh

from ..model import footprint


METRES = re.compile(r"^\s*([+-]?[\d.]+)\s*(m|ft|'|feet)?\s*(?:([\d.]+)\s*\")?\s*$")
SHAPES = {"gable": "gable", "gabled": "gable", "hipped": "hip", "half-hipped": "hip",
          "skillion": "shed", "flat": "flat", "round": "barrel", "barrel": "barrel",
          "pyramidal": "hip", "gambrel": "gable", "saltbox": "gable"}


def metres(value):
    if value is None:
        return None
    match = METRES.match(str(value))
    if not match:
        return None
    try:
        number = float(match[1])
        if match[2] in ("ft", "'", "feet") or match[3]:
            number = number * .3048 + float(match[3] or 0.) * .0254
    except ValueError:
        return None
    return number if np.isfinite(number) and 0. < number < 65. else None


@dataclass(frozen=True)
class Axes:
    x: float
    y: float
    angle: float
    length: float
    width: float

    def point(self, u, v):
        ca, sa = cos(self.angle), sin(self.angle)
        return self.x + u * ca - v * sa, self.y + u * sa + v * ca

    def project(self, x, y):
        ca, sa = cos(self.angle), sin(self.angle)
        return (x - self.x) * ca + (y - self.y) * sa, (y - self.y) * ca - (x - self.x) * sa

    def polygon(self, left, bottom, right, top):
        return sh.Polygon([self.point(x, y) for x, y in (
            (left, bottom), (right, bottom), (right, top), (left, top))])

    def turned(self):
        return replace(self, angle=self.angle + np.pi * .5, length=self.width, width=self.length)

    @staticmethod
    def from_polygon(polygon):
        return Axes(*footprint(polygon))


@dataclass(frozen=True)
class Profile:
    axes: Axes
    form: str
    eave: float
    rise: float
    station: float
    source: str
    fit_mae_m: float | None = None
    hip_fraction: float = .23
    retained_samples: int = 0
    reference_odn: float | None = None

    @property
    def top(self):
        return self.eave + self.rise

    def weight(self, u, v):
        length, width = self.axes.length, self.axes.width
        if self.form == "flat":
            return np.zeros_like(u)
        if self.form == "shed":
            return np.clip(.5 + v / width, 0., 1.)
        t = np.where(v < self.station, (self.station - v) / max(.1, width * .5 + self.station),
                     (v - self.station) / max(.1, width * .5 - self.station))
        t = np.clip(t, 0., 1.)
        if self.form == "barrel":
            return np.sqrt(np.maximum(0., 1. - t * t))
        if self.form == "hip":
            along = np.clip((.5 - np.abs(u) / length) / self.hip_fraction, 0., 1.)
            return np.minimum(1. - t, along)
        return 1. - t

    def z(self, point):
        u, v = self.axes.project(*point[:2])
        return self.eave + self.rise * float(self.weight(u, v))

    def moved(self, baseline):
        return replace(self, eave=self.eave + baseline)

    def roof_bands(self):
        width = self.axes.width
        if self.form in ("flat", "shed"):
            return [-width, width]
        if self.form == "barrel":
            return [-width, -.5 * width, -.441 * width, -.315 * width, self.station,
                    .315 * width, .441 * width, .5 * width, width]
        return [-width, self.station, width]

    def areas(self, polygon):
        a = self.axes
        if self.form == "hip":
            # The four triangular/hip faces meet on the ridge line.
            l, w, c = a.length * .5, a.width * .5, self.station
            h = l - a.length * self.hip_fraction
            for points in (((-l, -w), (l, -w), (h, c), (-h, c)),
                           ((l, -w), (l, w), (h, c)),
                           ((l, w), (-l, w), (-h, c), (h, c)),
                           ((-l, w), (-l, -w), (-h, c))):
                area = sh.Polygon([a.point(u, v) for u, v in points])
                yield polygon.intersection(area.buffer(.000001))
        else:
            bands = self.roof_bands()
            for y, top in zip(bands, bands[1:]):
                slab = a.polygon(-a.length, y, a.length, top)
                yield polygon.intersection(slab)


def samples(grid, polygon, absolute=False):
    if grid is None:
        return None
    step = grid["cell_m"]
    row, col = np.where(np.isfinite(grid["height_m"]))
    x = grid["west"] + (col + .5) * step
    y = grid["north"] - (row + .5) * step
    z = grid["height_m"][row, col]
    inner = polygon.buffer(-min(step * .73, 2.3))
    if inner.is_empty:
        inner = polygon
    good = (z >= 1.45) & (z < 33.) & sh.contains_xy(inner, x, y)
    support = .50 if polygon.area >= 320. else .38
    if good.sum() < 16 or good.sum() < support * len(row):
        return None
    if absolute and "absolute_rel_m" in grid:
        absolute_z = grid["absolute_rel_m"][row, col]
        good &= np.isfinite(absolute_z)
        z = absolute_z
    if good.sum() < 16:
        return None
    return x[good], y[good], z[good].astype(float)


def default_heights(role, axes, tags):
    flat = tags.get("roof:shape") == "flat"
    if role == "control_tower":
        return "flat", 7.2, 0.
    if role in ("clubhouse", "candidate_clubhouse", "terminal"):
        levels = metres(tags.get("building:levels")) or 1.
        roof = 0. if flat else min(max(axes.width * .125, .55), 2.4)
        return ("flat" if flat else "gable"), 2.95 * min(levels, 4.), roof
    eaves = np.clip(2.6 + axes.width * .077, 3., 6.8)
    rise = 0. if flat else min(3.5, axes.width * .058 + .15)
    return ("flat" if flat else "gable"), float(eaves), rise


def roof_grade(profile, xyz, angles_sampled):
    x, y, z = xyz
    u, v = profile.axes.project(x, y)
    weight = profile.weight(u, v)
    if not np.any(weight):
        median = float(np.median(z))
        mae = float(np.mean(np.minimum(abs(z - median), 2.4)))
        return replace(profile, eave=median, rise=0., fit_mae_m=mae, retained_samples=len(z)), mae
    # Trim diffuse tree and ground returns after the first pass, retaining
    # eaves separately from noisy edges in a widened mapped footprint.
    t = np.column_stack((np.ones(len(z)), weight))
    y0 = z
    mask = np.ones(len(z), dtype=bool)
    for _ in range(3):
        eave, rise = np.linalg.lstsq(t[mask], y0[mask], rcond=None)[0]
        if rise < .17 or rise > min(9., .38 * profile.axes.width + .25):
            return None, float("inf")
        distance = abs(t @ (eave, rise) - y0)
        cut = max(.29, float(np.quantile(distance, .66)) * 1.55)
        mask = distance <= cut
    err = float(np.mean(np.minimum(distance, 2.4)))
    bias = .085
    if profile.form in ("hip", "barrel"):
        bias += .055
    if profile.station:
        bias += .045
    if angles_sampled and profile.axes.angle != angles_sampled[0]:
        bias += .04
    measured = replace(profile, eave=float(eave), rise=float(rise), fit_mae_m=err, retained_samples=int(mask.sum()))
    return measured, err + bias


def fit(polygon, role, tags, survey, grid):
    axes = Axes.from_polygon(polygon)
    fallback, eave, rise = default_heights(role, axes, tags)
    explicit = SHAPES.get(tags.get("roof:shape"))
    angle = None
    raw_direction = tags.get("roof:direction")
    if raw_direction and str(raw_direction).strip().rstrip("°").replace(".", "", 1).isdigit():
        angle = radians(180. - float(str(raw_direction).rstrip("°"))) % np.pi
        diff = abs(np.sin(angle - axes.angle))
        if diff > .95:
            axes = axes.turned()
    if tags.get("roof:orientation") == "across" and angle is None:
        axes = axes.turned()
    form = explicit or fallback
    mapped_height = metres(tags.get("height") or tags.get("building:height"))
    mapped_rise = metres(tags.get("roof:height"))
    if mapped_height and mapped_height < 2.35 and role != "control_tower":
        mapped_height = None
    reference = grid.get("reference_odn") if grid else None
    xyz = samples(grid, polygon, absolute=reference is not None)
    source = "inferred building form and height"
    if xyz is not None:
        possible = (form,) if explicit else ("flat", "gable", "barrel", "shed", "hip")
        turns = (axes,) if explicit or angle is not None or axes.width < 7. else (axes, axes.turned())
        fits = []
        for basis in turns:
            for shape in possible:
                ridge_offsets = (0.,)
                if shape in ("gable", "barrel"):
                    ridge_offsets = (0., -.11 * basis.width, .11 * basis.width)
                directions = (basis, replace(basis, angle=basis.angle + np.pi)) if shape == "shed" else (basis,)
                for direction in directions:
                    for station in ridge_offsets:
                        kind = "paired survey absolute roof grid" if reference is not None else "paired survey AGL roof grid"
                        profile = Profile(direction, shape, eave, rise, station, kind, reference_odn=reference)
                        fit, error = roof_grade(profile, xyz, (axes.angle, basis.angle))
                        if fit and (.75 if reference is not None else 1.75) <= fit.eave <= 25.:
                            fits.append((error, shape != form, fit))
        if fits:
            _, _, chosen = min(fits, key=lambda item: (item[0], item[1]))
            dense_p95 = float(np.quantile(xyz[2], .95))
            dense_p60 = float(np.quantile(xyz[2], .60))
            plausible = not (role in ("hangar", "candidate_hangar") and polygon.area >= 430. and
                             chosen.top < 2.85 and survey and survey["p90_m"] >= 3.4)
            if plausible and chosen.fit_mae_m <= 1.45 and dense_p60 - .5 <= chosen.top <= dense_p95 + 1.15:
                return chosen
    if survey and survey["covered_fraction"] >= .45 and survey["p90_m"] >= 2.3:
        observed = survey["supported_top_m"]
        cap = survey["p95_m"] + .15
        if not observed or observed > cap + .6:
            observed = survey["p90_m"]
        if 2.4 <= observed <= 32. and .30 <= survey["confidence"] and (
                survey["median_m"] >= 1.7 or mapped_height):
            source = "paired survey robust height quantile"
            mapped_height = observed
            if not explicit and survey["p90_m"] - survey["median_m"] < .38:
                form = "flat"
            if (not explicit and form != "flat" and survey["transect"] and
                    (survey["transect"]["derived_hint"] or "").startswith("even") and
                    survey["p90_m"] - survey["median_m"] < .7):
                form = "flat"
    if mapped_height and source.startswith("inferred"):
        source = "OSM tagged height"
    if form == "flat":
        rise = 0.
    elif mapped_rise:
        rise = min(mapped_rise, (mapped_height or eave + rise) * .48)
    if mapped_height:
        useful_eave = 2.64 if role in ("hangar", "candidate_hangar") and polygon.area >= 360. else 1.85
        eave = max(min(useful_eave, mapped_height), mapped_height - rise)
        rise = max(0., mapped_height - eave)
    return Profile(axes, form, eave, rise, 0., source)
