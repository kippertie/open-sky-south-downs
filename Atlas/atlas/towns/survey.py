"""Measure local height and summit evidence inside mapped urban landmark fabric."""

import argparse
from collections import Counter, defaultdict
from contextlib import ExitStack
from dataclasses import dataclass
import hashlib
import json
import math
from pathlib import Path
import re
import sqlite3
import struct
import time
import zlib

import numpy as np
from rasterio import Affine, open as open_raster
from rasterio.enums import Resampling
from rasterio.vrt import WarpedVRT
from rasterio.windows import Window, from_bounds
import shapely as sh

from catalogue import SELECT, connect, landmark


SURVEY_ID = 1330858836
SURVEY_VERSION = 1
EA_GRID = re.compile(r"(\d+)-(\d+)\.tif$")
HEIGHT_KINDS = frozenset(("abbey", "archaeological_site", "castle", "castle_gate", "castle_keep",
                          "cathedral", "chapel", "chimney", "church", "civic", "clock_tower",
                          "communications_tower", "cooling_tower", "defensive_wall", "fort",
                          "gasometer", "grandstand", "highrise", "historic_building", "industrial",
                          "keep", "lighthouse", "minster", "monument", "mosque", "observation_tower",
                          "obelisk", "religious_tower", "ruin", "ruined_castle", "ruined_church",
                          "roof", "silo", "spire", "stadium", "stadium_arch", "stately_home", "temple", "tower", "town_hall",
                          "water_tower", "watermill", "windmill", "worship"))
FIELDS_KINDS = frozenset(("abbey", "castle", "castle_gate", "castle_keep", "cathedral",
                          "defensive_wall", "fort", "keep", "minster", "ruin",
                          "ruined_castle", "ruined_church", "stately_home"))
FOCUS = frozenset(("w143114928", "r1420592", "w747923968", "w41766672", "w4301292"))

SCHEMA = """
PRAGMA application_id=1330858836;
PRAGMA user_version=1;
CREATE TABLE metadata (key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE survey_pair (
    id INTEGER PRIMARY KEY,
    family TEXT NOT NULL,
    ground_path TEXT NOT NULL,
    surface_path TEXT NOT NULL,
    cell_m REAL NOT NULL,
    attribution TEXT NOT NULL,
    source_meta TEXT NOT NULL
);
CREATE TABLE observation (
    uid TEXT PRIMARY KEY,
    survey_id INTEGER NOT NULL REFERENCES survey_pair(id),
    footprint_source TEXT NOT NULL,
    footprint_uid TEXT NOT NULL,
    measured_cells INTEGER NOT NULL,
    core_cells INTEGER NOT NULL,
    coverage REAL NOT NULL,
    bare_ground_m REAL NOT NULL,
    ground_span_m REAL NOT NULL,
    p25_m REAL NOT NULL,
    median_m REAL NOT NULL,
    p90_m REAL NOT NULL,
    p95_m REAL NOT NULL,
    raw_max_m REAL NOT NULL,
    supported_top_m REAL,
    raw_peak_e REAL NOT NULL,
    raw_peak_n REAL NOT NULL,
    confidence REAL NOT NULL,
    quality TEXT NOT NULL
) WITHOUT ROWID;
CREATE TABLE peak (
    uid TEXT NOT NULL REFERENCES observation(uid),
    rank INTEGER NOT NULL,
    east REAL NOT NULL,
    north REAL NOT NULL,
    height_m REAL NOT NULL,
    prominence_m REAL NOT NULL,
    supported_cells INTEGER NOT NULL,
    outside_hot_cells INTEGER NOT NULL,
    diameter_m REAL NOT NULL,
    confidence REAL NOT NULL,
    PRIMARY KEY(uid,rank)
) WITHOUT ROWID;
CREATE TABLE field (
    uid TEXT PRIMARY KEY REFERENCES observation(uid),
    west REAL NOT NULL,
    north REAL NOT NULL,
    cell_m REAL NOT NULL,
    rows INTEGER NOT NULL,
    cols INTEGER NOT NULL,
    z_dm_u16le_zlib BLOB NOT NULL
) WITHOUT ROWID;
"""


@dataclass(frozen=True)
class Pair:
    ground: Path
    surface: Path
    family: str
    bounds: tuple
    cell: float
    credit: str
    scale: float = 1.


@dataclass(frozen=True)
class SparseBlocks:
    west: float
    north: float
    available: object

    def intersects(self, bounds):
        left, bottom, right, top = bounds
        x0 = max(0, math.floor((left - self.west) / 256))
        x1 = min(self.available.shape[1], math.floor((right - self.west) / 256) + 1)
        y0 = max(0, math.floor((self.north - top) / 256))
        y1 = min(self.available.shape[0], math.floor((self.north - bottom) / 256) + 1)
        return x0 < x1 and y0 < y1 and bool(self.available[y0:y1, x0:x1].any())


EA_CREDIT = ("© Environment Agency copyright and/or database right 2022. "
             "Contains public sector information licensed under the Open Government Licence v3.0.")
WALES_CREDIT = ("Contains Welsh Government and Natural Resources Wales public sector "
                "information licensed under the Open Government Licence v3.0.")
CEH_DOI = "https://doi.org/10.5285/34443359-64c0-4909-9f27-bb5d47f1153f"
CEH_CREDIT = ("Barbedo, R.; Chambers, L.; Tso, C.M.; Cooper, H.; Smith, R.; Barr, A.; Samreen, F.; "
              "Brown, M.; Rudd, A.; Fry, M. (2026). Merged LiDAR based Digital Terrain Model (DTM) and Digital "
              "Surface Model (DSM) for England and Wales, NERC EDS Environmental Information Data "
              f"Centre. {CEH_DOI}. Open Government Licence v3.0.")
SCOT_CREDIT = ("Contains Scottish Public Sector LiDAR Dataset public sector information "
               "licensed under the Open Government Licence v3.0. See the Scottish "
               "LiDAR cache catalogue for the exact collection credit.")
OGL_URL = "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/"


def pair_catalogue(family):
    if family == "UKCEH 1 m LiDAR":
        return CEH_DOI
    if family.startswith("DataMapWales"):
        return "https://datamap.gov.wales/maps/lidar-data-download/"
    if family.startswith("Scotland"):
        return "https://registry.opendata.aws/scottish-lidar/"
    return "https://environment.data.gov.uk/DefraDataDownload/?Mode=survey"


def raster_pair(ground, surface, family, credit, scale=1.):
    with open_raster(ground) as g, open_raster(surface) as s:
        if g.crs.to_epsg() != 27700 or s.crs.to_epsg() != 27700:
            raise ValueError(f"Expected EPSG:27700 for {surface.name}")
        bounds = (max(g.bounds.left, s.bounds.left), max(g.bounds.bottom, s.bounds.bottom),
                  min(g.bounds.right, s.bounds.right), min(g.bounds.top, s.bounds.top))
        if bounds[0] >= bounds[2] or bounds[1] >= bounds[3]:
            raise ValueError(f"Unregistered raster pair {surface.name}")
        return Pair(ground, surface, family, bounds, max(*g.res, *s.res), credit, scale)


def ea_pairs(root):
    for ground in sorted(root.glob("dtm-*.tif")):
        surface = ground.with_name(ground.name.replace("dtm-", "first-", 1))
        if not surface.is_file():
            continue
        match = EA_GRID.fullmatch(ground.name.removeprefix("dtm-"))
        if match:
            x, y = map(int, match.groups())
            yield Pair(ground, surface, "Environment Agency", (x - 70, y - 70, x + 6070, y + 6070),
                       5., EA_CREDIT)
    for ground in sorted(root.glob("*-dtm.tif")):
        surface = ground.with_name(ground.name.replace("-dtm.tif", "-first.tif"))
        if surface.is_file():
            yield raster_pair(ground, surface, "Environment Agency", EA_CREDIT)
    # Previous Welsh supplement uses the same local naming pattern.
    supplement = root / "wales"
    if supplement.is_dir():
        for ground in sorted(supplement.glob("dtm-*.tif")):
            surface = ground.with_name(ground.name.replace("dtm-", "first-", 1))
            if surface.is_file():
                yield raster_pair(ground, surface, "DataMapWales regional", WALES_CREDIT)


def national_wales(root):
    ground, surface = root / "wales_dtm.tif", root / "wales_dsm.tif"
    if ground.is_file() and surface.is_file():
        yield raster_pair(ground, surface, "DataMapWales", WALES_CREDIT)


def national_ceh(root):
    ground, surface = root / "dtm.tif", root / "dsm.tif"
    if ground.is_file() and surface.is_file():
        yield raster_pair(ground, surface, "UKCEH 1 m LiDAR", CEH_CREDIT, .001)


def sparse_blocks(path):
    """Read the offset directory in the existing CEH sparse BigTIFF cache."""
    if not path.with_suffix(".idx").is_file():
        return None
    with path.open("rb") as stream:
        header = stream.read(4700)
    if header[:4] != b"II+\0" or len(header) < 4700:
        return None
    directory = struct.unpack_from("<Q", header, 8)[0]
    if directory != 200:
        return None
    count = struct.unpack_from("<Q", header, directory)[0]
    fields = dict((tag, value) for tag, _, _, value in (
        struct.unpack_from("<HHQQ", header, directory + 8 + 20 * i) for i in range(count)
    ))
    if fields.get(322) != 256 or fields.get(323) != 256 or fields.get(324) != 4700:
        return None
    rows, cols = (fields[257] + 255) // 256, (fields[256] + 255) // 256
    west, north = struct.unpack_from("<dd", header, fields[33922] + 24)
    offsets = np.memmap(path, dtype="<u8", mode="r", offset=fields[324], shape=(rows, cols))
    return SparseBlocks(west, north, offsets != 0)


def national_scotland(root):
    info = root / "footprints.json"
    if not info.is_file():
        return
    records = defaultdict(dict)
    for record in json.loads(info.read_text()):
        basename = Path(record["key"]).name
        tile = basename.split("_", 1)[0]
        key = (record["dataset"], tile, record["native_metre"],
               "native" if record["path"].startswith("native/") else "overview")
        path = root / record["path"]
        if path.is_file():
            records[key][record["kind"]] = record, path
    for (dataset, _, _, _), layers in sorted(records.items()):
        if not {"dtm", "dsm"} <= layers.keys():
            continue
        ground, surface = layers["dtm"], layers["dsm"]
        g, s = ground[0], surface[0]
        bb = (max(g["bounds"][0], s["bounds"][0]), max(g["bounds"][1], s["bounds"][1]),
              min(g["bounds"][2], s["bounds"][2]), min(g["bounds"][3], s["bounds"][3]))
        if bb[0] >= bb[2] or bb[1] >= bb[3]:
            continue
        yield Pair(ground[1], surface[1], "Scotland " + dataset,
                   bb, max(g["metre"], s["metre"]), SCOT_CREDIT)


def pair_metadata(pair):
    provenance = {}
    for key, path in (("ground", pair.ground), ("surface", pair.surface)):
        side = path.with_suffix(".json")
        if side.is_file():
            provenance[key] = json.loads(side.read_text())
        else:
            stat = path.stat()
            provenance[key] = {"bytes": stat.st_size, "mtime_ns": stat.st_mtime_ns}
    credit = {"citation": pair.credit, "catalogue": pair_catalogue(pair.family), "licence": OGL_URL}
    for key in ("ground", "surface"):
        provenance[key] = provenance[key] | credit
    return provenance | {"source_scale_to_metres": pair.scale, **credit}


def open_pair(pair, stack):
    ground = stack.enter_context(open_raster(pair.ground))
    surface = stack.enter_context(open_raster(pair.surface))
    if (ground.crs.to_epsg() != 27700 or surface.crs.to_epsg() != 27700 or
            surface.transform.b or surface.transform.d):
        raise ValueError(f"Unexpected raster transform for {pair.surface.name}")
    same_axes = (np.allclose(ground.transform[:2], surface.transform[:2], rtol=0., atol=1e-7)
                 and np.allclose(ground.transform[3:5], surface.transform[3:5], rtol=0., atol=1e-7))
    # Allow globally aligned neighbouring grids and different tile footprints.
    if same_axes:
        offset_x = (surface.transform.c - ground.transform.c) / surface.transform.a
        offset_y = (surface.transform.f - ground.transform.f) / surface.transform.e
        same_axes = abs(offset_x - round(offset_x)) < 1e-5 and abs(offset_y - round(offset_y)) < 1e-5
    if not same_axes:
        ground = stack.enter_context(WarpedVRT(
            ground, crs=surface.crs, transform=surface.transform, width=surface.width, height=surface.height,
            resampling=Resampling.bilinear, dtype="float32", nodata=np.nan,
        ))
    return ground, surface


def fit_window(ds, bounds):
    win = from_bounds(*bounds, transform=ds.transform)
    x0 = max(0, math.floor(win.col_off))
    y0 = max(0, math.floor(win.row_off))
    x1 = min(ds.width, math.ceil(win.col_off + win.width))
    y1 = min(ds.height, math.ceil(win.row_off + win.height))
    if x0 < x1 and y0 < y1:
        return Window(x0, y0, x1 - x0, y1 - y0)


def window_data(ground, surface, geom, scale):
    cell = max(abs(surface.transform.a), abs(surface.transform.e))
    pad = max(8., 2 * cell)
    west, south, east, north = geom.bounds
    # Read only the common window. Rounding latitude/longitude here would
    # drift aligned LiDAR cells at national tile edges.
    search_bounds = (max(west - pad, ground.bounds.left), max(south - pad, ground.bounds.bottom),
                     min(east + pad, ground.bounds.right), min(north + pad, ground.bounds.top))
    if search_bounds[0] >= search_bounds[2] or search_bounds[1] >= search_bounds[3]:
        return None
    window = fit_window(surface, search_bounds)
    if window is None or window.width * window.height > 2_000_000:
        return None
    tr = surface.window_transform(window)
    extent = (tr.c, tr.f + tr.e * window.height, tr.c + tr.a * window.width, tr.f)
    gwin = fit_window(ground, tuple(v + epsilon for v, epsilon in zip(extent, (1e-5, 1e-5, -1e-5, -1e-5))))
    if gwin is None or (gwin.width, gwin.height) != (window.width, window.height):
        return None
    d = ground.read(1, window=gwin, masked=True, out_dtype="float32").filled(np.nan)
    s = surface.read(1, window=window, masked=True, out_dtype="float32").filled(np.nan)
    d *= scale
    s *= scale
    diff = s - d
    valid = (np.isfinite(diff) & (d >= -150) & (d <= 1400) & (s >= -150) &
             (s <= 1550) & (diff >= -2.) & (diff <= 400.))
    x = tr.c + (np.arange(diff.shape[1]) + .5) * tr.a
    y = tr.f + (np.arange(diff.shape[0]) + .5) * tr.e
    xx, yy = np.meshgrid(x, y)
    return tr, cell, d, np.maximum(diff, 0.), valid, xx, yy


def peak_surfaces(z, valid, xx, yy, inside, core, geom, cell, median):
    threshold = max(4., median + max(3.2, .16 * median))
    available = inside & (z >= threshold)
    clear = ~sh.contains_xy(geom.buffer(max(.8, cell * .72)), xx, yy)
    peaks = []
    radius = max(3.25, cell * 1.55)
    separation = max(6., cell * 2.2)
    while available.any() and len(peaks) < 5:
        j, i = np.unravel_index(np.argmax(np.where(available, z, 0)), z.shape)
        x, y, high = float(xx[j, i]), float(yy[j, i]), float(z[j, i])
        d = np.hypot(xx - x, yy - y)
        above = valid & (z >= high - max(2.5, .15 * high))
        support = inside & (d <= radius) & above
        crown = clear & (d <= radius * 1.28) & above
        n, crown_n = int(support.sum()), int(crown.sum())
        ncore = int((support & core).sum())
        quality = min(.96, .42 + min(.32, (n - 1) * .086) + min(.16, ncore * .075)
                      - min(.46, crown_n * .115))
        # Preserve a surveyed high return as a candidate even when the crown
        # or cell support is weak, but make its uncertainty explicit.
        diameter = 2 * cell * math.sqrt(n / math.pi)
        peaks.append((round(x, 3), round(y, 3), round(high, 2), round(high - median, 2), n, crown_n,
                      round(diameter, 2), round(max(.05, quality), 3)))
        available &= d > separation
    return peaks


def measure(f, ground, surface, save_field, scale=1., trace=None):
    geom = f.footprint if trace is None else trace
    footprint_source = f.footprint_source if trace is None else "mapped_wall_trace_window"
    footprint_uid = f.footprint_uid if trace is None else f.uid
    if geom is None or geom.is_empty or geom.area < 2:
        return None
    read = window_data(ground, surface, geom, scale)
    if read is None:
        return None
    transform, cell, ground_z, z, valid, xx, yy = read
    mask = sh.contains_xy(geom, xx, yy)
    inside = mask & valid
    n = int(inside.sum())
    if not n:
        return None
    coverage = n / int(mask.sum())
    if coverage < .35:
        return None
    core_geom = geom.buffer(-min(1.5, .35 * cell))
    core = (sh.contains_xy(core_geom, xx, yy) & inside) if not core_geom.is_empty else np.zeros_like(inside)
    ncore = int(core.sum())
    p25, p50, p90, p95 = np.percentile(z[inside], (25, 50, 90, 95))
    j, i = np.unravel_index(np.argmax(np.where(inside, z, -1)), z.shape)
    raw = z[j, i]
    peaks = peak_surfaces(z, valid, xx, yy, inside, core, geom, cell, p50)
    reliable_peaks = [p[2] for p in peaks if p[-1] >= .62]
    supported = None
    if n >= 4 and p50 >= 1.75 and (ncore >= 2 or n >= 8):
        supported = max(p90, max(reliable_peaks, default=0))
    cover_quality = min(.94, .20 + min(.32, n / 35) + min(.17, ncore / 30) + coverage * .18)
    if f.footprint_source == "os_point_fit":
        cover_quality *= .89
    if cell > 3:
        cover_quality *= .91
    nearby = sh.contains_xy(geom.buffer(2.2 * cell), xx, yy)
    outside = nearby & ~sh.contains_xy(geom.buffer(.75 * cell), xx, yy) & valid
    hot = outside & (z >= max(5., .90 * raw))
    outside_fraction = float(hot.sum() / max(1, outside.sum()))
    if outside_fraction > .24 and raw > 7:
        cover_quality *= .73
    tag = f.mapped_dimensions.get("height_m")
    quality_flags = []
    if ncore < 2 or n < 4:
        quality_flags.append("sparse")
    if outside_fraction > .24 and raw > 7:
        quality_flags.append("adjacent_returns")
    if p50 < 1.75:
        quality_flags.append("low_returns")
    if tag is not None and abs(raw - tag) > max(4., tag * .28):
        quality_flags.append("tag_difference")
    if coverage < .90:
        quality_flags.append("partial")
    ground_samples = ground_z[inside]
    # The shape uses geometry-local ground. Store the terrain spread as a cue
    # to inspect wall height over sloping rock and ground smoothing.
    observation = (
        f.uid, footprint_source, footprint_uid, n, ncore, round(coverage, 3),
        round(float(np.median(ground_samples)), 2), round(float(np.ptp(ground_samples)), 2),
        *(round(float(v), 2) for v in (p25, p50, p90, p95, raw)),
        round(float(supported), 2) if supported is not None else None,
        round(float(xx[j, i]), 3), round(float(yy[j, i]), 3), round(cover_quality, 3),
        ",".join(quality_flags) or "clear",
    )
    field = None
    if save_field and n >= 2:
        rows = np.flatnonzero(mask.any(axis=1))
        cols = np.flatnonzero(mask.any(axis=0))
        r0, r1, c0, c1 = rows[0], rows[-1] + 1, cols[0], cols[-1] + 1
        if (r1 - r0) * (c1 - c0) <= 90000:
            grid = np.full(z.shape, 65535, dtype="<u2")
            grid[inside] = np.rint(z[inside] * 10).astype("<u2")
            shift = transform * Affine.translation(c0, r0)
            field = (f.uid, round(shift.c, 3), round(shift.f, 3), round(cell, 4), int(r1-r0), int(c1-c0),
                     zlib.compress(grid[r0:r1, c0:c1].tobytes(), 6))
    return observation, peaks, field


def select_features(db):
    kind_q = ",".join("?" for _ in HEIGHT_KINDS)
    sql = SELECT + f"""
    WHERE f.duplicate_of IS NULL AND (f.kind IN ({kind_q}) OR
        f.role='component' AND f.attached=1 AND f.kind IN ('building','building_part'))
    AND ((f.geometry_role='footprint' AND f.area_m2 BETWEEN 2 AND 125000) OR
      f.geometry_role='location' AND (osmfit.uid IS NOT NULL OR osfit.uid IS NOT NULL))
    """
    return [landmark(row) for row in db.execute(sql, tuple(sorted(HEIGHT_KINDS)))]


def build(args):
    started = time.monotonic()
    pairs = []
    for root in args.ea:
        pairs.extend(ea_pairs(root))
    if args.ceh:
        pairs.extend(national_ceh(args.ceh))
    if args.wales:
        pairs.extend(national_wales(args.wales))
    if args.scotland:
        pairs.extend(national_scotland(args.scotland))
    if not pairs:
        raise ValueError("No paired ground and surface rasters in the selected caches")
    with connect(args.catalogue) as db:
        features = select_features(db)
        focus = set(FOCUS)
        for row in db.execute("""
            SELECT child.uid
            FROM feature parent JOIN link l ON l.parent=parent.id JOIN feature child ON child.id=l.child
            WHERE parent.uid IN (?,?,?,?,?)
        """, tuple(sorted(FOCUS))):
            focus.add(row[0])
        trace_features = {}
        sql = SELECT + " WHERE f.geometry_role='alignment' AND f.kind IN ('wall','defensive_wall')"
        for row in db.execute(sql):
            if row["uid"] in focus:
                f = landmark(row)
                trace_features[f.uid] = f.geometry.buffer(1.25, cap_style="flat", join_style="mitre")
                features.append(f)
    print("Survey inventory", len(pairs), "raster pairs and", len(features), "eligible features", flush=True)
    bounds = [sh.box(*p.bounds) for p in pairs]
    sparse = {}
    for i, pair in enumerate(pairs):
        if pair.family == "UKCEH 1 m LiDAR":
            masks = tuple(sparse_blocks(path) for path in (pair.ground, pair.surface))
            sparse[i] = tuple(m for m in masks if m is not None)
    tree = sh.STRtree(bounds)
    remaining = defaultdict(list)
    for f in features:
        trace = trace_features.get(f.uid)
        geom = trace if trace is not None else f.footprint
        if geom is None:
            continue
        box = sh.box(*geom.bounds)
        ids = tree.query(box, predicate="intersects")
        # Try the highest resolution and favour footprints fully within the
        # crop. A later lower resolution pair fills a masked or split target.
        ranked = sorted((not bounds[k].covers(box), pairs[k].cell, int(k)) for k in ids)
        for partial, spacing, k in ranked:
            if trace is not None and spacing > 2.:
                continue
            if any(not mask.intersects(box.bounds) for mask in sparse.get(k, ())):
                continue
            if not partial or box.intersection(bounds[k]).area >= .35 * box.area:
                remaining[k].append(f)
    temp = args.output.with_suffix(args.output.suffix + ".part")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if temp.exists():
        temp.unlink()
    stats = Counter()
    observed = set()
    seen = {}
    with sqlite3.connect(temp) as output:
        output.executescript(SCHEMA)
        output.execute("PRAGMA foreign_keys=ON")
        metadata = {
            "crs": "EPSG:27700",
            "catalogue": args.catalogue.name,
            "catalogue_sha256": sha256(args.catalogue),
            "license": "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/",
            "osm_attribution": "© OpenStreetMap contributors. Footprints from the companion ODbL catalogue.",
            "os_attribution": "Contains OS data © Crown copyright and database right 2026.",
            "field_encoding": "uint16 little endian, row-major north to south, decimetres, no-data 65535, zlib.",
        }
        output.executemany("INSERT INTO metadata VALUES (?,?)", sorted(metadata.items()))
        by_spacing = sorted(remaining, key=lambda k: (pairs[k].cell, k))
        for raster_index in by_spacing:
            p = pairs[raster_index]
            items = [f for f in remaining[raster_index] if f.uid not in observed]
            if not items:
                continue
            with ExitStack() as stack:
                ground, surface = open_pair(p, stack)
                for f in items:
                    field = f.uid in focus or f.kind in FIELDS_KINDS and p.cell <= 2. and f.priority >= 3
                    result = measure(f, ground, surface, field, p.scale,
                                     trace=trace_features.get(f.uid))
                    if result is None:
                        continue
                    entry, peaks, patch = result
                    # Hold partial and sparse results in memory while better
                    # supported full-footprint or coarser pairs are checked.
                    quality = (entry[5] >= .90, entry[3] >= 4, p.cell <= 2.,
                               entry[-2], -p.cell)
                    past = seen.get(f.uid)
                    if past is None or quality > past[0]:
                        seen[f.uid] = (quality, raster_index, entry, peaks, patch)
                    if quality[0] and quality[1] and entry[4] >= 2:
                        observed.add(f.uid)
        for index in sorted({i for _, i, *_ in seen.values()}):
            pair = pairs[index]
            output.execute("INSERT INTO survey_pair VALUES (?,?,?,?,?,?,?)", (
                index, pair.family, pair.ground.name, pair.surface.name, pair.cell,
                pair.credit, json.dumps(pair_metadata(pair), ensure_ascii=False, sort_keys=True)
            ))
        for uid in sorted(seen):
            _, index, entry, peaks, patch = seen[uid]
            output.execute(
                "INSERT INTO observation VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                (entry[0], index, *entry[1:])
            )
            output.executemany("INSERT INTO peak VALUES (?,?,?,?,?,?,?,?,?,?)", (
                (uid, j, *evidence) for j, evidence in enumerate(peaks, 1)
            ))
            if patch is not None:
                output.execute("INSERT INTO field VALUES (?,?,?,?,?,?,?)", patch)
                stats["fields"] += 1
            stats["surveys"] += 1
            stats["peaks"] += len(peaks)
            stats[pairs[index].family] += 1
        output.commit()
        verdict = output.execute("PRAGMA quick_check").fetchone()[0]
        if verdict != "ok":
            raise RuntimeError(verdict)
    temp.replace(args.output)
    print(json.dumps(dict(stats), sort_keys=True), "seconds", round(time.monotonic() - started, 1), flush=True)


def sha256(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalogue", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--ea", type=Path, nargs="*", default=[])
    parser.add_argument("--ceh", type=Path)
    parser.add_argument("--wales", type=Path)
    parser.add_argument("--scotland", type=Path)
    args = parser.parse_args()
    build(args)


if __name__ == "__main__":
    main()
