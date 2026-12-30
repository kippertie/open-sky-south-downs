"""Environment Agency 5 m samples on Open Sky's BNG XC grid.

Heights(path).read(west, south, width, height) accepts projected metres and
returns DTM, absolute first-return DSM and a boolean DTM validity mask. The
first pixel is 2.5 m east and north of the SW corner. Columns run eastward,
rows northward. NaN marks missing cells in each band independently. Always
mask both bands before subtracting ground to estimate canopy. Missing files
raise FileNotFoundError by default to protect the offline build. Set
allow_missing=True when explicitly filling missing patches from a second DEM.
Where an optional Welsh Government supplement exists, paired Welsh DSM and
DTM samples fill gaps in the EA survey. The returned surface over such gaps
is the Welsh DSM relative to its ground, referenced to the selected terrain.
"""
from pathlib import Path

import numpy as np
import rasterio
from rasterio.windows import Window

E0, N0 = 460000, 91800
STEP, RES, PAD = 6000, 5, 80
PX = (STEP + 2 * PAD) // RES
BANDS = ("dtm", "first")


def lower(x, y):
    return ((x - E0) // STEP * STEP + E0, (y - N0) // STEP * STEP + N0)


def path_for(root, band, east, north):
    return Path(root) / f"{band}-{east}-{north}.tif"


def check_grid(src, x, y):
    if (src.shape != (PX, PX) or src.count != 1 or src.dtypes != ("float32",)
        or src.crs is None or src.crs.to_epsg() != 27700
        or not src.transform.almost_equals(rasterio.Affine(RES, 0, x-PAD, 0, -RES, y+STEP+PAD), precision=1e-6)):
        raise ValueError(f"Unexpected 5 m WCS grid at {x},{y}: {src.profile}")


def valid(arr):
    # Includes deep inland quarries, below-datum floodplains, tidal flats, and high ground.
    return np.isfinite(arr) & (arr > -400) & (arr < 1500)


def blank_panel(record):
    # WCS uses both NoData and all-zero tiles beyond surveyed coasts.
    # Never mask individual zero elevations within a real survey.
    return record["minimum"] == record["maximum"] == 0. and record["valid"] == PX**2


def cuts(start, end, origin):
    # Use a single source whenever the region fits, including the overlap.
    candidate = (start + PAD - origin) // STEP * STEP + origin
    if end <= candidate+STEP+PAD:
        return [(candidate, start, end)]
    last = (end - PAD - 1 - origin) // STEP * STEP + origin
    return [(p, start if p == candidate else p, end if p == last else p+STEP)
            for p in range(candidate, last+STEP, STEP)]


class Heights:
    def __init__(self, root, allow_missing=False, supplements=True):
        self.root = Path(root)
        self.allow_missing = allow_missing
        self.supplements = supplements

    def _supplement(self, x, y, left, right, south, north, dem, first):
        folder = self.root / "wales"
        if not (folder / f"{x}-{y}.json").is_file():
            return
        window = Window((left-x+PAD)//RES, (y+STEP+PAD-north)//RES,
                        (right-left)//RES, (north-south)//RES)
        layers = []
        for kind in BANDS:
            with rasterio.open(path_for(folder, kind, x, y)) as src:
                check_grid(src, x, y)
                layers.append(src.read(1, window=window)[::-1])
        ground, surface = layers
        missing = ~np.isfinite(dem)
        terrain = missing & valid(ground)
        paired = (missing | ~np.isfinite(first)) & valid(ground) & valid(surface)
        dem[terrain] = ground[terrain]
        first[paired] = dem[paired] + (surface[paired] - ground[paired])

    def read(self, x, y, width, height):
        if width <= 0 or height <= 0 or any(n % RES != 0 for n in (x, y, width, height)):
            raise ValueError("Expected 5 m aligned bounds and positive dimensions")
        x, y, width, height = map(int, (x, y, width, height))
        a, b = [np.full((height//RES, width//RES), np.nan, np.float32) for _ in BANDS]
        for xx, left, right in cuts(x, x+width, E0):
            for yy, south, north in cuts(y, y+height, N0):
                dst = np.s_[(south-y)//RES:(north-y)//RES, (left-x)//RES:(right-x)//RES]
                for kind, grid in zip(BANDS, (a, b)):
                    path = path_for(self.root, kind, xx, yy)
                    if not path.is_file():
                        # A small query straddling a border may also fit a
                        # neighbouring block that has already been acquired.
                        alts = ((ax, ay) for ax in (xx, xx-STEP) for ay in (yy, yy-STEP)
                                if right <= ax+STEP+PAD and north <= ay+STEP+PAD
                                and left >= ax-PAD and south >= ay-PAD
                                and path_for(self.root, kind, ax, ay).is_file())
                        coords = next(alts, None)
                        if coords is None:
                            if self.allow_missing:
                                continue
                            raise FileNotFoundError(path)
                        sx, sy = coords
                        path = path_for(self.root, kind, sx, sy)
                    else:
                        sx, sy = xx, yy
                    slab = Window((left-sx+PAD)//RES, (sy+STEP+PAD-north)//RES,
                                  (right-left)//RES, (north-south)//RES)
                    with rasterio.open(path) as src:
                        check_grid(src, sx, sy)
                        values = src.read(1, window=slab)
                        ok = valid(values)
                        if src.nodata is not None:
                            ok &= values != src.nodata
                        if not values.any() and (values.size == PX**2 or not src.read(1).any()):
                            ok.fill(False)
                        values[~ok] = np.nan
                        grid[dst] = values[::-1]
                if self.supplements:
                    self._supplement(xx, yy, left, right, south, north, a[dst], b[dst])
        return a, b, np.isfinite(a)
