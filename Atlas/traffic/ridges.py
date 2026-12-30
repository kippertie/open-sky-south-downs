"""Locate long steep faces for simulated ridge traffic from the pack's OS Terrain 50.

Requires NumPy and SciPy. The output is a small table of starting contours.
The simulator must still check the actual wind, slopes and surveyed obstacles.
Contains OS data © Crown copyright and database right 2026 (OGL v3.0).
"""
from pathlib import Path
import argparse
import json

import numpy as np
from scipy import ndimage


def slopes(path, region):
    with path.open('rb') as handle:
        if handle.read(8) != b'OSXCFAR1':
            raise ValueError('expected an XC Far.dtm')
        west, south, step, width, height = np.fromfile(handle, '<i4', 5)
    if step != 50 or west % 100 or south % 100:
        raise ValueError('expected the aligned OS Terrain 50 surface')
    west -= 502000
    south -= 108000
    original = np.memmap(path, '<i2', 'r', offset=28, shape=(height, width))
    dtm = original[::2, ::2].astype('f4') * .1
    keep = np.zeros(dtm.shape, 'u1')
    for east, north in json.loads(region.read_text()):
        i, j = (east - 502000 - west) // 100, (north - 108000 - south) // 100
        keep[j:j + 120, i:i + 120] = 1
    x = np.arange(dtm.shape[1])[None, :] * 100 + west
    y = np.arange(dtm.shape[0])[:, None] * 100 + south
    # Leave the original routes alone. Avoid outer edges and coasts.
    keep[(x >= -43900) & (x <= 67900) & (y >= -18000) & (y <= 46400)
         & ((x <= -11200) | (y <= 26000))] = 0
    keep = ndimage.minimum_filter(keep, 23)
    keep[ndimage.minimum_filter(dtm, 17) < 4.] = 0
    gy, gx = np.gradient(ndimage.gaussian_filter(dtm, 1.65), 100.)
    row, col = np.nonzero((np.hypot(gx, gy) >= .09) & (keep > 0))
    points = x[0, col], y[row, 0], gx[row, col], gy[row, col]
    return points, west, south, dtm


def peaks(points):
    # Search in axes parallel and perpendicular to an incoming wind.
    # Each station can follow a bend by one cell, with a small penalty.
    x, y, gx, gy = points
    du, dv = 250, 275
    for h in range(0, 360, 12):
        s, c = np.sin(np.deg2rad(h)), np.cos(np.deg2rad(h))
        grade = -gx * s - gy * c
        mask = grade > .080
        if not mask.any():
            continue
        X, Y = x[mask], y[mask]
        u = np.rint((X * c - Y * s) / du).astype('i')
        v = np.rint((X * s + Y * c) / dv).astype('i')
        u0, v0 = u.min(), v.min()
        u -= u0
        v -= v0
        raw = np.zeros((v.max() + 1, u.max() + 1), 'f4')
        np.maximum.at(raw, (v, u), np.minimum(.275, grade[mask]))
        best = np.maximum(raw, ndimage.maximum_filter1d(raw, 3, axis=0) * .9)
        # A moving window spans 5 km from the first sample to the last.
        mean = ndimage.uniform_filter1d(best, 21, axis=1, mode='constant')
        local = ndimage.maximum_filter(mean, size=(7, 15))
        for j, i in zip(*np.nonzero((mean > .102) & (local == mean))):
            a, b = (u0 + i) * du, (v0 + j) * dv
            yield round(float(mean[j, i]), 6), round(a * c + b * s), round(-a * s + b * c), h


def contour(x, y, h, west, south, dtm):
    # Follow the steepest sustained rise. Shift upwind by about 90 m
    # to allow for the slope seen at the height of a circling glider.
    s, c = np.sin(np.deg2rad(h)), np.cos(np.deg2rad(h))
    along = np.arange(-2500, 2501, 50)[:, None]
    off = np.arange(-420, 421, 30)[None, :]
    def level(delta):
        u = (x - west + along * c + (off + delta) * s) / 100.
        v = (y - south - along * s + (off + delta) * c) / 100.
        return ndimage.map_coordinates(dtm, [v, u], order=1)
    rise = .66 * (level(-210.) - level(210.)) + .18 * (level(-440.) - level(440.))
    score = ndimage.gaussian_filter1d(rise, 3, axis=0) - .00009 * off**2
    offset = 90. + off[0, np.argmax(score, axis=1)]
    smooth = ndimage.gaussian_filter1d(offset, 11., mode='nearest')
    return ','.join(map(str, np.rint(smooth[::10]).astype(int)))


def build(skyline, region, output):
    points, west, south, dtm = slopes(skyline, region)
    chosen = []
    data = []
    for score, x, y, h in sorted(peaks(points), reverse=True):
        if any(np.hypot(u - x, v - y) < 5600 for u, v in chosen):
            continue
        offsets = contour(x, y, h, west, south, dtm)
        chosen.append((x, y))
        data.append(f'    {{{x},{y},{h},{{{offsets}}}}},')
        if len(chosen) >= 100:
            break
    output.write_text("""#pragma once
// Generated from OS Terrain 50 by ridges.py. Contains OS data
// © Crown copyright and database right 2026. Local EN metres.
// Offsets measure metres upwind every 500 m along the face.
namespace neighbours {
struct FaceLine { int x,y,from,offset[11]; };
inline constexpr FaceLine slopes[]={
""" + '\n'.join(data) + '\n};\n}\n')
    print(len(chosen), 'candidate slopes')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('skyline', type=Path)
    p.add_argument('region', type=Path)
    p.add_argument('header', type=Path)
    args = p.parse_args()
    build(args.skyline, args.region, args.header)
