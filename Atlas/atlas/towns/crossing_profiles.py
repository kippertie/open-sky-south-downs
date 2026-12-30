"""Build observed bridge deck and terrain profiles from the local height caches."""

import argparse
from collections import Counter, OrderedDict, defaultdict
from dataclasses import dataclass
from functools import lru_cache
import hashlib
import io
import json
import math
from pathlib import Path
import sqlite3
import time
import zipfile

import numpy as np
from rasterio import open as open_raster
from rasterio.windows import Window
import shapely as sh

from crossings import APP_ID, WaterIndex, sheet_key
from survey import (ea_pairs, national_ceh, national_scotland, national_wales,
                    pair_metadata, sparse_blocks)


PROFILE_ID = 1330858838
PROFILE_VERSION = 1
SCHEMA = """
PRAGMA application_id=1330858838;
PRAGMA user_version=1;
PRAGMA foreign_keys=ON;
CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE layer (
    id INTEGER PRIMARY KEY,
    family TEXT NOT NULL,
    role TEXT NOT NULL,
    filename TEXT NOT NULL,
    cell_m REAL NOT NULL,
    source_meta TEXT NOT NULL,
    attribution TEXT NOT NULL
);
CREATE TABLE profile (
    uid TEXT NOT NULL,
    axis INTEGER NOT NULL,
    mode TEXT NOT NULL,
    sample_step_m REAL NOT NULL,
    n_samples INTEGER NOT NULL,
    deck_measured INTEGER NOT NULL,
    deck_estimated INTEGER NOT NULL,
    ground_measured INTEGER NOT NULL,
    surveyed_ground INTEGER NOT NULL,
    start_anchor_m REAL,
    end_anchor_m REAL,
    deck_min_m REAL,
    deck_max_m REAL,
    PRIMARY KEY(uid,axis)
) WITHOUT ROWID;
CREATE TABLE sample (
    uid TEXT NOT NULL,
    axis INTEGER NOT NULL,
    idx INTEGER NOT NULL,
    station_m REAL NOT NULL,
    east REAL NOT NULL,
    north REAL NOT NULL,
    water_type TEXT,
    water_evidence TEXT,
    ground_m REAL,
    ground_source INTEGER REFERENCES layer(id),
    raw_surface_m REAL,
    raw_surface_high_m REAL,
    surface_source INTEGER REFERENCES layer(id),
    deck_m REAL,
    deck_evidence TEXT NOT NULL,
    confidence REAL NOT NULL,
    documentary_deck_m REAL,
    PRIMARY KEY(uid,axis,idx),
    FOREIGN KEY(uid,axis) REFERENCES profile(uid,axis)
) WITHOUT ROWID;
CREATE TABLE support_profile (
    uid TEXT NOT NULL,
    support_uid TEXT NOT NULL,
    support_kind TEXT NOT NULL,
    axis INTEGER NOT NULL,
    station_m REAL NOT NULL,
    east REAL NOT NULL,
    north REAL NOT NULL,
    ground_m REAL,
    ground_source INTEGER REFERENCES layer(id),
    deck_m REAL,
    observed_top_m REAL,
    top_source INTEGER REFERENCES layer(id),
    water_type TEXT,
    evidence TEXT NOT NULL,
    PRIMARY KEY(uid,support_uid),
    FOREIGN KEY(uid,axis) REFERENCES profile(uid,axis)
) WITHOUT ROWID;
"""

OS_CREDIT = ("Contains OS data © Crown copyright and database right 2026. "
             "OS Terrain 50 May 2026, Open Government Licence v3.0.")
MISSING_SOURCE = -1
MAJOR_TOWER_DESIGNS = frozenset(("suspension", "cable_stayed", "cantilever", "transporter",
                                "vertical_lift", "bascule", "tied_arch"))


@dataclass(frozen=True)
class Layer:
    ident: int
    path: Path
    role: str
    family: str
    bounds: tuple
    cell: float
    scale: float
    credit: str
    provenance: dict
    mask: object | None = None


class Terrain50:
    """Sample the existing OS Terrain 50 archive as a coarse ground fallback."""

    def __init__(self, path):
        self.path = path
        self.archive = zipfile.ZipFile(path)
        self.index = {
            Path(n).name[:4].upper(): n for n in self.archive.namelist()
            if n.lower().startswith("data/") and n.lower().endswith(".zip")
        }

    def close(self):
        self.archive.close()
        self.square.cache_clear()

    @lru_cache(maxsize=24)
    def square(self, key):
        filename = self.index.get(key)
        if filename is None:
            return None
        with zipfile.ZipFile(io.BytesIO(self.archive.read(filename))) as item:
            asc = next(x for x in item.namelist() if x.lower().endswith(".asc"))
            with item.open(asc) as f:
                meta = dict(f.readline().decode("ascii").lower().split() for _ in range(5))
                if meta["ncols"] != "200" or meta["nrows"] != "200" or float(meta["cellsize"]) != 50:
                    raise ValueError(f"Unexpected Terrain 50 cell specification {key}")
                west, south = (float(meta[k]) for k in ("xllcorner", "yllcorner"))
                values = np.fromstring(f.read().decode("ascii"), sep=" ", dtype=np.float32).reshape(200, 200)[::-1]
        return west, south, values

    def points(self, coordinates):
        groups = defaultdict(list)
        values = np.full(len(coordinates), np.nan, dtype="f4")
        for i, (x, y) in enumerate(coordinates):
            key = sheet_key(x, y)
            if key:
                groups[key + str(math.floor(x / 10000) % 10) + str(math.floor(y / 10000) % 10)].append(i)
        for key, group in groups.items():
            data = self.square(key)
            if data is None:
                continue
            east, north, grid = data
            xy = coordinates[group]
            qx = np.clip((xy[:, 0] - east) / 50. - .5, 0, 199)
            qy = np.clip((xy[:, 1] - north) / 50. - .5, 0, 199)
            x = qx.astype(int)
            y = qy.astype(int)
            x2, y2 = np.minimum(199, x + 1), np.minimum(199, y + 1)
            u, v = qx - x, qy - y
            values[group] = (
                (1 - v) * ((1 - u) * grid[y, x] + u * grid[y, x2]) +
                v * ((1 - u) * grid[y2, x] + u * grid[y2, x2])
            )
        return values


def ground_only(roots, scotland, known):
    for root in roots:
        for path in sorted(root.glob("dtm-*.tif")):
            if path in known:
                continue
            try:
                xy = path.stem.removeprefix("dtm-").split("-")
                if len(xy) != 2:
                    continue
                x, y = map(int, xy)
            except ValueError:
                continue
            bounds = x - 70, y - 70, x + 6070, y + 6070
            yield path, "Environment Agency", bounds, 5., {
                "bytes": path.stat().st_size, "source": path.name,
            }, "© Environment Agency copyright and/or database right 2022. Open Government Licence v3.0."
    index = scotland / "footprints.json" if scotland else None
    if index is not None and index.is_file():
        for row in json.loads(index.read_text()):
            path = scotland / row["path"]
            if row["kind"] != "dtm" or path in known or not path.is_file():
                continue
            yield path, "Scotland " + row["dataset"], tuple(row["bounds"]), row["metre"], row,                 "Scottish Public Sector LiDAR Dataset. Open Government Licence v3.0."


def sources(args):
    pairs = []
    for root in args.ea:
        pairs.extend(ea_pairs(root))
    if args.ceh:
        pairs.extend(national_ceh(args.ceh))
    if args.wales:
        pairs.extend(national_wales(args.wales))
    if args.scotland:
        pairs.extend(national_scotland(args.scotland))
    sources = []
    seen = set()
    for p in pairs:
        provenance = pair_metadata(p)
        for path, role in ((p.ground, "ground"), (p.surface, "surface")):
            if path in seen:
                continue
            mask = sparse_blocks(path) if p.family == "UKCEH 1 m LiDAR" else None
            meta = provenance[role] | {"scale_to_metres": p.scale}
            sources.append(Layer(len(sources), path, role, p.family, p.bounds, p.cell, p.scale,
                                 p.credit, meta, mask))
            seen.add(path)
    for path, family, bounds, cell, meta, credit in ground_only(args.ea, args.scotland, seen):
        sources.append(Layer(len(sources), path, "ground", family, bounds, cell, 1., credit, meta))
    return sources


class HeightIndex:
    def __init__(self, layers, terrain50):
        self.layers = layers
        self.ground = [i for i, layer in enumerate(layers) if layer.role == "ground"]
        self.surface = [i for i, layer in enumerate(layers) if layer.role == "surface"]
        self.gtree = sh.STRtree([sh.box(*layers[i].bounds) for i in self.ground])
        self.stree = sh.STRtree([sh.box(*layers[i].bounds) for i in self.surface])
        self.handles = OrderedDict()
        self.far = terrain50

    def close(self):
        for src in self.handles.values():
            src.close()
        self.handles.clear()
        if self.far:
            self.far.close()

    def dataset(self, layer):
        if layer.path in self.handles:
            self.handles.move_to_end(layer.path)
            return self.handles[layer.path]
        ds = open_raster(layer.path)
        if ds.crs.to_epsg() != 27700 or ds.transform.b or ds.transform.d:
            ds.close()
            raise ValueError(f"Expected a national BNG raster: {layer.path.name}")
        self.handles[layer.path] = ds
        if len(self.handles) > 28:
            old, src = self.handles.popitem(last=False)
            src.close()
        return ds

    def cells(self, layer, coords):
        ds = self.dataset(layer)
        tr = ds.transform
        col = np.floor((coords[:, 0] - tr.c) / tr.a).astype(int)
        row = np.floor((coords[:, 1] - tr.f) / tr.e).astype(int)
        valid = (row >= 0) & (row < ds.height) & (col >= 0) & (col < ds.width)
        if layer.mask is not None:
            indexes = np.flatnonzero(valid)
            valid[indexes] &= layer.mask.available[row[indexes] // 256, col[indexes] // 256]
        values = np.full(len(coords), np.nan, dtype="f4")
        groups = defaultdict(list)
        for ix in np.flatnonzero(valid):
            groups[(row[ix] // 192, col[ix] // 192)].append(ix)
        for indexes in groups.values():
            rr, cc = row[indexes], col[indexes]
            r0, c0 = int(rr.min()), int(cc.min())
            r1, c1 = int(rr.max()), int(cc.max())
            data = ds.read(1, window=Window(c0, r0, c1 - c0 + 1, r1 - r0 + 1),
                           masked=True, out_dtype="float32").filled(np.nan)
            value = data[rr - r0, cc - c0] * layer.scale
            value[(value < -150) | (value > 1400)] = np.nan
            values[indexes] = value
        return values

    def select(self, role, coordinates, opened=None):
        result = np.full(len(coordinates), np.nan, dtype="f4")
        from_id = np.full(len(coordinates), MISSING_SOURCE, dtype="i4")
        index, tree = (self.ground, self.gtree) if role == "ground" else (self.surface, self.stree)
        west, south = coordinates.min(axis=0)
        east, north = coordinates.max(axis=0)
        search = sh.box(west - .05, south - .05, east + .05, north + .05)
        def order(i):
            p = self.layers[i]
            if p.family.startswith("Scotland phase-"):
                age_rank = int(p.family[-1])
            elif p.family.startswith("Scotland national-lidar"):
                age_rank = 9
            else:
                age_rank = 0
            return p.cell, -age_rank, i
        matches = sorted((index[i] for i in tree.query(search)), key=order)
        for i in matches:
            entry = self.layers[i]
            if role == "surface" and opened and opened >= 2017 and entry.family in (
                    "Scotland phase-1", "Scotland phase-2"):
                continue
            x0, y0, x1, y1 = entry.bounds
            if entry.mask is not None and not entry.mask.intersects((west, south, east, north)):
                continue
            ids = np.flatnonzero((from_id == MISSING_SOURCE) & (coordinates[:, 0] >= x0) &
                                 (coordinates[:, 0] <= x1) & (coordinates[:, 1] >= y0) &
                                 (coordinates[:, 1] <= y1))
            if not len(ids):
                continue
            sample = self.cells(entry, coordinates[ids])
            good = np.isfinite(sample)
            result[ids[good]] = sample[good]
            from_id[ids[good]] = i
        if role == "ground" and self.far:
            ids = np.flatnonzero(~np.isfinite(result))
            if len(ids):
                sample = self.far.points(coordinates[ids])
                good = np.isfinite(sample)
                result[ids[good]] = sample[good]
                from_id[ids[good]] = len(self.layers)
        return result, from_id


def axis_points(line):
    length = line.length
    step = max(3.8, min(12., length / 36))
    station = np.linspace(0., length, int(math.ceil(length / step)) + 1)
    points = sh.get_coordinates(sh.line_interpolate_point(line, station))
    tangent = np.gradient(points, axis=0)
    gap = np.maximum(.05, np.linalg.norm(tangent, axis=1))[:, None]
    normal = (tangent / gap)[:, [1, 0]] * [-1., 1.]
    return station, points, normal


def water_types(points, width, water):
    if water is None:
        return np.full(len(points), None, dtype=object), np.full(len(points), None, dtype=object)
    return water.station_classes(points, width)


def bank_estimates(line, index):
    east0, north0 = line.coords[0]
    east1, north1 = line.coords[-1]
    scale = min(9., line.length * .20)
    a0 = np.array([east0, north0])
    a1 = np.array([east1, north1])
    inward0 = np.array(line.interpolate(scale).coords[0]) - a0
    inward1 = np.array(line.interpolate(line.length - scale).coords[0]) - a1
    b = np.array([a0, a1])
    d = np.array([inward0, inward1])
    magnitudes = np.linalg.norm(d, axis=1)
    d = d / np.maximum(.05, magnitudes)[:, None]
    reach = min(23., max(10., line.length * .12))
    distances = np.array([2.5, 5., reach * .55, reach])
    at = b[:, None, :] - distances[None, :, None] * d[:, None, :]
    z, ids = index.select("ground", at.reshape(-1, 2))
    anchors = []
    for row in z.reshape(2, -1):
        valid = row[np.isfinite(row)]
        anchors.append(float(np.median(valid)) if len(valid) else None)
    return anchors


def station_source(raw, ids, marker):
    values = np.full(len(raw), np.nan)
    peak = np.full(len(raw), np.nan)
    from_id = np.full(len(raw), MISSING_SOURCE, dtype="i4")
    count = np.zeros(len(raw), dtype="i2")
    width = np.full(len(raw), np.nan)
    for i, row in enumerate(raw):
        good = np.flatnonzero(np.isfinite(row))
        if not len(good):
            continue
        count[i] = len(good)
        selected = row[good]
        peak[i] = float(selected.max())
        preferred = float(np.quantile(selected, .45))
        # A high return exactly on the carriageway is stronger than two
        # adjacent water cells when a narrow deck lies between raster centres.
        if np.isfinite(row[marker]) and row[marker] > preferred + 1.65 and np.sum(
                selected >= row[marker] - 1.25) >= 2:
            preferred = max(preferred, float(row[marker] - .26))
        best = good[int(np.argmin(np.abs(selected - preferred)))]
        values[i] = preferred
        from_id[i] = ids[i, best]
        width[i] = float(np.ptp(selected))
    return values, peak, from_id, count, width


def motion_limits(mode, length):
    if mode == "rail":
        return .033
    if mode == "path":
        return .13
    return .065 if length > 250 else .11


def robust_local_levels(station, sampled, eligible, mode):
    candidates = np.where(eligible, sampled, np.nan)
    length = station[-1]
    radius = max(14., min(76., length * .16))
    smooth = candidates.copy()
    for i in np.flatnonzero(eligible):
        local = np.isfinite(candidates) & (np.abs(station - station[i]) <= radius)
        values = candidates[local]
        if len(values) >= 4:
            xs = station[local]
            # First remove strong lateral DSM contamination, then estimate a
            # physically plausible grade without introducing deck in missing cells.
            base = float(np.median(values))
            keep = np.abs(values - base) <= max(3.25, radius * motion_limits(mode, length))
            if keep.sum() >= 3:
                t, y = xs[keep] - station[i], values[keep]
                if np.ptp(t) > 8:
                    corr = np.cov(t, y, bias=True)[0, 1] / max(.1, np.var(t))
                    grade = np.clip(corr, -motion_limits(mode, length), motion_limits(mode, length))
                    base = float(np.median(y - t * grade))
            smooth[i] = base
    return smooth


def deck_fit(raw, count, spread, ground, ground_source, wet, station, mode, nominal, bank, design, controls):
    n = len(raw)
    eligible = np.isfinite(raw)
    length = station[-1]
    limit = motion_limits(mode, length)
    step = station[1] - station[0]
    for i in np.flatnonzero(eligible):
        v = raw[i]
        water = wet[i] in ("tidal", "freshwater")
        middle = .10 * length < station[i] < .90 * length
        source_range = controls.get("deck_surface_range_aod_m")
        if source_range is not None and not source_range[0] <= v <= source_range[1]:
            eligible[i] = False
            continue
        if water and middle and design in MAJOR_TOWER_DESIGNS and length > 260 and v < 9.5:
            eligible[i] = False
            continue
        if water and v < .95 and station[-1] >= 70:
            eligible[i] = False
            continue
        if water and np.isfinite(ground[i]) and v - ground[i] < .72 and length >= 45:
            # Sea or river surface usually produces a low return where the
            # LiDAR survey misses the actual elevated deck.
            eligible[i] = False
            continue
        if np.isfinite(ground[i]) and v < ground[i] - 1.2:
            eligible[i] = False
            continue
        if nominal is not None and source_range is None:
            difference = abs(v - nominal[i])
            if difference > max(8., min(46., station[-1] * .061)) and count[i] < 3:
                eligible[i] = False
    sample = raw.copy()
    sample[~eligible] = np.nan
    # A bridge tower and vehicle are positive excursions. Reject narrow high
    # peaks and sudden deep water returns while retaining a steady road grade.
    edge_tolerance = max(1.8, step * limit + .86)
    for i in np.flatnonzero(eligible):
        neighbours = sample[max(0, i - 3):min(n, i + 4)]
        valid = neighbours[np.isfinite(neighbours)]
        if len(valid) >= 4 and abs(raw[i] - float(np.median(valid))) > max(3.1, edge_tolerance * 2.2):
            eligible[i] = False
        elif count[i] <= 1 and i not in (0, n - 1):
            lo, hi = sample[i - 1], sample[i + 1]
            support = ((np.isfinite(lo) and abs(raw[i] - lo) <= edge_tolerance) or
                       (np.isfinite(hi) and abs(raw[i] - hi) <= edge_tolerance))
            if not support:
                eligible[i] = False
    trend = robust_local_levels(station, raw, eligible, mode)
    close = np.abs(raw - trend) <= np.maximum(2.65, np.minimum(5., 1.6 + step * limit * 2.6))
    eligible &= close
    evidence = np.full(n, "missing", dtype=object)
    confidence = np.zeros(n, dtype="f4")
    deck = np.full(n, np.nan)
    surv = np.flatnonzero(eligible)
    for i in surv:
        nearby = [raw[j] for j in range(max(0, i - 1), min(n, i + 2))
                  if eligible[j] and abs(raw[j] - raw[i]) <= edge_tolerance]
        central = float(np.median(nearby))
        deck[i] = .66 * float(trend[i]) + .34 * central
        evidence[i] = "filtered_surface"
        confidence[i] = min(.94, .55 + .058 * count[i] + .045 * (len(nearby) - 1)
                            - min(.20, .023 * max(0, spread[i] - 1.5)))
    # Use bank DTM only for endpoint continuation. It does not supply
    # the unobserved middle of a long bridge.
    for i, b in ((0, bank[0]), (n - 1, bank[1])):
        source_range = controls.get("deck_surface_range_aod_m")
        if (b is not None and not np.isfinite(deck[i]) and wet[i] not in ("freshwater", "tidal") and
                (source_range is None or source_range[0] <= b <= source_range[1])):
            local = ground[i] if np.isfinite(ground[i]) else b
            if abs(local - b) <= max(4., min(16., station[-1] * .08)):
                deck[i] = local + .15
                evidence[i] = "ground_approach"
                confidence[i] = .46 if ground_source[i] >= 0 else .30
    observed = np.flatnonzero(np.isfinite(deck))
    max_gap = max(20., min(100., .27 * station[-1]))
    for i, j in zip(observed[:-1], observed[1:]):
        gap = station[j] - station[i]
        if j == i + 1 or gap > max_gap or abs(deck[j] - deck[i]) > limit * gap + 1.55:
            continue
        indices = np.arange(i + 1, j)
        deck[indices] = np.interp(station[indices], [station[i], station[j]], [deck[i], deck[j]])
        evidence[indices] = "interpolated_between_evidence"
        confidence[indices] = .64 * min(confidence[i], confidence[j])
    return deck, evidence, confidence


def summarize_axis(line, mode, width, structure_width, water, index, design, controls):
    station, points, normal = axis_points(line)
    wet, wet_evidence = water_types(points, structure_width, water)
    offsets = np.array([-.32, -.16, 0., .16, .32]) * min(28., max(1.7, width))
    cross = points[:, None, :] + normal[:, None, :] * offsets[None, :, None]
    raw, layer_ids = index.select("surface", cross.reshape(-1, 2), controls.get("opened"))
    level, maximum, from_id, bins, spread = station_source(raw.reshape(len(points), -1),
                                                          layer_ids.reshape(len(points), -1), 2)
    ground, ground_src = index.select("ground", points)
    anchors = bank_estimates(line, index)
    nominal = np.linspace(*anchors, len(points)) if None not in anchors else None
    deck, evidence, confidence = deck_fit(level, bins, spread, ground, ground_src, wet, station,
                                          mode, nominal, anchors, design, controls)
    documentary = np.full(len(points), np.nan)
    if values := controls.get("documentary_deck_north_south_m"):
        if points[0, 1] < points[-1, 1]:
            values = values[::-1]
        documentary = np.linspace(*values, len(points))
    if design == "transporter":
        deck[:] = np.nan
        evidence[:] = "no_fixed_deck"
        confidence[:] = 0
    return (station, points, wet, wet_evidence, ground, ground_src, level, maximum, from_id,
            deck, evidence, confidence, anchors, documentary)


def scalar(x, digits=3):
    return round(float(x), digits) if x is not None and np.isfinite(x) else None


def source_id(x):
    return int(x) if x >= 0 else None


def write_axis(out, uid, j, mode, width, line, result, terrain_id):
    (station, pts, wet, wet_evidence, g, source_g, raw, high, source_s,
     deck, evidence, confidence, anchors, documentary) = result
    totals = Counter(evidence)
    good = deck[np.isfinite(deck)]
    out.execute("INSERT INTO profile VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)", (
        uid, j, mode, round(float(station[1] - station[0]), 3), len(station), totals["filtered_surface"],
        totals["ground_approach"] + totals["interpolated_between_evidence"], int(np.isfinite(g).sum()),
        int(((source_g >= 0) & (source_g != terrain_id)).sum()), scalar(anchors[0]), scalar(anchors[1]),
        scalar(good.min()) if len(good) else None, scalar(good.max()) if len(good) else None
    ))
    out.executemany("INSERT INTO sample VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)", (
        (uid, j, i, scalar(st), scalar(p[0]), scalar(p[1]), w, we,
         scalar(z), source_id(zid), scalar(s), scalar(m), source_id(sid), scalar(d), str(e), scalar(c),
         scalar(doc))
        for i, (st, p, w, we, z, zid, s, m, sid, d, e, c, doc) in enumerate(
            zip(station, pts, wet, wet_evidence, g, source_g, raw, high, source_s,
                deck, evidence, confidence, documentary))
    ))


def local_pylon_peak(line, hint, width, index, deck, opened):
    centre = hint["station_m"]
    uncertainty = min(95., max(15., hint["position_uncertainty_m"] * 1.28))
    chain = np.linspace(max(0., centre - uncertainty), min(line.length, centre + uncertainty),
                        int(2 * uncertainty / 3.25) + 2)
    centres = sh.get_coordinates(sh.line_interpolate_point(line, chain))
    tangent = np.gradient(centres, axis=0)
    normal = tangent[:, [1, 0]] * [-1., 1.]
    normal /= np.maximum(.05, np.linalg.norm(normal, axis=1))[:, None]
    trans = np.linspace(-max(6., width * .77), max(6., width * .77), 15)
    coords = centres[:, None, :] + normal[:, None, :] * trans[None, :, None]
    flat = coords.reshape(-1, 2)
    height, source = index.select("surface", flat, opened)
    finite = np.flatnonzero(np.isfinite(height))
    if len(finite) < 3:
        return None
    best = finite[int(np.argmax(height[finite]))]
    mark = float(height[best])
    if (np.isfinite(deck) and mark - deck < 10 or not np.isfinite(deck) and mark < 42 or
            np.sum(height[finite] >= mark - 9.) < 2):
        return None
    return flat[best], mark, source[best]


def write_supports(out, bridge, supports, hints, primary, index):
    uid = bridge["uid"]
    station, pts, wet, _, g, source_g, raw, high, source_s, deck, evidence, confidence, _, _ = primary
    if supports:
        position = np.array([(s["easting"], s["northing"]) for s in supports])
        ground, from_g = index.select("ground", position)
        top, from_s = index.select("surface", position)
        for s, p, z, zsource, surface, ssource in zip(supports, position, ground, from_g, top, from_s):
            i = int(np.argmin(np.abs(station - s["station_m"])))
            expected = deck[i]
            elevated = np.isfinite(surface) and (not np.isfinite(expected) or surface >= expected - .8)
            out.execute("INSERT INTO support_profile VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?)", (
                uid, s["uid"], s["kind"], 0, s["station_m"], scalar(p[0]), scalar(p[1]),
                scalar(z), source_id(zsource), scalar(expected), scalar(surface) if elevated else None,
                source_id(ssource) if elevated else None, wet[i], s["evidence"]
            ))
    if hints:
        line = sh.from_wkb(bridge["main_axis"])
        ref = json.loads(bridge["tags"]).get("reviewed_reference", {})
        for s in hints:
            i = int(np.argmin(np.abs(station - s["station_m"])))
            peak = local_pylon_peak(line, s, bridge["width_m"], index, deck[i], ref.get("opened"))
            origin = np.array([[s["easting"], s["northing"]]])
            base, mesh_source = index.select("ground", origin)
            if peak:
                position, h, sid = peak
                method = "published pylon station with a nearby LiDAR high return"
            else:
                position, h, sid = origin[0], None, MISSING_SOURCE
                method = s["evidence"]
            out.execute("INSERT INTO support_profile VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?)", (
                uid, f"documentary-{s['ordinal']}", "pylon", 0, s["station_m"],
                scalar(position[0]), scalar(position[1]), scalar(base[0]), source_id(mesh_source[0]),
                scalar(deck[i]), scalar(h), source_id(sid), wet[i], method
            ))
    if bridge["design"] not in MAJOR_TOWER_DESIGNS:
        return
    high_confidence_wet = np.array([w in ("freshwater", "tidal", "foreshore") for w in wet])
    known_stations = [s["station_m"] for s in supports]
    candidate = np.isfinite(deck) & np.isfinite(high) & (high - deck >= 8.5) & high_confidence_wet
    groups = []
    for k in np.flatnonzero(candidate):
        if groups and k <= groups[-1][-1] + 2:
            groups[-1].append(k)
        else:
            groups.append([k])
    count = 0
    for group in groups:
        k = max(group, key=lambda j: high[j] - deck[j])
        if len(group) < 2 and high[k] - deck[k] < 16 or any(abs(station[k] - x) < 13 for x in known_stations):
            continue
        count += 1
        out.execute("INSERT INTO support_profile VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?)", (
            uid, f"sampled-{count}", "elevated_return", 0, scalar(station[k]), scalar(pts[k][0]), scalar(pts[k][1]),
            scalar(g[k]), source_id(source_g[k]), scalar(deck[k]), scalar(high[k]), source_id(source_s[k]), wet[k],
            "LiDAR tall return candidate above deck"
        ))


def file_digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def build(args):
    start = time.monotonic()
    if not 2 <= args.priority <= 4:
        raise ValueError("Expected priority 2–4")
    with sqlite3.connect(args.crossings.as_uri() + "?mode=ro", uri=True) as db:
        db.row_factory = sqlite3.Row
        if db.execute("PRAGMA application_id").fetchone()[0] != APP_ID:
            raise ValueError("Wrong bridge catalogue")
        info = db.execute("""
            SELECT * FROM bridge WHERE priority>=?
            ORDER BY cast(northing/12000 AS integer),cast(easting/12000 AS integer),id
        """, (args.priority,)).fetchall()
        if args.only:
            keys = {key.casefold() for key in args.only}
            info = [b for b in info if b["uid"].casefold() in keys or (b["name"] or "").casefold() in keys]
        layers = sources(args)
        far = Terrain50(args.terrain50) if args.terrain50 else None
        terrain = HeightIndex(layers, far)
        water = WaterIndex(args.vector) if args.vector else None
        print(len(info), "selected crossings,", len(layers), "local raster layers", flush=True)
        temp = args.output.with_suffix(args.output.suffix + ".part")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        if temp.exists():
            temp.unlink()
        try:
            with sqlite3.connect(temp) as out:
                out.executescript(SCHEMA)
                out.executemany("INSERT INTO meta VALUES (?,?)", (
                    ("crs", "EPSG:27700"), ("vertical_units", "metres above Ordnance Datum"),
                    ("crossing_catalogue_sha256", file_digest(args.crossings)),
                    ("licence", "Open Government Licence v3.0 for terrain sources; derived geometry from OSM is ODbL 1.0."),
                ))
                out.executemany("INSERT INTO layer VALUES (?,?,?,?,?,?,?)", (
                    (p.ident, p.family, p.role, p.path.name, p.cell, json.dumps(p.provenance), p.credit)
                    for p in layers
                ))
                if far:
                    out.execute("INSERT INTO layer VALUES (?,?,?,?,?,?,?)", (
                        len(layers), "OS Terrain 50", "ground", far.path.name, 50.,
                        json.dumps({"bytes": far.path.stat().st_size}), OS_CREDIT
                    ))
                samples = 0
                for n, bridge in enumerate(info, 1):
                    axes = db.execute("SELECT * FROM axis WHERE bridge_id=? ORDER BY axis", (bridge["id"],))
                    primary = None
                    for item in axes:
                        line = sh.from_wkb(item["geom"])
                        if line.length < 4:
                            continue
                        controls = json.loads(bridge["tags"]).get("reviewed_reference", {})
                        result = summarize_axis(line, item["mode"], item["width_m"], bridge["width_m"],
                                                water, terrain, bridge["design"], controls)
                        write_axis(out, bridge["uid"], item["axis"], item["mode"], item["width_m"], line,
                                   result, len(layers))
                        if item["axis"] == 0:
                            primary = result
                        samples += len(result[0])
                    if primary is not None:
                        mapped_support = db.execute("SELECT * FROM support WHERE bridge_id=?", (bridge["id"],)).fetchall()
                        hints = db.execute("SELECT * FROM layout_hint WHERE bridge_id=?", (bridge["id"],)).fetchall()
                        write_supports(out, bridge, mapped_support, hints, primary, terrain)
                    if n % 1000 == 0:
                        print("Profiled", n, "crossings", samples, "stations", flush=True)
                out.commit()
                if out.execute("PRAGMA quick_check").fetchone()[0] != "ok" or out.execute("PRAGMA foreign_key_check").fetchone():
                    raise RuntimeError("Invalid bridge height catalogue")
        finally:
            terrain.close()
    temp.replace(args.output)
    print("Profiled", len(info), "crossings", samples, "stations in",
          round(time.monotonic() - start, 1), "seconds", flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("crossings", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--ea", nargs="*", type=Path, default=[])
    p.add_argument("--ceh", type=Path)
    p.add_argument("--wales", type=Path)
    p.add_argument("--scotland", type=Path)
    p.add_argument("--terrain50", type=Path)
    p.add_argument("--vector", type=Path)
    p.add_argument("--priority", type=int, default=3)
    p.add_argument("--only", nargs="+")
    args = p.parse_args()
    args.crossings = args.crossings.resolve()
    build(args)


if __name__ == "__main__":
    main()
