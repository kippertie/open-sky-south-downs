"""Check packed club triangles, contact placement and the simulator limits."""

import math
import mmap
import struct

import numpy as np
import shapely as sh

from ..fabric import quad
from ..model import ROOF, SOLID, TREE, form, origin, row


POINT = np.dtype([("xy", "<i2", (2,)), ("z", "<u2"), ("style", "V8")])
HEADER = struct.Struct("<8s4I")


def check_index(path, runway_clearances):
    guards = [(name, geometry) for name, geometry in runway_clearances if not geometry.is_empty]
    labels = [name for name, _ in guards]
    geometry = [g for _, g in guards]
    index = sh.STRtree(geometry)
    solved = {"unique_solid_forms": 0, "unique_roof_and_vegetation_forms": 0,
              "unique_vegetation_only_forms": 0, "max_close_triangles_in_page": 0,
              "max_persistent_triangles_in_page": 0}
    seen = set()
    with path.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as raw:
        magic, pages, count, _total, stride = HEADER.unpack_from(raw)
        if magic != b"OSPLCE01" or stride != POINT.itemsize:
            raise ValueError("Unexpected airfield index header or vertex layout")
        forms_begin = HEADER.size + row.size * pages
        points_begin = forms_begin + count * form.size
        for i in range(count):
            at = forms_begin + i * form.size
            key = raw[at:at + form.size]
            if key in seen:
                continue
            seen.add(key)
            x, y, c, s, half_l, half_w, lo, hi, flags = form.unpack(key)
            if not (.999 < c * c + s * s < 1.001 and lo > -400 and hi < 2200 and
                    abs(x) < 600000 and abs(y) < 1200000):
                raise ValueError(f"Invalid contact form {i}")
            if flags == (ROOF | TREE):
                solved["unique_roof_and_vegetation_forms"] += 1
            elif flags == TREE:
                solved["unique_vegetation_only_forms"] += 1
            elif flags == SOLID:
                solved["unique_solid_forms"] += 1
                xy = (x + 502000, y + 108000)
                shape = sh.Polygon(quad(xy, math.atan2(s, c), 2. * half_l, 2. * half_w))
                for j in index.query(shape, predicate="intersects"):
                    if shape.intersection(geometry[j]).area > .075:
                        raise ValueError(f"Solid contact inside {labels[j]} landing clearance at {xy}")
            else:
                raise ValueError(f"Unsupported airfield mask flags {flags}")
        for i in range(pages):
            key, start, a, b, c, _first_form, _forms = row.unpack_from(raw, HEADER.size + row.size * i)
            solved["max_persistent_triangles_in_page"] = max(solved["max_persistent_triangles_in_page"], a // 3)
            solved["max_close_triangles_in_page"] = max(solved["max_close_triangles_in_page"], c // 3)
            if a + b + c == 0:
                continue
            v = np.frombuffer(raw, dtype=POINT, count=a + b + c, offset=points_begin + start * stride)
            packed = np.stack((v["xy"][:, 0], v["xy"][:, 1], v["z"]), axis=-1).astype(np.int64).reshape(-1, 3, 3)
            turns = np.cross(packed[:, 1, :] - packed[:, 0, :], packed[:, 2, :] - packed[:, 0, :])
            if not np.all(np.any(turns != 0, axis=1)):
                raise ValueError(f"Degenerate packed triangle in airfield page {key}")
            east, north = origin(key)
            w, s = np.min(v["xy"], axis=0) * .025 + (east, north)
            e, n = np.max(v["xy"], axis=0) * .025 + (east, north)
            if not (64000. < w <= e < 712000. and -4200. < s <= n < 1015750.):
                raise ValueError(f"Airfield vertices outside Atlas coverage in page {key}")
            del v
    return solved
