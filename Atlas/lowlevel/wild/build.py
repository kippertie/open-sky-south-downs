"""Bake 5 m woodland and parcel evidence plus decimetre hedge stations.
Use previously indexed BNG cartography. No network, imagery or absolute paths.
"""
from collections import defaultdict, Counter
import argparse
import csv
from pathlib import Path
import re
import struct
import sys
import zlib

import numpy as np
import shapely as sh
from rasterio.features import rasterize
from affine import Affine

WOOD, MEADOW, FIELD, RIM, MANAGED, KEEP = 1, 2, 4, 8, 16, 32
PAD = 20
SHAPE = ((12000 + PAD * 2) // 5,) * 2


def sources(directory, x, y):
    seen = set()
    layers = defaultdict(list)
    take = {20, 21, 22, 31, 32, 33, 34, 35, 37, 40, 41, 42, 43, 44, 45, 46, 50, 70}
    for path in sorted(directory.glob(f'*/{x}_{y}.z')):
        if path.parent.name.endswith('.new'):
            continue
        osm = path.parent.name.startswith('osm_')
        with path.open('rb') as src:
            while header := src.read(4):
                buf = zlib.decompress(src.read(struct.unpack('<I', header)[0]))
                off = 0
                while off < len(buf):
                    ident, kind, flags, width, count = struct.unpack_from('<qBBfI', buf, off)
                    off += 18
                    if kind in take and (not osm or (kind, ident) not in seen):
                        layers[kind].append((buf[off:off + count], width))
                        if osm:
                            seen.add((kind, ident))
                    off += count
                assert off == len(buf)
    for kind, entries in layers.items():
        wkb, widths = zip(*entries)
        shapes = sh.from_wkb(wkb)
        if kind > 22:
            broken = ~sh.is_valid(shapes)
            if broken.any():
                shapes[broken] = sh.buffer(shapes[broken], 0.)
            shapes = shapes[sh.area(shapes) >= 1.]
        elif kind != 20:
            default = 18 if kind == 22 else 8
            half = np.where(np.asarray(widths) > 2., np.minimum(widths, 160.) * .5, default)
            shapes = sh.buffer(shapes, half + (25 if kind == 22 else 7), quad_segs=2)
        layers[kind] = shapes
    return layers


def protected(resources, openings, landmarks):
    keep = [sh.Point(412246, 142194).buffer(118), sh.Point(410260, 169940).buffer(265)]
    if landmarks:
        # Keep the cut chalk and the sarsens clear, including the long figures
        # on the flanks of otherwise ideal open downland.
        header = landmarks.read_text().split('Mark marks[]={', 1)[1].split('};', 1)[0]
        figures = re.findall(r'[{](\d+),(\d+),\d+,\d+,\d+,Chalk[}]', header)
        assert len(figures) >= 27
        keep.extend(sh.Point(int(e), int(n)).buffer(131., quad_segs=6) for e, n in figures)
    with (resources / 'XC' / 'Airfields.tsv').open() as src:
        for row in csv.reader(src, delimiter='\t'):
            kind, a, b, c, d, width, _ = map(float, row)
            p = (a + 502000, b + 108000)
            if kind:
                end = (c + 502000, d + 108000)
                keep.append(sh.LineString([p, end]).buffer(width * .5 + 26, quad_segs=3))
            else:
                keep.append(sh.Point(p).buffer(12, quad_segs=2))
    with (resources / 'XC' / 'Aerodromes.tsv').open() as src:
        for row in csv.reader(src, delimiter='\t'):
            keep.append(sh.Point(float(row[0]) + 502000, float(row[1]) + 108000).buffer(115, quad_segs=4))
    if openings:
        with openings.open() as src:
            rows = [(float(r['e']), float(r['n']), float(r['radius'])) for r in csv.DictReader(src)]
        if rows:
            e, n, r = np.array(rows).T
            assert np.isfinite(e+n+r).all() and (r > 0.).all()
            # all_touched=True below reserves the whole cell at a gate.
            keep.extend(sh.buffer(sh.points(e, n), r + .85, quad_segs=2))
        print(len(rows), 'protected gate or crossing stations', flush=True)
    return sh.STRtree(keep)


def bitmap(layers, x, y, keep, flora):
    transform = Affine(5, 0, x - PAD, 0, 5, y - PAD)
    def paint(g, dtype='uint8', values=False, touch=False):
        if not len(g):
            return np.zeros(SHAPE, dtype)
        data = zip(g, range(1, len(g) + 1)) if values else g
        return rasterize(data, out_shape=SHAPE, transform=transform, all_touched=touch, dtype=dtype)
    def joined(*types):
        return [p for kind in types for p in layers.get(kind, ())]
    out = paint(layers.get(70, ())) * WOOD
    out |= MEADOW * paint(layers.get(32, ()))
    # Give the surveyed and segmented parcel boundaries separate chances.
    # A large generic farmland polygon must not swallow all its headlands.
    for kinds in ((50,), (33, 32)):
        parcels = paint(joined(*kinds), 'int32', values=True)
        edges = np.zeros_like(out)
        edges[1:, :] |= parcels[1:, :] != parcels[:-1, :]
        edges[:, 1:] |= parcels[:, 1:] != parcels[:, :-1]
        out |= (parcels > 0).astype('u1') * FIELD
        out |= edges * RIM
    out |= MANAGED * paint(joined(31, 34, 35, 37))
    box = sh.box(x - PAD, y - PAD, x + 12000 + PAD, y + 12000 + PAD)
    if flora:
        tree, kinds = flora
        keys = tree.query(box)
        for bit in (64, 128):
            out |= bit * paint(tree.geometries[keys[(kinds[keys] & bit) != 0]])
    no = joined(21, 22, 40, 41, 42, 43, 44, 45, 46)
    no.extend(keep.geometries[keep.query(box)])
    out |= KEEP * paint(no, touch=True)
    return out


def stations(g, x, y, out, lookup, tally):
    """Space stations on the complete way. Divide them between pages last."""
    if not len(g):
        return {}
    lines = sh.get_parts(g)
    pairs, ids = sh.get_coordinates(lines, return_index=True)
    if len(pairs) < 2:
        return {}
    delta = np.diff(pairs, axis=0)
    length = np.hypot(delta[:, 0], delta[:, 1])
    use = (ids[:-1] == ids[1:]) & (length > .47)
    start, delta, length = pairs[:-1][use], delta[use], length[use]
    tally['source_segments'] += len(length)
    # Include both endpoints only through the adjacent segments' stations.
    num = np.maximum(1, np.rint(length / 1.64).astype(int))
    index = np.repeat(np.arange(len(length)), num)
    t = (np.arange(len(index)) - np.cumsum(num)[index] + num[index] + .5) / num[index]
    xy = start[index] + t[:, None] * delta[index]
    xy = np.rint((xy - [x, y]) * 10.).astype(np.int64)
    inside = (xy.min(1) >= 0) & (xy.max(1) < 120000)
    xy, index = xy[inside], index[inside]
    keep = (out[xy[:, 1] // 50 + PAD//5, xy[:, 0] // 50 + PAD//5] & KEEP) == 0
    xy, index = xy[keep], index[keep]
    page_ids = lookup[xy[:, 1] // 6000, xy[:, 0] // 6000]
    angle = np.arctan2(delta[index, 1], delta[index, 0])
    angle = np.rint(angle * (64 / np.pi)).astype(int) & 63
    a = xy[:, 0] % 6000 | ((angle & 7) << 13)
    b = xy[:, 1] % 6000 | ((angle >> 3) << 13)
    order = np.argsort(page_ids, kind='stable')
    ids, first, sizes = np.unique(page_ids[order], return_index=True, return_counts=True)
    payload = np.column_stack((a, b))[order].astype('<u2')
    parts = {}
    for page, off, count in zip(ids, first, sizes):
        if page < 0:
            continue
        assert count <= 60000
        parts[page] = payload[off:off+count].tobytes()
        tally['hedge_stations'] += int(count)
    return parts


def generate(args):
    sys.path.insert(0, str(args.payload))
    import payload
    areas = defaultdict(list)
    tally = Counter()
    with args.priority.open() as f:
        for r in csv.DictReader(f):
            page, e, n, tier = (int(r[k]) for k in ('id', 'e', 'n', 'tier'))
            assert 1 <= tier <= 3
            assert (e, n) == (244000 + 600 * (page % 660), 79800 + 600 * (page // 660))
            x, y = e - (e - 460000) % 12000, n - (n - 91800) % 12000
            if args.block and [x, y] != args.block:
                continue
            areas[x, y].append((page, e - x, n - y))
    keep = protected(args.resources, args.openings, args.landmarks)
    flora = None
    if args.nature:
        import nature
        flora = nature.cache(args.nature)
        print(len(flora[0]), 'distinct natural area ways', flush=True)
    results = {}
    for j, ((x, y), jobs) in enumerate(sorted(areas.items())):
        db = sources(args.layers, x, y)
        assert len(db), (x, y, 'missing input layers')
        grid = bitmap(db, x, y, keep, flora)
        lookup = np.full((20, 20), -1, int)
        for page, dx, dy in jobs:
            lookup[dy // 600, dx // 600] = page
        points = stations(db.get(20, ()), x, y, grid, lookup, tally)
        for page, dx, dy in jobs:
            u, v = dx // 5 + PAD // 5 - 2, dy // 5 + PAD // 5 - 2
            bitmap5 = grid[v:v+124, u:u+124]
            assert bitmap5.shape == (124, 124)
            raw = zlib.compress(bitmap5.tobytes(), level=5)
            results[page] = struct.pack('<2sH', b'W1', len(raw)) + raw + points.get(page, b'')
            tally['mapped_wood_25m2'] += int(np.count_nonzero(bitmap5[2:-2, 2:-2] & WOOD))
            tally['maximum_stations'] = max(tally['maximum_stations'], len(points.get(page, b'')) // 4)
        if j % 15 == 0:
            print(j+1, '/', len(areas), x, y, len(results), dict(tally), flush=True)
    assert results
    payload.write(args.output, results)
    print(dict(tally))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('priority', 'layers', 'resources', 'output'):
        p.add_argument(name, type=Path)
    p.add_argument('--nature', type=Path, help='scrub, grass and heath cache from nature.py')
    p.add_argument('--landmarks', type=Path, help='XCLandmarks.hpp for chalk figure reserves')
    p.add_argument('--openings', type=Path, help='e,n,radius CSV from the footway pass')
    p.add_argument('--payload', type=Path, default=Path(__file__).resolve().parent.parent)
    p.add_argument('--block', nargs=2, type=int, help='QA on one 12 km block')
    generate(p.parse_args())
