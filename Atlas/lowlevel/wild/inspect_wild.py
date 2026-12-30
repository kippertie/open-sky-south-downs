"""Audit the whole 5 m survey, including neighbours and hedge bearings."""
import argparse
import csv
from pathlib import Path
import struct
import zlib

import numpy as np


def inspect(priority, path, previous_release=None):
    with priority.open() as src:
        expected = {int(row['id']) for row in csv.DictReader(src)}
    previous = {}
    support=0
    habitats = np.zeros(4, np.int64)
    stations = anomalies = comparisons = coverage = largest = 0
    with path.open('rb') as f:
        signature, length, n = struct.unpack('<8sII', f.read(16))
        assert signature == b'OSXCLD01' and length == 660 * 580 and n == len(expected)
        table = np.frombuffer(f.read(8*n), '<u4').reshape(n, 2).tolist()
        assert [p for p, _ in table] == sorted(expected)
        if previous_release:
            old = previous_release.read_bytes()
            assert struct.unpack_from('<8sII', old) == (signature, length, n)
            old_table = dict(struct.iter_unpack('<II', old[16:16+8*n]))
            assert list(old_table) == sorted(expected)
            old_offset = 16+8*n
        for page, size in table:
            payload = f.read(size)
            marker, n = struct.unpack_from('<2sH', payload)
            assert len(payload) == size and marker in (b'W1',b'W2') and 4+n <= size and not (size-4-n) % 4
            planes = np.frombuffer(zlib.decompress(payload[4:4+n]), 'u1').reshape(-1,124,124)
            assert planes.shape[0]==(2 if marker==b'W2' else 1)
            g=planes[0]
            if len(planes)>1:
                assert planes[1].max()<=7
                support+=int(np.count_nonzero(planes[1,2:-2,2:-2]))
            if previous_release:
                part = old[old_offset:old_offset+old_table[page]]
                old_offset += old_table[page]
                tag, count = struct.unpack_from('<2sH', part)
                assert tag in (b'W1',b'W2') and part[4+count:] == payload[4+n:]
                original = np.frombuffer(zlib.decompress(part[4:4+count]), 'u1').reshape(-1,124,124)[0]
                assert np.array_equal(original, g), page
            habitats += np.bincount((g[2:-2, 2:-2] >> 6).ravel(), minlength=4)
            coverage += int(np.count_nonzero(g[2:-2, 2:-2] & 1))
            xy = np.frombuffer(payload[4+n:], '<u2').reshape(-1, 2) & 8191
            assert (xy < 6000).all()
            assert not (g[xy[:, 1] // 50 + 2, xy[:, 0] // 50 + 2] & 32).any()
            largest = max(largest, len(xy))
            stations += len(xy)
            def check(a, b):
                nonlocal comparisons, anomalies
                comparisons += 1
                anomalies += int(np.count_nonzero(a != b))
            if page % 660 and page-1 in previous:
                check(planes[:,:, :4], previous[page-1][0])
            if page-660 in previous:
                check(planes[:,:4], previous.pop(page-660)[1])
            if page+1 in expected or page+660 in expected:
                previous[page] = (planes[:,:, -4:].copy(), planes[:,-4:].copy())
            if page-1+660 not in expected:
                previous.pop(page-1, None)
        assert not f.read(1)
        if previous_release:
            assert old_offset == len(old)
            print('All inherited mask bits and hedge stations agree with', previous_release.name)
    assert not anomalies, anomalies
    print(len(expected), 'pages;', stations, 'hedge stations; max', largest,
          'per page;', coverage*25/1e6, 'km² woodland')
    print('Grassland, scrub and mixed heath km²', habitats[1:] * .000025)
    print(support,'low return cells')
    print(comparisons, 'shared strips;', anomalies, 'different comparisons among', comparisons*124*4*len(planes))


def stats(filename):
    data = np.genfromtxt(filename, delimiter=',', names=True)
    near = np.hypot(data['e']+300-467800, data['n']+300-143580) < 5000
    areas = [('all', data['tier'] > 0), ('Lasham 5 km', near)]
    for label, index in areas + [(f'tier {t}', data['tier'] == t) for t in [1,2,3]]:
        cols = data[index]
        if not len(cols):
            continue
        print(label, len(cols), 'pages;', np.count_nonzero(cols['triangles']), 'with additions')
        print('means', {name:round(float(cols[name].mean()), 2) for name in cols.dtype.names[6:]})
        print('totals', {name:int(cols[name].sum()) for name in cols.dtype.names[8:-1]})
        print('max triangles', int(cols['triangles'].max()), 'p99 µs', round(float(np.quantile(cols['us'], .99)), 1))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('priority', type=Path)
    parser.add_argument('binary', type=Path)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--previous-release', type=Path, help='optional original Wild.bin for regression testing')
    args = parser.parse_args()
    inspect(args.priority, args.binary, args.previous_release)
    if args.report:
        stats(args.report)
