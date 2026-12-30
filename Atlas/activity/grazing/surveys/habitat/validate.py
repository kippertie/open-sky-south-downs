"""Check every compressed habitat block and sample independent mapped landmarks."""

import argparse
import hashlib
import json
from math import floor
from pathlib import Path
import zlib

import numpy as np


TILE_METRES = 6000
SIZE = 500
PIXELS = SIZE ** 2
WEST = 64000
SOUTH = -4200
CHUNK_METRES = 18_000
PIXEL_METRES = 12

# EPSG:27700 metres. Chale Bay and the inland patch share one 6 km tile,
# checking the required row orientation against a real coastline.
LANDMARKS = {
    'Lasham runway': (467678.68, 143530.08, {8}),
    'Hampstead Heath park': (527092.58, 186158.85, {8}),
    'Loch Lomond water': (237156.01, 695012.85, {8}),
    'Brecon upland grass': (301259.54, 221579.28, {2, 3}),
    'Dartmoor heath': (261105.87, 77091.07, {2, 3}),
    'Norfolk cropland': (623615.78, 320738.19, {7}),
    'Snowdon summit': (260999.45, 354322.00, {8}),
    'Isle of Wight inland': (443157.76, 82766.99, {1, 4, 6, 7}),
    'Chale Bay water': (442613.70, 80093.60, {8}),
    'London Docklands': (537592.14, 180089.56, {8}),
    'Mapped Hampshire horse paddock': (465584.70, 106463.00, {5}),
    'Mapped Shropshire horse paddock': (334463.30, 332086.00, {5}),
    'Mapped Cumbria horse paddock': (358837.20, 478566.00, {5}),
}


def decode(path):
    unpacker = zlib.decompressobj()
    packed = path.read_bytes()
    raw = unpacker.decompress(packed, PIXELS + 1)
    if len(raw) != PIXELS or not unpacker.eof or unpacker.unused_data:
        raise ValueError(f'Invalid zlib uint8 tile {path.name}')
    return np.frombuffer(raw, dtype=np.uint8).reshape((SIZE, SIZE)), packed


def tile(e, n):
    return (WEST + floor((e - WEST) / TILE_METRES) * TILE_METRES,
            SOUTH + floor((n - SOUTH) / TILE_METRES) * TILE_METRES)


def plane_key(path):
    east, north = map(int, path.stem.split('_'))
    assert tile(east, north) == (east, north), path.name
    return (north - SOUTH) // CHUNK_METRES, (east - WEST) // CHUNK_METRES, path.name


def tests_at_landmarks(root):
    examples = {}
    for name, (e, n, acceptable) in LANDMARKS.items():
        west, south = tile(e, n)
        path = root / f'{west}_{south}.bin'
        arr, _ = decode(path)
        cell = int(arr[int((n - south) // PIXEL_METRES), int((e - west) // PIXEL_METRES)])
        if cell not in acceptable:
            raise ValueError(f'{name} has code {cell}, expected {sorted(acceptable)}')
        examples[name] = dict(easting=e, northing=n, code=cell, block=path.name)
    return examples


def verify(blocks, outputs, build):
    expected = {p.stem for p in blocks.glob('*.mask')}
    output = sorted(outputs.glob('*.bin'), key=plane_key)
    seen = {p.stem for p in output}
    if expected != seen:
        missing = sorted(expected - seen)
        excess = sorted(seen - expected)
        raise ValueError(f'Wrong block inventory: {len(missing)} missing {missing[:10]}, '
                         f'{len(excess)} excess {excess[:10]}')
    assert expected
    assert not list(outputs.glob('*.part'))
    counts = np.zeros(9, dtype=np.int64)
    by_block = np.zeros(9, dtype=np.int64)
    digest = hashlib.sha256()
    bytes_total = 0
    for path in output:
        arr, packed = decode(path)
        this = np.bincount(arr.ravel(), minlength=9)
        if len(this) != 9:
            raise ValueError(f'Illegal habitat value in {path.name}')
        counts += this
        by_block += this != 0
        digest.update(path.name.encode('ascii') + arr.tobytes(order='C'))
        bytes_total += len(packed)
    assert counts.sum() == len(expected) * PIXELS
    assert np.all(counts > 0)
    examples = tests_at_landmarks(outputs)
    by_tile = dict(enumerate(by_block.tolist()))
    if build is not None:
        source = json.loads(build.read_text())
        assert source['blocks'] == len(expected)
        assert source['compressed_bytes'] == bytes_total
        assert source['payload_sha256'] == digest.hexdigest()
        assert list(source['pixels_by_code'].values()) == counts.tolist()
        assert list(source['tiles_with_code'].values()) == list(by_tile.values())
    return {
        'blocks': len(expected), 'compressed_bytes': bytes_total, 'uncompressed_bytes': len(expected) * PIXELS,
        'payload_sha256': digest.hexdigest(), 'crs': 'EPSG:27700', 'tile_size': [SIZE, SIZE],
        'sample_spacing_m': PIXEL_METRES, 'first_row': 'south', 'pixels_by_code': dict(enumerate(counts.tolist())),
        'tiles_with_code': by_tile, 'sample_landmarks': examples,
    }


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('blocks', type=Path)
    p.add_argument('habitat', type=Path)
    p.add_argument('--build-report', type=Path)
    p.add_argument('--report', type=Path)
    args = p.parse_args()
    report = verify(args.blocks, args.habitat, args.build_report)
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'Validated {report["blocks"]:,} blocks, all 9 codes and {len(LANDMARKS)} known places')


if __name__ == '__main__':
    main()
