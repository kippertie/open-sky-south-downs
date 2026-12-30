"""Detect repeated, low trailer-shaped returns within cleared club compounds."""

from __future__ import annotations

from dataclasses import dataclass
from math import atan2, cos, degrees, pi, sin

import numpy as np
from rasterio.features import rasterize
import scipy.ndimage as ndi
import shapely as sh

from ..fabric import quad


CROSS = np.array((-2.25, -1.65, -.47, 0., .47, 1.65, 2.25))
AXIAL = np.linspace(-.45, .45, 11)
MIN_AREA = 5
HIGH = 2.58


@dataclass
class Body:
    x: float
    y: float
    angle: float
    length: float
    width: float
    height: float
    score: float
    ridge_median: float
    axial_support: float
    flank_clearance: float
    method: str
    source: dict
    uncertain_nose: bool = True
    plateau_check: tuple = ()
    observed_ground_odn: float | None = None
    observed_grade: tuple | None = None
    beyond_ends_clearance: float = 0.

    @property
    def whole_length(self):
        return self.length + 1.08

    def polygon(self, margin=0.):
        # The shell center matches the survey. The drawbar extends beyond
        # the narrower end, so include it after shifting the clearance box.
        u, v = .54 * cos(self.angle), .54 * sin(self.angle)
        return sh.Polygon(quad((self.x + u, self.y + v), self.angle,
                               self.whole_length + 2. * margin, self.width + 2. * margin))


@dataclass
class Scored:
    setup: np.ndarray
    response: np.ndarray
    height: np.ndarray
    line: np.ndarray
    border: np.ndarray
    end_check: np.ndarray
    nose_rear: np.ndarray
    side: np.ndarray


def survey_mask(patch, search):
    overlap = search.intersection(sh.box(*patch.bounds))
    if overlap.is_empty:
        return np.zeros(patch.canopy.shape, dtype=bool)
    return rasterize([(overlap, 1)], out_shape=patch.canopy.shape, transform=patch.transform,
                     dtype=np.uint8, all_touched=False).astype(bool)


def patch_sample(patch, xy, terrain=False):
    row, col = patch.cells(xy[..., 0], xy[..., 1])
    shape = row.shape
    source = patch.ground if terrain else patch.interpolated_cloud
    result = ndi.map_coordinates(source, np.vstack((row.ravel(), col.ravel())), order=1, mode="constant",
                                  cval=np.nan if terrain else -6., prefilter=False)
    return result.reshape(shape)


def sample_rectangle(patch, settings, forward, across):
    angle = settings[:, 2]
    along = np.stack((np.cos(angle), np.sin(angle)), axis=-1)
    orth = np.stack((-along[:, 1], along[:, 0]), axis=-1)
    dx = forward[..., None] * along[:, None, None, :]
    dy = across[..., None] * orth[:, None, None, :]
    p = settings[:, None, None, :2] + dx + dy
    return patch_sample(patch, p)


def grade(patch, setup):
    lengths = setup[:, 3]
    attrs = sample_rectangle(patch, setup, lengths[:, None, None] * AXIAL[None, :, None],
                             CROSS[None, None, :])
    near = attrs[:, :, 2:5]
    middle = attrs[:, :, 3]
    flanks = attrs[:, :, (0, 1, 5, 6)]
    in_height = (middle >= .53) & (middle <= 2.27)
    median = np.median(middle, axis=1)
    certainty = np.mean(in_height, axis=1)
    transverse = np.mean((near >= .53) & (near <= 2.3), axis=(1, 2))
    flank = np.mean((flanks >= -.65) & (flanks < .65), axis=(1, 2))
    other = np.mean((flanks >= -.65) & (flanks < .65), axis=1)
    # Abrupt ends distinguish trailers from narrow hedge banks and crop
    # ridges. Sample out to two metres beyond both ends of the shell.
    stations = lengths[:, None, None] * .5 + np.array((.55, 1.05, 1.55, 2.1))[None, :, None]
    end = sample_rectangle(patch, setup, np.concatenate((-stations, stations), axis=1),
                           np.array((-.42, 0., .42))[None, None, :])
    ends = np.mean((end < .75) & (end >= -.65), axis=(1, 2))
    clear_sides = np.mean(((end < .79) & (end >= -.65)).reshape(len(setup), 2, 4, 3), axis=(2, 3))
    crash = np.mean(attrs > HIGH, axis=(1, 2))
    no_data = np.mean(attrs < -2.1, axis=(1, 2))
    drift = np.quantile(middle, .80, axis=1) - np.quantile(middle, .20, axis=1)
    line = .68 * certainty + .32 * transverse
    nominal = np.clip(1. - abs(median - 1.31) / 1.1, 0., 1.)
    consistency = np.clip(1.35 - drift, 0., 1.)
    response = (.39 * line + .23 * flank + .165 * ends + .11 * nominal +
                .105 * consistency - .30 * crash - .30 * no_data)
    sane = ((certainty >= .71) & (transverse >= .61) & (flank >= .52) &
            (np.maximum(other[:, 1], other[:, 2]) > .44) &
            (ends >= .48) & (clear_sides.min(axis=1) >= .24) &
            (median >= .61) & (median <= 1.93) & (crash < .13) & (no_data <= .08))
    response = np.where(sane, response, -1.)
    return Scored(setup, response, median, line, flank, ends, end, near)


def width_from_grade(patch, setup):
    across = np.linspace(-1.75, 1.75, 15)
    extent = np.linspace(-.27, .27, 7)
    raw = sample_rectangle(patch, setup, setup[:, 3, None, None] * extent[None, :, None],
                           across[None, None, :])
    above = raw >= .57
    widths = np.sum(above, axis=2) * .25
    return np.median(widths, axis=1)


def azimuth(values):
    return atan2(values[1], values[0]) % pi


def isolated_components(patch, centres, tags):
    coherent = []
    sizes = np.bincount(tags.ravel())
    extents = ndi.find_objects(tags)
    for key, sl in enumerate(extents, 1):
        if sl is None or sizes[key] < MIN_AREA or sizes[key] > 44:
            continue
        r, c = sl
        if max(r.stop - r.start, c.stop - c.start) > 13:
            continue
        ij = np.column_stack(np.where(tags[sl] == key)) + (r.start, c.start)
        points = patch.sample_points(ij)
        values = patch.canopy[ij[:, 0], ij[:, 1]]
        if np.median(values) > 2.12 or np.quantile(values, .9) - np.quantile(values, .1) > 1.15:
            continue
        centre = points.mean(0)
        if not centres.covers(sh.Point(*centre)):
            continue
        d = points - centre
        eigenvalues, axes = np.linalg.eigh(d.T @ d)
        if eigenvalues[1] / max(eigenvalues[0], .31) < 6.:
            continue
        long = np.ptp(d @ axes[:, 1]) + patch.spacing * .82
        wide = np.ptp(d @ axes[:, 0]) + patch.spacing * .69
        if not 5.9 <= long <= 10.75 or not .67 <= wide <= 3.15:
            continue
        axis = azimuth(axes[:, 1])
        if long < 6.45:
            long = 6.45
        for drift in (-.095, .0, .095):
            for length in (long, min(10.1, long + .55), max(6.45, long - .54)):
                coherent.append((centre[0], centre[1], axis + drift, length, key, wide))
    return np.asarray(coherent).reshape(-1, 6)


def row_seeds(patch, mask, tags):
    sizes = np.bincount(tags.ravel())
    dense = np.flatnonzero((sizes >= 24) & (sizes <= 520))
    dense = dense[dense != 0]
    if not len(dense):
        return np.empty((0, 2))
    scope = np.isin(tags, dense) & mask
    low = np.isfinite(patch.canopy) & (patch.canopy >= .65) & (patch.canopy <= 1.98)
    high = ndi.maximum_filter((patch.canopy > 2.85).astype(np.uint8), size=3)
    scope &= (high == 0) & low
    ij = np.column_stack(np.where(scope))
    if len(ij) > 11500:
        ij = ij[::2]
    return patch.sample_points(ij)


def as_candidates(site, patch, score, ids, widths, proposal):
    preliminary = []
    for i in ids:
        r = score.response[i]
        if r < .675:
            continue
        u, v, bearing, length = score.setup[i, :4]
        observed_width = widths[i]
        if not 1. < observed_width < 2.89:
            continue
        width = float(np.clip(observed_width, 1.42, 2.10))
        # Use a directional label only if the measured far-end contrast is
        # substantial. Otherwise pick a stable orientation for the model.
        either_end = score.side[i]
        contrast = float(np.mean(either_end[:2, :]) - np.mean(either_end[-2:, :]))
        if contrast < -.24:
            bearing += pi
        elif abs(contrast) <= .24 and (int(u * 4.3) + int(v * 1.7)) % 2:
            bearing += pi
        center_sig = tuple(float(v) for v in either_end[:, 1])
        tangent = np.array((cos(bearing), sin(bearing)))
        normal = np.array((-tangent[1], tangent[0]))
        xy = np.array((u, v))
        offsets = (np.zeros(2), 3.1 * tangent, -3.1 * tangent, .84 * normal, -.84 * normal)
        terrain = patch_sample(patch, xy + np.asarray(offsets), terrain=True)
        ground = float(terrain[0]) if np.isfinite(terrain[0]) else None
        tilt = (float((terrain[1] - terrain[2]) / 6.2), float((terrain[3] - terrain[4]) / 1.68)) if np.isfinite(terrain).all() else None
        estimate = Body(float(u), float(v), float(bearing % (2 * pi)), float(length), width,
                        float(np.clip(score.height[i] + .12, 1.20, 2.08)), float(r), float(score.height[i]),
                        float(score.line[i]), float(score.border[i]), proposal, patch.describe(),
                        abs(contrast) <= .24, center_sig, ground, tilt, float(score.end_check[i]))
        if site.clear(estimate.polygon(.58)):
            preliminary.append(estimate)
    return preliminary


def strongest_scans(site, patch, seeds, bearings=18):
    if not len(seeds):
        return []
    angles = np.linspace(0, pi, bearings, endpoint=False)
    dims = np.array((6.55, 7.6, 8.65, 9.65))
    trials = np.array([(a, d) for a in angles for d in dims], dtype=np.float32)
    output = []
    for indices in np.array_split(np.arange(len(seeds)), max(1, int(np.ceil(len(seeds) / 144.)))):
        settings = np.concatenate((np.repeat(seeds[indices], len(trials), axis=0),
                                   np.tile(trials, (len(indices), 1))), axis=1)
        scored = grade(patch, settings)
        winner = np.argmax(scored.response.reshape(len(indices), -1), axis=1)
        selected = np.flatnonzero(np.max(scored.response.reshape(len(indices), -1), axis=1) >= .70)
        ids = selected * len(trials) + winner[selected]
        if len(ids):
            widths = np.full(len(settings), 0.)
            widths[ids] = width_from_grade(patch, settings[ids])
            output.extend(as_candidates(site, patch, scored, ids, widths, "matched narrow plateau"))
    return output


def isolate(site, patch):
    grass = survey_mask(patch, site.area)
    valid = np.isfinite(patch.canopy)
    coverage = np.count_nonzero(grass & valid) / max(1, np.count_nonzero(grass))
    if coverage < .12:
        return [], round(coverage, 3)
    h = patch.canopy
    low = (h >= .59) & (h <= 2.24)
    near_ground = (ndi.maximum_filter((h > 2.88).astype(np.uint8), size=3) == 0)
    # Filter before connecting components so raised railings and trees do
    # not bridge several low objects across the side of a storage plot.
    regions, _ = ndi.label(low & survey_mask(patch, site.area.buffer(1.)), structure=np.ones((3, 3)))
    isolation = isolated_components(patch, site.area, regions)
    proposals = []
    if len(isolation):
        evaluation = grade(patch, isolation[:, :4])
        k = np.flatnonzero(evaluation.response >= .67)
        if len(k):
            widths = np.zeros(len(isolation))
            widths[k] = width_from_grade(patch, isolation[k, :4])
            proposals = as_candidates(site, patch, evaluation, k, widths, "separate elongated elevation component")
    if np.any(grass & near_ground & low):
        seeds = row_seeds(patch, grass & near_ground, regions)
        proposals.extend(strongest_scans(site, patch, seeds))
    return deduplicate(proposals), round(coverage, 3)


def deduplicate(proposals):
    chosen = []
    shapes = []
    order = sorted(proposals, key=lambda v: (-v.score, v.method != "separate elongated elevation component",
                                             -v.length, v.x, v.y))
    for a in order:
        footprint = a.polygon(.33)
        if any(footprint.intersects(g) for g in shapes):
            continue
        chosen.append(a)
        shapes.append(footprint)
    return chosen


def angle_delta(a, b):
    return abs((a - b + .5 * pi) % pi - .5 * pi)


def relation(a, b):
    if degrees(angle_delta(a.angle, b.angle)) > 15.2 or abs(a.ridge_median - b.ridge_median) > .75:
        return None
    dx, dy = b.x - a.x, b.y - a.y
    along = abs(dx * cos(a.angle) + dy * sin(a.angle))
    across = abs(-dx * sin(a.angle) + dy * cos(a.angle))
    if 2.45 <= across <= 12.5 and along <= max(2.6, .45 * min(a.length, b.length)):
        return "side-by-side"
    if across <= 2.55 and .5 * (a.whole_length + b.whole_length) + .34 <= along <= 17.6:
        return "nose-to-tail"
    return None


def rows(site, candidates):
    seen = set()
    results = []
    for k in range(len(candidates)):
        if k in seen:
            continue
        group = [k]
        seen.add(k)
        edges = []
        for i in group:
            a = candidates[i]
            for j, b in enumerate(candidates):
                if i == j:
                    continue
                kind = relation(a, b)
                if kind is not None:
                    edges.append(kind)
                    if j not in seen:
                        group.append(j)
                        seen.add(j)
        shapes = [candidates[i] for i in group]
        source_context = site.context(sh.union_all([a.polygon() for a in shapes]))
        strict = not source_context.startswith("mapped ") and not site.documentary
        min_count = (3 if strict else 2) if edges else (1 if source_context.startswith("mapped ") else 2)
        if len(shapes) < min_count or (strict and edges and "side-by-side" not in edges and len(shapes) < 4):
            continue
        if strict and np.median([a.score for a in shapes]) < .73:
            continue
        results.append((shapes, source_context, max(set(edges), key=edges.count) if edges else "single mapped position"))
    return sorted(results, key=lambda p: (-sum(a.score for a in p[0]), -len(p[0])))
