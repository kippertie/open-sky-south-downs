"""Assemble the Ordnance Survey Terrain 50 grid as south-first .npy data.

Contains OS data © Crown copyright and database right 2026. OS OpenData
under the Open Government Licence v3.0. See README.md for sources.
"""
import argparse
import csv
import hashlib
import io
import json
from pathlib import Path
import re
import zipfile

import numpy as np

STEP = 50
SQUARE = 10000
COUNT = SQUARE // STEP
EAST = 700000
NORTH = 1000000
REFERENCE = 'd03e91d3adcf5927b2f2e2ef0d7b6ccf18a2e63728d6ebef83c6c9aa2a3c64a7'
PATTERN = re.compile(r'^data/([a-z]{2})/([a-z]{2}\d\d)_OST50GRID_(\d{8})\.zip$', re.I)
CREDIT = 'Contains OS data © Crown copyright and database right 2026.'


def digest(path):
    d = hashlib.sha256()
    with path.open('rb') as src:
        for b in iter(lambda: src.read(1024*1024), b''):
            d.update(b)
    return d.hexdigest()


def load_tile(store, name, code):
    with zipfile.ZipFile(io.BytesIO(store.read(name))) as tile:
        grid = tile.read(code + '.asc')
        metadata = tile.read(code + '.gml')
    source = io.BytesIO(grid)
    header = dict(source.readline().decode('ascii').lower().split() for _ in range(5))
    x, y = (int(float(header[s])) for s in ('xllcorner', 'yllcorner'))
    if (x % SQUARE or y % SQUARE or int(header['ncols']) != COUNT or
        int(header['nrows']) != COUNT or float(header['cellsize']) != STEP):
        raise ValueError(f'Unexpected OS Terrain grid in {name}: {header}')
    if (b'EPSG::27700' not in metadata or
        f'<gml:lowerCorner>{x} {y}</gml:lowerCorner>'.encode() not in metadata or
        f'<gml:upperCorner>{x+SQUARE} {y+SQUARE}</gml:upperCorner>'.encode() not in metadata):
        raise ValueError(f'Grid metadata mismatch in {name}')
    z = np.fromstring(source.read().decode('ascii'), dtype='<f4', sep=' ').reshape(COUNT, COUNT)
    if not (np.isfinite(z).all() and z.min() >= -400 and z.max() < 1400):
        raise ValueError(f'Invalid terrain values in {name}')
    return x, y, z[::-1]


def build(archive, output, east=EAST, north=NORTH, allow_new=False):
    if not (0 < north <= 1400000 and 0 < east <= EAST and
            north % SQUARE == east % SQUARE == 0):
        raise ValueError('Bounds must be positive multiples of 10000 m inside the GB grid')
    fingerprint = digest(archive)
    if not allow_new and fingerprint != REFERENCE:
        raise ValueError('Archive differs from the 2026 Q2 build. Inspect before using --allow-new.')
    output.mkdir(exist_ok=True, parents=True)
    shape = (north//STEP, east//STEP)
    def array(name, dtype):
        path = output / (name + '.npy.part')
        a = np.lib.format.open_memmap(path, mode='w+', dtype=dtype, shape=shape)
        a.fill(0)
        return a
    terrain = array('t50', '<f4')
    valid = array('t50-valid', 'u1')
    squares = {}
    dates = set()
    used = 0
    with zipfile.ZipFile(archive) as product:
        licence = product.read('licence.txt').decode('cp1252')
        for name in product.namelist():
            match = PATTERN.fullmatch(name)
            if not match:
                if name.lower().endswith('.zip'):
                    raise ValueError('Unrecognised grid member '+name)
                continue
            code = match.group(2).upper()
            dates.add(match.group(3))
            x, y, z = load_tile(product, name, code)
            if (x,y) in squares:
                raise ValueError(f'Duplicate tile at {x}, {y}')
            included = int(0 <= x < east and 0 <= y < north)
            squares[x,y] = [code,x,y,included,round(float(z.min()),2),round(float(z.max()),2)]
            if included:
                dst = np.s_[y//STEP:y//STEP+COUNT,x//STEP:x//STEP+COUNT]
                terrain[dst] = z
                valid[dst] = 1
                used += 1
            if not len(squares) % 500:
                print(len(squares), 'squares read,',used,'included', flush=True)
    if len(squares) < 2800 or not used:
        raise ValueError('Incomplete GB archive')
    if not allow_new and (len(squares) != 2858 or dates != {'20260529','20260602'}):
        raise ValueError('Unexpected edition')
    terrain.flush()
    valid.flush()
    if int(np.count_nonzero(valid)) != used * COUNT**2:
        raise ValueError('Grid coverage mismatch')
    j,i = np.unravel_index(int(np.argmax(terrain)), shape)
    meta = dict(source=archive.name, source_sha256=fingerprint, dates=sorted(dates),
                acknowledgement=CREDIT, licence=licence.strip(),
                crs='EPSG:27700', bbox=[0,0,east,north], shape=list(shape),
                heights='float32 metres, south first, 50 m cell centres',
                validity='uint8, 1 in supplied squares, 0 in omitted squares where height is 0 m',
                step_m=STEP, first_sample=[25,25], last_sample=[east-25,north-25],
                all_squares=len(squares), included=used, valid_samples=used*COUNT**2,
                min_m=round(float(terrain.min()),2), max_m=round(float(terrain[j,i]),2),
                peak_sample=[int(i*STEP+25),int(j*STEP+25)])
    del terrain, valid
    for name in ('t50-valid.npy','t50.npy'):
        (output/(name+'.part')).replace(output/name)
    with (output/'t50-squares.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['code','e','n','included','min_m','max_m'])
        for item in sorted(squares.values()):
            writer.writerow(item)
    meta['sha256'] = {name:digest(output/name) for name in ('t50.npy','t50-valid.npy','t50-squares.csv')}
    (output/'t50.json').write_text(json.dumps(meta, indent=2, ensure_ascii=False)+'\n')
    print(json.dumps(meta, ensure_ascii=False))
    return meta


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--east',type=int,default=EAST)
    p.add_argument('--north',type=int,default=NORTH)
    p.add_argument('--allow-new',action='store_true',help='Accept a different upstream archive after review')
    args=p.parse_args()
    build(args.archive,args.output,args.east,args.north,args.allow_new)


if __name__=='__main__':
    main()
