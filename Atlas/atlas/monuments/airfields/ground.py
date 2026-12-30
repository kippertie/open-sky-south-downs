"""Read the ground already selected for Atlas, including its native page edges."""

from functools import lru_cache
import math
from pathlib import Path
import struct
import zlib

import numpy as np

from ..land import block, height as coarse_height, heights


HEADER = struct.Struct("<8sii400I")
NATIVE_SIDE = 601
PAYLOAD_SIZE = 2 * NATIVE_SIDE ** 2 + 600 ** 2
CORE = (502000, 108000, 526000, 117000)


def in_core(x, y):
    return CORE[0] <= x < CORE[2] and CORE[1] <= y < CORE[3]


def cell_floor(x, y, step=600):
    return (math.floor((x - 64000) / step) * step + 64000,
            math.floor((y + 4200) / step) * step - 4200)


class Ground:
    def __init__(self, native_roots):
        self.native_roots = tuple(Path(p) for p in native_roots)

    @lru_cache(maxsize=512)
    def directory(self, x, y):
        for directory in self.native_roots:
            file = directory / f"{x}_{y}.fine"
            if not file.is_file():
                continue
            with file.open("rb") as stream:
                header = stream.read(HEADER.size)
            if len(header) != HEADER.size:
                continue
            magic, west, south, *sizes = HEADER.unpack(header)
            if (magic, west, south) != (b"OSNATV01", x, y) or sum(sizes) + HEADER.size != file.stat().st_size:
                raise ValueError(f"Invalid native relief directory: {file}")
            offsets = np.r_[HEADER.size, HEADER.size + np.cumsum(sizes)]
            return file, sizes, offsets
        return None

    def page_owner(self, x, y):
        if in_core(x, y):
            return None
        a, b = block(x, y)
        entry = self.directory(a, b)
        part = (x - a) // 600 + 20 * ((y - b) // 600)
        if entry and entry[1][part]:
            return entry, part
        return None

    @lru_cache(maxsize=42)
    def page(self, x, y):
        owner = self.page_owner(x, y)
        if owner is None:
            return None
        (file, sizes, offsets), part = owner
        with file.open("rb") as stream:
            stream.seek(int(offsets[part]))
            raw = zlib.decompress(stream.read(sizes[part]))
        if len(raw) != PAYLOAD_SIZE:
            raise ValueError(f"Invalid native relief page payload: {file}")
        data = np.frombuffer(raw, dtype="<u2", count=NATIVE_SIDE ** 2).reshape(NATIVE_SIDE, NATIVE_SIDE)
        return data.cumsum(1, dtype="<u2")

    @lru_cache(maxsize=2048)
    def links(self, x, y):
        return tuple(bool(self.page_owner(x + dx, y + dy)) for dx, dy in (
            (-600, 0), (600, 0), (0, -600), (0, 600),
            (-600, -600), (600, -600), (-600, 600), (600, 600),
        ))

    def has_node_ground(self, x, y):
        """True if either authoritative terrain representation is locally available."""
        return bool(self.page_owner(*cell_floor(x, y))) or heights(*block(x, y))[1] == 10.

    def labelled(self, x, y):
        """Return the near ground height and the editable cache's evidence level."""
        page_x, page_y = cell_floor(x, y)
        base = coarse_height(x, y)
        grid = self.page(page_x, page_y)
        if grid is None:
            _, spacing, _ = heights(*block(x, y))
            return base, "atlas_10m" if spacing == 10. else "preliminary_5m_or_terrain50"
        u = float(x - page_x)
        v = float(y - page_y)
        west, south = u, v
        east, north = 600. - u, 600. - v
        rims = west, east, south, north, max(west, south), max(east, south), max(west, north), max(east, north)
        rim = min((22., *(d for d, known in zip(rims, self.links(page_x, page_y)) if not known)))
        if rim <= 0.:
            return base, "native_seam"
        i, j = min(599, int(u)), min(599, int(v))
        values = grid[j:j + 2, i:i + 2]
        if not np.all(values):
            if not np.any(values):
                return base, "native_void"
            q = np.where(values, values * .025 - 100., base)
        else:
            q = values * .025 - 100.
        a, b = u - i, v - j
        measured = (1. - b) * ((1. - a) * q[0, 0] + a * q[0, 1]) + b * ((1. - a) * q[1, 0] + a * q[1, 1])
        w = rim / 22.
        return float(base + (measured - base) * w * w * (3. - 2. * w)), "native" if rim >= 22. else "native_seam"

    @lru_cache(maxsize=155000)
    def height(self, x, y):
        return self.labelled(x, y)[0]

    @lru_cache(maxsize=100000)
    def mesh(self, x, y):
        """Interpolate on the same diagonal as a close Atlas terrain patch."""
        page_x, page_y = cell_floor(x, y)
        native = bool(self.page_owner(page_x, page_y))
        step = 2.5 if native else 10.
        ox = page_x + math.floor((x - page_x) / step) * step
        oy = page_y + math.floor((y - page_y) / step) * step
        u, v = (x - ox) / step, (y - oy) / step
        a, b, c, d = (self.node(e, n, page_x, page_y, native) for e, n in
                      ((ox, oy), (ox + step, oy), (ox, oy + step), (ox + step, oy + step)))
        if u + v <= 1.:
            return a + u * (b - a) + v * (c - a)
        return d + (1. - u) * (c - d) + (1. - v) * (b - d)

    def node(self, x, y, page_x, page_y, native):
        if native and x in (page_x, page_x + 600):
            direction = 0 if x == page_x else 1
            step = 5. if self.links(page_x, page_y)[direction] else 10.
            lower = page_y + math.floor((y - page_y) / step) * step
            if lower < y:
                fraction = (y - lower) / step
                return (1. - fraction) * self.height(x, lower) + fraction * self.height(x, lower + step)
        if native and y in (page_y, page_y + 600):
            direction = 2 if y == page_y else 3
            step = 5. if self.links(page_x, page_y)[direction] else 10.
            lower = page_x + math.floor((x - page_x) / step) * step
            if lower < x:
                fraction = (x - lower) / step
                return (1. - fraction) * self.height(lower, y) + fraction * self.height(lower + step, y)
        return self.height(x, y)
