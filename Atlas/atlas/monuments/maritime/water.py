"""Screen maritime candidate footprints against licensed OS water polygons."""

from __future__ import annotations

from dataclasses import dataclass
from functools import lru_cache
import math

import numpy as np
from pyogrio.raw import read as read_shapes
import shapely as sh


WATER_CREDIT = "Contains OS data © Crown copyright and database right 2026. Open Government Licence v3.0."
WATER_URL = "https://osdatahub.os.uk/downloads/open/OpenMapLocal"
TIDAL = "TidalWater"
FORESHORE = "Foreshore"
FRESH = "SurfaceWater_Area"
SQUARE = 3000
MARGIN = 155.
FORESHORE_MARGIN = 1.65


def polygon_parts(geometry):
    if geometry.geom_type == "Polygon":
        yield geometry
    elif geometry.geom_type in ("MultiPolygon", "GeometryCollection"):
        for part in geometry.geoms:
            yield from polygon_parts(part)


def bng_square(east, north):
    e, n = math.floor(east / 100000.), math.floor(north / 100000.)
    if e < 0 or e > 6 or n < 0 or n > 12:
        return None
    a = (19 - n) - (19 - n) % 5 + (e + 10) // 5
    b = (19 - n) * 5 % 25 + e % 5
    return chr(65 + a + int(a >= 8)) + chr(65 + b + int(b >= 8))


def sheets(bounds):
    x0, y0, x1, y1 = (math.floor(v / 100000.) for v in bounds)
    return sorted({s for e in range(x0, x1 + 1) for n in range(y0, y1 + 1)
                   if (s := bng_square(e * 100000., n * 100000.))})


@dataclass(frozen=True)
class Support:
    kind: str
    source: str
    boundary_clearance_m: float
    foreshore_clearance_m: float | None


@dataclass
class Window:
    tidal: object
    fresh: object
    foreshore: object
    retained: object
    sheets: tuple
    bounds: tuple


class Water:
    def __init__(self, vector):
        self.vector = vector

    @lru_cache(maxsize=18)
    def _sheet(self, label, family):
        path = self.vector / f"{label}_{family}.shp"
        if not path.is_file():
            return np.empty(0, dtype=object), sh.STRtree([])
        meta, _, raw, _ = read_shapes(path, columns=[])
        if meta["crs"] != "EPSG:27700":
            raise ValueError(f"Unexpected projection in {path}")
        polys = sh.from_wkb(raw, on_invalid="ignore")
        ok = ~sh.is_missing(polys) & ~sh.is_empty(polys)
        polys = polys[ok]
        fix = ~sh.is_valid(polys)
        if np.any(fix):
            polys[fix] = sh.make_valid(polys[fix])
        return polys, sh.STRtree(polys)

    def _rasterless(self, rectangle, labels, family):
        parts = []
        for label in labels:
            shapes, index = self._sheet(label, family)
            for j in index.query(rectangle, predicate="intersects"):
                clipped = sh.intersection(shapes[j], rectangle, grid_size=.1)
                parts.extend(polygon for polygon in polygon_parts(clipped) if polygon.area > .015)
        return sh.union_all(parts, grid_size=.1)

    @lru_cache(maxsize=96)
    def _tile(self, e, n):
        bounds = (e - MARGIN, n - MARGIN, e + SQUARE + MARGIN, n + SQUARE + MARGIN)
        box = sh.box(*bounds)
        labels = tuple(sheets(bounds))
        tidal, fresh, shore = (self._rasterless(box, labels, family) for family in (TIDAL, FRESH, FORESHORE))
        drying = sh.buffer(shore, FORESHORE_MARGIN, quad_segs=3)
        tidal = tidal.difference(drying)
        fresh = fresh.difference(drying)
        retained = sh.union_all([tidal, fresh])
        if not retained.is_empty:
            for g in (tidal, fresh, retained):
                sh.prepare(g)
        return Window(tidal, fresh, shore, retained, labels, bounds)

    def local(self, x, y):
        return self._tile(math.floor(x / SQUARE) * SQUARE, math.floor(y / SQUARE) * SQUARE)

    def under(self, shape, guard=.78):
        """Require continuous wet evidence under the complete guarded hull."""
        if shape.is_empty or not shape.is_valid or shape.area <= 0.:
            return None
        point = shape.centroid
        water = self.local(point.x, point.y)
        hull = shape.buffer(guard, quad_segs=4) if guard else shape
        if not water.retained.covers(hull):
            return None
        if water.tidal.covers(hull):
            kind, field, evidence = "tidal_water", water.tidal, TIDAL
        elif water.fresh.covers(hull):
            kind, field, evidence = "inland_surface_water", water.fresh, FRESH
        else:
            # A split between the two OS classes should not assign a
            # speculative tidal behaviour to an individual small craft.
            return None
        clearance = field.boundary.distance(shape)
        shore = water.foreshore.distance(shape) if not water.foreshore.is_empty else None
        if clearance + .005 < guard or (shore is not None and shore < FORESHORE_MARGIN + guard - .02):
            return None
        return Support(kind, evidence, round(clearance, 3), round(shore, 3) if shore is not None else None)

    def describe(self, g):
        """Return measured wetted fractions and guard context for source features."""
        if g.is_empty:
            return None, None, None, None
        a = g.representative_point()
        win = self.local(a.x, a.y)
        shape = g if sh.box(*win.bounds).covers(g) else g.intersection(sh.box(*win.bounds))
        if shape.is_empty or win.retained.is_empty:
            # Distinguish an absent near-water match from unknown values
            # beyond mapped OpenMap coverage.
            return None, None, None, None
        fraction_scale = shape.area or shape.length
        if not fraction_scale:
            value = 1. if win.retained.covers(shape) else 0.
            on_foreshore = 1. if win.foreshore.covers(shape) else 0.
        else:
            wet = shape.intersection(win.retained)
            shore = shape.intersection(win.foreshore)
            value = (wet.area if shape.area else wet.length) / fraction_scale
            on_foreshore = (shore.area if shape.area else shore.length) / fraction_scale
        tidal = win.tidal.distance(shape) if not win.tidal.is_empty else math.inf
        fresh = win.fresh.distance(shape) if not win.fresh.is_empty else math.inf
        kind = "tidal_water" if tidal <= fresh else "inland_surface_water"
        return round(min(1., value), 3), round(min(1., on_foreshore), 3), round(min(tidal, fresh), 3), kind
