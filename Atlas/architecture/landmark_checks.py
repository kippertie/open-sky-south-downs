"""Verify the 1 m landmark crops against the mapped and modelled towers."""
from pathlib import Path
import argparse
import csv
import hashlib
import json
import math
import numpy as np
import rasterio as rio
import shapely as sh
from landmarks import IDS

SITES = ('salisbury', 'lincoln', 'ely', 'lichfield', 'gloucester', 'winchester',
         'worcester', 'wells', 'bath', 'hereford', 'exeter', 'tewkesbury')


def band(folder, name, label):
    path = folder / f'{name}-{label}.tif'
    meta = json.loads(path.with_suffix('.json').read_text())
    assert meta['band'] == label and meta['name'] == name
    assert hashlib.sha256(path.read_bytes()).hexdigest() == meta['sha256']
    west, south, east, north = meta['bounds']
    with rio.open(path) as ds:
        assert ds.crs.to_epsg() == 27700 and ds.count == 1
        assert ds.transform.almost_equals(rio.Affine(1, 0, west, 0, -1, north))
        assert ds.shape == (north-south, east-west)
        values = ds.read(1, masked=True).astype('float32').filled(np.nan)
    return values, meta


def measure(folder, name, sites, candidates):
    uid = IDS[name]
    outline = sh.from_wkt(candidates[uid][2])
    first, a = band(folder, name, 'first')
    terrain, b = band(folder, name, 'dtm')
    assert a['bounds'] == b['bounds']
    west, south, east, north = a['bounds']
    x, y = np.meshgrid(np.arange(west, east)+.5, np.arange(north, south, -1)-.5)
    height = first-terrain
    valid = np.isfinite(height) & (height > -5.) & (height < 150.)
    within = sh.contains_xy(outline, x, y)
    assert within.any() and (within & valid).sum() > .96*within.sum()
    summit = np.unravel_index(np.argmax(np.where(within & valid, height, -np.inf)), height.shape)
    E, N = float(x[summit]), float(y[summit])
    peak = float(height[summit])
    towers = [row for row in sites if row['osm'] == uid and row['role'] in ('belfry', 'spire')]
    assert towers, f'No tower at {name}'
    tower = min(towers, key=lambda row: math.hypot(E-float(row['e']), N-float(row['n'])))
    e, n = float(tower['e']), float(tower['n'])
    c, s = math.cos(float(tower['angle_rad'])), math.sin(float(tower['angle_rad']))
    du, dv = c*(E-e)+s*(N-n), c*(N-n)-s*(E-e)
    l, w = float(tower['length']), float(tower['width'])
    # The highest return may be on a corner pinnacle, away from the
    # crossing axis. Compare to the full tower footprint, allowing one cell.
    assert abs(du) <= .5*l+1. and abs(dv) <= .5*w+1., (name, du, dv, l, w)
    top = float(tower['top'])
    assert abs(top-peak) < max(8., .13*top), (name, peak, top)
    return [name, uid, west, south, east, north, E, N, round(peak, 2), e, n, l, w,
            top, round(peak-top, 2), a['sha256'], b['sha256']]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('candidates', 'fine', 'architecture_csv', 'report_csv'):
        p.add_argument(key, type=Path)
    p.add_argument('sites', nargs='*', default=SITES)
    args = p.parse_args()
    candidates = json.loads(args.candidates.read_text())
    with args.architecture_csv.open(newline='') as f:
        sites = list(csv.DictReader(f))
    results = [measure(args.fine, name, sites, candidates) for name in args.sites]
    with args.report_csv.open('w', newline='') as f:
        out = csv.writer(f)
        out.writerow(('site','osm','west','south','east','north','peak_e','peak_n','peak_agl_m',
                      'tower_e','tower_n','length_m','width_m','top_agl_m','peak_minus_top_m',
                      'first_sha256','dtm_sha256'))
        out.writerows(results)
    print('Checked', len(results), 'surveyed landmarks')


if __name__ == '__main__':
    main()
