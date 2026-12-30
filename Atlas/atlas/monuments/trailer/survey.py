"""Open small, aligned local windows of existing native paired elevation data."""

from __future__ import annotations

from collections import OrderedDict, defaultdict
from contextlib import ExitStack
from dataclasses import dataclass
from functools import cached_property
import json
from math import ceil, floor
from pathlib import Path

import numpy as np
import rasterio as rio
from rasterio.warp import reproject, Resampling
from rasterio.windows import Window, from_bounds
import shapely as sh


CEH = "https://doi.org/10.5285/34443359-64c0-4909-9f27-bb5d47f1153f"
WALES = "https://datamap.gov.wales/maps/lidar-data-download/"
SCOTLAND = "https://registry.opendata.aws/scottish-lidar/"
EA = "https://environment.data.gov.uk/DefraDataDownload/?Mode=survey"


@dataclass(frozen=True)
class Pair:
    source: str
    date: str
    catalogue: str
    ground: Path
    surface: Path
    bounds: tuple
    scale: float


@dataclass
class Patch:
    pair: Pair
    ground: np.ndarray
    canopy: np.ndarray
    transform: object
    bounds: tuple

    def sample_points(self, ij):
        rows, cols = np.asarray(ij).T
        e = self.transform.c + self.transform.a * (cols + .5)
        n = self.transform.f + self.transform.e * (rows + .5)
        return np.column_stack((e, n))

    @property
    def spacing(self):
        return max(abs(self.transform.a), abs(self.transform.e))

    def cells(self, e, n):
        return ((n - self.transform.f) / self.transform.e - .5, (e - self.transform.c) / self.transform.a - .5)

    @cached_property
    def interpolated_cloud(self):
        return np.where(np.isfinite(self.canopy), self.canopy, -6.)

    def describe(self):
        return {
            "source": self.pair.source, "catalogue": self.pair.catalogue, "session": self.pair.date,
            "source_files": [self.pair.ground.name, self.pair.surface.name], "cell_m": round(self.spacing, 6),
        }


def crop_bounds(ground, surface):
    a, b = ground, surface
    result = (max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3]))
    return result if result[0] < result[2] and result[1] < result[3] else None


def inspect(base, top, family, date, catalogue, scale=1.):
    if not base.is_file() or not top.is_file():
        return None
    with rio.open(base) as g, rio.open(top) as s:
        if g.crs.to_epsg() != 27700 or s.crs.to_epsg() != 27700 or max(*g.res, *s.res) > 1.16:
            return None
        common = crop_bounds(g.bounds, s.bounds)
    if common is None:
        return None
    return Pair(family, date, catalogue, base, top, common, scale)


def scottish_pairs(root):
    path = root / "footprints.json"
    if not path.is_file():
        return
    by_tile = defaultdict(dict)
    for item in json.loads(path.read_text()):
        if float(item["metre"]) > 1.16 or not item.get("path", "").startswith(("native/", "native-infill/")):
            continue
        file = root / item["path"]
        if item["kind"] in ("dtm", "dsm") and file.is_file():
            tile = Path(item["key"]).name.split("_", 1)[0]
            by_tile[(item["dataset"], tile, item["metre"])][item["kind"]] = (file, item)
    for (dataset, tile, _), record in sorted(by_tile.items()):
        if len(record) != 2:
            continue
        a, g = record["dtm"]
        b, s = record["dsm"]
        common = crop_bounds(g["bounds"], s["bounds"])
        if common is not None:
            yield Pair("Scottish LiDAR " + dataset, tile, SCOTLAND, a, b, common, 1.)


def candidates(cache):
    exposed = [
        inspect(cache / "ceh" / "dtm.tif", cache / "ceh" / "dsm.tif",
                "UKCEH merged 1 m LiDAR", "EIDC 2026 release", CEH, .001),
        inspect(cache / "wales" / "wales_dtm.tif", cache / "wales" / "wales_dsm.tif",
                "DataMapWales national 1 m LiDAR", "national collection", WALES),
    ]
    result = [pair for pair in exposed if pair is not None]
    result.extend(scottish_pairs(cache / "scotland"))
    for path in sorted((cache / "elevation").glob("*-dtm.tif")):
        top = path.with_name(path.name.replace("-dtm.tif", "-first.tif"))
        pair = inspect(path, top, "Environment Agency local LiDAR", "local paired survey", EA)
        if pair is not None:
            result.append(pair)
    return result


def windows(dataset, bounds):
    window = from_bounds(*bounds, transform=dataset.transform)
    x0 = max(0, floor(window.col_off + 1e-6))
    y0 = max(0, floor(window.row_off + 1e-6))
    x1 = min(dataset.width, ceil(window.col_off + window.width - 1e-6))
    y1 = min(dataset.height, ceil(window.row_off + window.height - 1e-6))
    if x0 < x1 and y0 < y1:
        return Window(x0, y0, x1 - x0, y1 - y0)


class Surveys:
    def __init__(self, cache):
        self.pairs = candidates(cache)
        self.areas = [sh.box(*p.bounds) for p in self.pairs]
        self.index = sh.STRtree(self.areas)
        self.datasets = OrderedDict()

    def __enter__(self):
        self.stack = ExitStack()
        self.stack.enter_context(rio.Env(GDAL_CACHEMAX=92000000))
        return self

    def __exit__(self, *args):
        for ds in self.datasets.values():
            ds.close()
        return self.stack.__exit__(*args)

    def reader(self, path):
        if path in self.datasets:
            self.datasets.move_to_end(path)
            return self.datasets[path]
        if len(self.datasets) >= 15:
            _, ds = self.datasets.popitem(last=False)
            ds.close()
        ds = rio.open(path, sharing=False)
        self.datasets[path] = ds
        return ds

    def patch(self, pair, bounds):
        common = crop_bounds(pair.bounds, bounds)
        if common is None:
            return None
        terrain, surface = self.reader(pair.ground), self.reader(pair.surface)
        ws = windows(surface, common)
        if ws is None or ws.width * ws.height > 2e6:
            return None
        transform = surface.window_transform(ws)
        wb = rio.windows.bounds(ws, surface.transform)
        wg = windows(terrain, wb)
        if wg is None:
            return None
        s = surface.read(1, window=ws, out_dtype=np.float32, masked=True).filled(np.nan) * pair.scale
        if not np.any(np.isfinite(s)):
            return None
        g = terrain.read(1, window=wg, out_dtype=np.float32, masked=True).filled(np.nan) * pair.scale
        source_transform = terrain.window_transform(wg)
        if g.shape != s.shape or not np.allclose(tuple(source_transform), tuple(transform), atol=1e-5, rtol=0.):
            warped = np.full(s.shape, np.nan, np.float32)
            reproject(g, warped, src_transform=source_transform, dst_transform=transform, src_crs=terrain.crs,
                      dst_crs=surface.crs, resampling=Resampling.bilinear, src_nodata=np.nan, dst_nodata=np.nan)
            g = warped
        z = s - g
        usable = np.isfinite(z) & (g > -70.) & (g < 1600.) & (z > -2.0) & (z < 100.)
        if usable.sum() < 500:
            return None
        z[~usable] = np.nan
        g[~usable] = np.nan
        return Patch(pair, g, z, transform, wb)

    def iter_patches(self, bounds):
        box = sh.box(*bounds)
        hits = sorted(self.index.query(box, predicate="intersects"),
                      key=lambda i: (-box.intersection(self.areas[i]).area, i))
        for i in hits:
            patch = self.patch(self.pairs[i], bounds)
            if patch is not None:
                yield patch
