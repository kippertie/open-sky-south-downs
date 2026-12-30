"""Build south-first 12 m Atlas habitat tiles using open national and local evidence."""

from __future__ import annotations

from collections import Counter, defaultdict
from contextlib import ExitStack, closing
from dataclasses import dataclass
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sqlite3
import sys
import time
import zlib

import numpy as np
from pyogrio.raw import read as read_vectors
from pyproj import Transformer
import rasterio as rio
from rasterio.features import rasterize
from rasterio.transform import from_origin
from rasterio.vrt import WarpedVRT
from rasterio.windows import Window
import shapely as sh

ATLAS = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ATLAS))
from atlas.landuse import _read as read_landuse  # noqa: E402

CRS = 'EPSG:27700'
TILE_METRES = 6000
PIXEL_METRES = 12
ORIGIN_E, ORIGIN_N = 64000, -4200
TILE_SIZE = TILE_METRES // PIXEL_METRES
GROUP = 3
GROUP_METRES = TILE_METRES * GROUP
GROUP_SIZE = TILE_SIZE * GROUP
MIN_FREE = 9.5 * 1024 ** 3
GRAZE_STEP = 120
assert GROUP_METRES % GRAZE_STEP == GRAZE_STEP % PIXEL_METRES == 0
GRAZE_FACTOR = GRAZE_STEP // PIXEL_METRES

EXCLUSION_CLASSES = {
    'industrial', 'port', 'storage', 'railway', 'commercial', 'retail', 'paved', 'road', 'footway',
    'landfill', 'quarry', 'construction', 'power', 'residential', 'sports', 'golf', 'pitch', 'park',
    'allotments', 'garden', 'bare_rock', 'beach', 'mud', 'sand', 'wetland', 'airfield', 'water',
    'brownfield', 'farmyard', 'cemetery', 'camping', 'shingle', 'parking', 'marsh',
}

CLC = np.zeros(1000, dtype=np.uint8)
CLC[[231]] = 1
CLC[[321]] = 2
CLC[[322, 323, 324]] = 3
CLC[[211, 212, 213, 221, 222, 223, 241, 311, 312, 313]] = 7
CLC[[111, 121, 122, 123, 124, 131, 132, 133, 141, 142, 331, 332, 335,
     411, 412, 421, 422, 423, 511, 512, 521, 522, 523]] = 8


@dataclass(frozen=True)
class Chunk:
    west: int
    south: int
    blocks: tuple[tuple[int, int], ...]

    @property
    def bounds(self):
        return self.west, self.south, self.west + GROUP_METRES, self.south + GROUP_METRES

    @property
    def transform(self):
        return from_origin(self.west, self.south + GROUP_METRES, PIXEL_METRES, PIXEL_METRES)

    def window(self, reference_west, reference_north, spacing):
        return Window((self.west - reference_west) // spacing,
                      (reference_north - self.south - GROUP_METRES) // spacing,
                      GROUP_METRES // spacing, GROUP_METRES // spacing)

    def tile(self, values, east, north):
        row = (self.south + GROUP_METRES - north - TILE_METRES) // PIXEL_METRES
        col = (east - self.west) // PIXEL_METRES
        return values[row:row + TILE_SIZE, col:col + TILE_SIZE][::-1]


def chunks(block_dir, only):
    groups = defaultdict(list)
    for mask in sorted(block_dir.glob('*.mask')):
        e, n = map(int, mask.stem.split('_'))
        if only and mask.stem not in only:
            continue
        if (e - ORIGIN_E) % TILE_METRES or (n - ORIGIN_N) % TILE_METRES:
            raise ValueError(f'Block outside the Atlas lattice: {mask.name}')
        w = ORIGIN_E + ((e - ORIGIN_E) // GROUP_METRES) * GROUP_METRES
        s = ORIGIN_N + ((n - ORIGIN_N) // GROUP_METRES) * GROUP_METRES
        groups[(w, s)].append((e, n))
    if not groups or (only and sum(map(len, groups.values())) != len(only)):
        raise ValueError(f'No blocks or missing requested block names in {block_dir}')
    return [Chunk(w, s, tuple(groups[(w, s)])) for w, s in sorted(groups, key=lambda x: (x[1], x[0]))]


def burn(values, transform, records):
    if len(records):
        rasterize(records, out=values, transform=transform)


def paint_mask(chunk, shapes):
    values = np.zeros((GROUP_SIZE, GROUP_SIZE), dtype=np.uint8)
    burn(values, chunk.transform, [(geom, 1) for geom in shapes])
    return values.astype(bool)


class VectorIndex:
    def __init__(self, geometry, values):
        keep = ~sh.is_missing(geometry) & ~sh.is_empty(geometry)
        self.geometry = geometry[keep]
        self.codes = values[keep]
        self.tree = sh.STRtree(self.geometry)

    def intersects(self, chunk):
        bounds = sh.box(*chunk.bounds)
        matches = np.sort(self.tree.query(bounds, predicate='intersects'))
        return self.geometry[matches], self.codes[matches]


def read_corine(path):
    uri = 'zip://' + str(path.resolve()) + '!data/clc2018_uk.shp'
    _, _, wkb, (classes,) = read_vectors(uri, columns=['CODE_18'])
    return VectorIndex(sh.from_wkb(wkb), classes.astype(np.uint16))


def read_supplement(folder):
    selected = {}
    source_counts = {}
    for path in sorted(folder.glob('*.sqlite')):
        with closing(sqlite3.connect(path.resolve().as_uri() + '?immutable=1', uri=True)) as db:
            info = dict(db.execute('SELECT key,value FROM meta'))
            source_counts[path.stem] = json.loads(info['stats'])
            for key, version, code, area, wkb in db.execute('SELECT id,version,code,area,wkb FROM poly'):
                candidate = (version, area)
                old = selected.get(key)
                if old is None or candidate > old[:2]:
                    selected[key] = (version, area, code, wkb)
    if not selected:
        raise ValueError(f'No supplemental tagged OSM polygons in {folder}')
    rows = [selected[key][2:] for key in sorted(selected)]
    codes, wkb = zip(*rows)
    return VectorIndex(sh.from_wkb(wkb), np.array(codes, dtype=np.uint8)), source_counts


class RasterSources:
    def __init__(self, stack, work, crome, survey_input, worldcover):
        self.west = min(g.west for g in work)
        self.east = max(g.west for g in work) + GROUP_METRES
        self.north = max(g.south for g in work) + GROUP_METRES
        self.south = min(g.south for g in work)
        self.to_wgs84 = Transformer.from_crs(CRS, 4326, always_xy=True)
        self.crome = self.open(stack, crome, PIXEL_METRES) if crome else None
        self.forage = self.open(stack, survey_input / 'forage.tif', GRAZE_STEP)
        self.grazed = self.open(stack, survey_input / 'grazed.tif', GRAZE_STEP)
        self.cover = []
        for path in sorted(worldcover.glob('*.tif')):
            source = stack.enter_context(rio.open(path))
            self.cover.append((source.bounds, self.warp(stack, source, PIXEL_METRES)))
        if not self.cover:
            raise ValueError(f'No WorldCover tiles in {worldcover}')

    def warp(self, stack, source, spacing):
        return stack.enter_context(WarpedVRT(
            source, crs=CRS, transform=from_origin(self.west, self.north, spacing, spacing),
            width=(self.east - self.west) // spacing, height=(self.north - self.south) // spacing,
            nodata=0, warp_mem_limit=64,
        ))

    def open(self, stack, path, spacing):
        source = stack.enter_context(rio.open(path))
        return self.warp(stack, source, spacing)

    def sample(self, source, chunk, spacing):
        return source.read(1, window=chunk.window(self.west, self.north, spacing))

    def worldcover(self, chunk):
        west, south, east, north = self.to_wgs84.transform_bounds(*chunk.bounds)
        merged = np.zeros((GROUP_SIZE, GROUP_SIZE), dtype=np.uint8)
        for bounds, cover in self.cover:
            if bounds.right < west or bounds.top < south or bounds.left > east or bounds.bottom > north:
                continue
            values = self.sample(cover, chunk, PIXEL_METRES)
            np.copyto(merged, values, where=values != 0)
        return merged

    def coarse(self, source, chunk):
        pixels = self.sample(source, chunk, GRAZE_STEP)
        return pixels.repeat(GRAZE_FACTOR, axis=0).repeat(GRAZE_FACTOR, axis=1)


class OpenMap:
    """Read just the colour class samples needed from Atlas 100 km OS cover sheets."""

    def __init__(self, source):
        self.source = source
        self.frames = {}

    def sample(self, chunk):
        # Ground cover tiles from the terrain builder use south-first indices.
        X = chunk.west + PIXEL_METRES * np.arange(GROUP_SIZE) + PIXEL_METRES // 2
        Y = chunk.south + GROUP_METRES - PIXEL_METRES * np.arange(GROUP_SIZE) - PIXEL_METRES // 2
        complete = np.full((GROUP_SIZE, GROUP_SIZE), 255, dtype=np.uint8)
        for lo in np.unique(X // 100_000 * 100_000):
            for la in np.unique(Y // 100_000 * 100_000):
                key = int(lo), int(la)
                if key not in self.frames:
                    target = self.source / f'{lo}_{la}.npy'
                    if target.is_file():
                        self.frames[key] = np.load(target, mmap_mode='r')
                    else:
                        self.frames[key] = None
                base = self.frames[key]
                if base is None:
                    continue
                col = (X >= lo) & (X < lo + 100_000)
                row = (Y >= la) & (Y < la + 100_000)
                complete[np.ix_(row, col)] = base[np.ix_((Y[row] - la) // 20, (X[col] - lo) // 20)]
        return complete


def baseline(landcover, worldcover, forage, grazed):
    codes = CLC[landcover]
    closed = codes == 8
    background_crop = (worldcover == 40) | np.isin(landcover, [211, 212, 213, 221, 222, 223, 241])
    high_cover = (worldcover == 10) | np.isin(landcover, [311, 312, 313])
    codes[background_crop | high_cover] = 7
    potential = (codes != 7) & ~closed
    managed = ((forage == 18) | (landcover == 231)) & potential
    codes[managed] = 1
    moderately_open = (codes == 0) | (codes == 3)
    rough = (grazed == 1) & potential & moderately_open & (worldcover != 60)
    codes[rough] = 2
    grass_detected = (worldcover == 30) & potential & (codes == 0)
    mixed_agriculture = np.isin(landcover, [242, 243, 244, 231]) | np.isin(forage, [20, 21, 22])
    codes[grass_detected & mixed_agriculture] = 1
    likely_rural = (landcover == 0) | (landcover >= 200)
    codes[grass_detected & likely_rural & ~mixed_agriculture] = 2
    limited = np.isin(worldcover, [20, 60, 100]) & ((codes == 1) | (codes == 2))
    codes[limited] = 3
    closed |= np.isin(worldcover, [50, 70, 80, 90, 95])
    return codes, closed


def evidence(chunk, corine, extra, raster, osm_index, openmap):
    clc = np.zeros((GROUP_SIZE, GROUP_SIZE), dtype=np.uint16)
    geometry, classes = corine.intersects(chunk)
    burn(clc, chunk.transform, list(zip(geometry, map(int, classes))))
    world = raster.worldcover(chunk)
    forage = raster.coarse(raster.forage, chunk)
    grazed = raster.coarse(raster.grazed, chunk)
    codes, closed = baseline(clc, world, forage, grazed)
    mapped_managed_grass = (clc == 231) | (forage == 18)
    mapped_rough_grass = (clc == 321) | (grazed == 1)
    mapped_heath = np.isin(clc, [322, 323, 324])
    del clc, forage, grazed

    if raster.crome is not None:
        crop = raster.sample(raster.crome, chunk, PIXEL_METRES)
    else:
        crop = np.zeros_like(codes)
    crome_crops = ((crop >= 1) & (crop <= 10)) | (crop == 13) | (crop == 15)
    crome_grass = (crop == 11) | (crop == 12)
    codes[crome_crops] = 7
    codes[crop == 14] = 3
    codes[crome_grass] = 1
    codes[(crop == 11) & mapped_heath & ~mapped_managed_grass] = 3
    codes[(crop == 11) & mapped_rough_grass & ~mapped_managed_grass] = 2
    codes[(crop == 12) | (crome_grass & mapped_managed_grass)] = 6
    closed |= crop == 16

    landuse = read_landuse(osm_index, *chunk.bounds)
    heath = paint_mask(chunk, list(landuse.get('heath', ())) + list(landuse.get('moorland', ())))
    heath &= (codes != 7) & (crop != 12)
    codes[heath] = 3
    codes[heath & mapped_rough_grass & (world == 30)] = 2
    woods = paint_mask(chunk, list(landuse.get('woodland', ())) + list(landuse.get('orchard', ())))
    meadow = paint_mask(chunk, landuse.get('meadow', ()))
    # Generic OSM grass includes roundabouts, lawns and other managed grass.
    # A rural cover source or a more specific meadow tag supplies the context.
    grass = paint_mask(chunk, landuse.get('grass', ()))
    codes[grass & (codes == 0) & (world == 30)] = 2
    codes[meadow & ~crome_crops & ~crome_grass] = 4
    codes[meadow & crome_grass] = 6

    geoms, kinds = extra.intersects(chunk)
    detail = np.zeros_like(codes)
    order = {2: 0, 4: 1, 6: 2, 7: 3, 5: 4, 8: 5}
    for code in sorted(set(kinds), key=order.__getitem__):
        burn(detail, chunk.transform, [(g, int(code)) for g in geoms[kinds == code]])
    codes[(detail == 2) & ~crome_crops & ~crome_grass & (codes != 4) & (codes != 7)] = 2
    codes[(detail == 4) & ~crome_crops & ~crome_grass] = 4
    codes[(detail == 4) & crome_grass] = 6
    codes[(detail == 6) & ~crome_crops] = 6
    codes[detail == 7] = 7
    codes[detail == 5] = 5
    closed |= detail == 8

    if openmap:
        cover = openmap.sample(chunk)
        closed |= np.isin(cover, [0, 3, 6, 7])
        woods |= cover == 2
    codes[woods] = 7
    hard_shapes = [g for key in sorted(EXCLUSION_CLASSES) for g in landuse.get(key, ())]
    closed |= paint_mask(chunk, hard_shapes)
    codes[closed] = 8
    return codes, closed


def process(args):
    names = chunks(args.blocks, set(args.only or ()))
    block_count = sum(len(group.blocks) for group in names)
    args.output.mkdir(parents=True, exist_ok=True)
    clock = time.monotonic()
    corine = read_corine(args.survey_input / 'corine2018.zip')
    extra, region_counts = read_supplement(args.supplement)
    if not args.only and len(region_counts) < 49:
        raise ValueError(f'Only {len(region_counts)} of 49 supplemental OSM regions are available')
    openmap = OpenMap(args.openmap) if args.openmap else None
    counts = np.zeros(9, dtype=np.int64)
    compressed_bytes = 0
    tile_done = 0
    completed = Counter()
    payload_hash = hashlib.sha256()
    print(f'{block_count:,} requested blocks in {len(names):,} chunks, {len(extra.codes):,} OSM supplements', flush=True)
    with rio.Env(GDAL_CACHEMAX=192 * 1024 ** 2), ExitStack() as stack:
        raster = RasterSources(stack, names, args.crome, args.survey_input, args.worldcover)
        for chunk in names:
            if shutil.disk_usage(args.output).free < MIN_FREE:
                raise OSError('Available disk space is below 9.5 GiB')
            codes, closed = evidence(chunk, corine, extra, raster, args.osm_index, openmap)
            assert np.all(codes[closed] == 8) and np.all(codes[~closed] < 8)
            for east, north in chunk.blocks:
                tile = chunk.tile(codes, east, north)
                label = f'{east}_{north}.bin'
                raw = tile.tobytes(order='C')
                assert len(raw) == TILE_SIZE ** 2
                data = zlib.compress(raw, 3)
                target = args.output / label
                tmp = target.with_suffix('.part')
                tmp.write_bytes(data)
                tmp.replace(target)
                hist = np.bincount(tile.ravel(), minlength=9)
                counts += hist
                completed.update(i for i, n in enumerate(hist) if n)
                payload_hash.update(label.encode('ascii') + raw)
                tile_done += 1
                compressed_bytes += len(data)
            if tile_done % 225 < len(chunk.blocks) or tile_done == block_count:
                print(f'{tile_done:,}/{block_count:,} blocks, {time.monotonic() - clock:.1f}s', flush=True)
    result = {
        'blocks': tile_done, 'crs': CRS, 'pixel_metres': PIXEL_METRES, 'rows': 'south-first',
        'tile_size': [TILE_SIZE, TILE_SIZE], 'compressed_bytes': compressed_bytes,
        'pixels_by_code': dict(enumerate(counts.tolist())), 'tiles_with_code': dict(sorted(completed.items())),
        'payload_sha256': payload_hash.hexdigest(), 'elapsed_seconds': round(time.monotonic() - clock, 1),
        'osm_supplement_feature_count': len(extra.codes), 'osm_supplement_regions': region_counts,
        'worldcover_tiles': [f.name for f in sorted(args.worldcover.glob('*.tif'))],
    }
    if args.report:
        args.report.write_text(json.dumps(result, indent=2) + '\n')
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('blocks', type=Path, help='Read only the names of the 6 km field masks')
    p.add_argument('output', type=Path)
    p.add_argument('--survey-input', type=Path, required=True, help='Existing CORINE and Zenodo survey files')
    p.add_argument('--supplement', type=Path, required=True)
    p.add_argument('--worldcover', type=Path, required=True)
    p.add_argument('--osm-index', type=Path, default=ATLAS / 'cache/landuse/landuse.sqlite3')
    p.add_argument('--crome', type=Path, default=ATLAS / 'cache/agriculture/Crops.tif')
    p.add_argument('--openmap', type=Path, help='Directory of south-first Atlas OS OpenMap Local 20 m tiles')
    p.add_argument('--report', type=Path)
    p.add_argument('--only', action='append', help='Block names to build without the .mask suffix')
    args = p.parse_args()
    process(args)


if __name__ == '__main__':
    main()
