"""Fetch only public ESA WorldCover 2021 COGs that intersect the target blocks."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
import json
from pathlib import Path
import shutil
from urllib.error import HTTPError
from urllib.request import urlopen

import numpy as np
from pyproj import Transformer

URL = 'https://esa-worldcover.s3.eu-central-1.amazonaws.com/v200/2021/map/'
HEADROOM = 10 * 1024 ** 3
MAX_TILE = 200 * 1024 ** 2


def tiles(blocks):
    points = np.array([tuple(map(int, p.stem.split('_'))) for p in blocks.glob('*.mask')])
    if points.shape[0] == 0:
        raise ValueError(f'No field block names in {blocks}')
    project = Transformer.from_crs(27700, 4326, always_xy=True)
    footprint = set()
    for x, y in product((0, 6000), repeat=2):
        lon, lat = project.transform(points[:, 0] + x, points[:, 1] + y)
        for gx, gy in np.floor(np.column_stack((lon, lat)) / 3).astype(int) * 3:
            footprint.add((gx, gy))
    return [f'ESA_WorldCover_10m_2021_v200_{"N" if y >= 0 else "S"}{abs(y):02}'
            f'{"E" if x >= 0 else "W"}{abs(x):03}_Map.tif' for x, y in sorted(footprint)]


def fetch(job):
    filename, directory = job
    target = directory / filename
    if target.is_file() and target.stat().st_size > 1024:
        return filename, target.stat().st_size
    temp = target.with_suffix('.part')
    try:
        with urlopen(URL + filename, timeout=35) as remote, temp.open('wb') as local:
            length = 0
            while data := remote.read(4 * 1024 ** 2):
                length += len(data)
                if length > MAX_TILE or shutil.disk_usage(directory).free < HEADROOM:
                    raise OSError(f'Storage limit while fetching {filename}')
                local.write(data)
        temp.replace(target)
        return filename, length
    except HTTPError as error:
        if error.code in (403, 404):
            return filename, None
        raise
    finally:
        temp.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('blocks', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    targets = tiles(args.blocks)
    with ThreadPoolExecutor(max_workers=3) as pool:
        inventory = {}
        for name, size in pool.map(fetch, ((name, args.output) for name in targets)):
            inventory[name] = size
            print(name, size, flush=True)
    (args.output / 'sources.json').write_text(json.dumps(inventory, indent=2) + '\n')
    print(f'Fetched {sum(s or 0 for s in inventory.values()) / 1024 ** 2:.1f} MiB', flush=True)


if __name__ == '__main__':
    main()
