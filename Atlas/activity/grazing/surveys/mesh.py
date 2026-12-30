"""Intersect the atlas grid with survey geography and sample grazing habitat."""

from dataclasses import dataclass

import numpy as np
from pyogrio.raw import read
from pyproj import Transformer
import rasterio as rio
from rasterio.features import rasterize
from rasterio.transform import from_origin
from rasterio.vrt import WarpedVRT
import shapely
from shapely.geometry import shape
from shapely.ops import transform

CELL = 6000
SAMPLE = 600
ORIGIN = np.array((64000, -4200))
CRS = 'EPSG:27700'


@dataclass
class Mesh:
    # Each sparse row is the intersection of a cell, district and parish.
    authority: np.ndarray
    parish: np.ndarray
    tile: np.ndarray
    habitat: np.ndarray
    measurements: np.ndarray
    coordinates: np.ndarray
    parish_codes: np.ndarray
    source_mismatch: int


def crop(path, transform, grid_shape):
    with rio.open(path) as source:
        with WarpedVRT(source, crs=CRS, transform=transform, height=grid_shape[0],
                       width=grid_shape[1], nodata=0) as warped:
            return warped.read(1)


def land_cover(raw, transform, grid_shape):
    archive = 'zip://' + str((raw / 'corine2018.zip').resolve()) + '!data/clc2018_uk.shp'
    _, _, geometries, (classes,) = read(archive, columns=['CODE_18'])
    cover = np.zeros(grid_shape, dtype=np.uint16)
    for start in range(0, len(classes), 8000):
        group = slice(start, start + 8000)
        geometry = shapely.simplify(shapely.from_wkb(geometries[group]), 45, preserve_topology=True)
        valid = ~shapely.is_missing(geometry) & ~shapely.is_empty(geometry)
        codes = classes[group][valid].astype(np.uint16)
        rasterize(zip(geometry[valid], codes), out=cover, transform=transform)
    return cover


def terrain_samples(terrain, west, north, grid_shape):
    if terrain is None:
        return np.full(grid_shape, np.nan, dtype=np.float32)
    grid = np.load(terrain, mmap_mode='r')
    assert grid.ndim == 2 and grid.dtype == np.dtype('float32')
    gy = (north - SAMPLE / 2 - SAMPLE * np.arange(grid_shape[0])) // 50
    gx = (west + SAMPLE / 2 + SAMPLE * np.arange(grid_shape[1])) // 50
    inside_y = (gy >= 0) & (gy < grid.shape[0])
    inside_x = (gx >= 0) & (gx < grid.shape[1])
    values = np.full(grid_shape, np.nan, dtype=np.float32)
    values[np.ix_(inside_y, inside_x)] = grid[np.ix_(gy[inside_y].astype(int), gx[inside_x].astype(int))]
    return values


def habitat(cover, forage, grazed, crop_classes):
    # CLC sequential classes 18 pasture, 20 mixed cultivation, 21 agriculture
    # with natural vegetation, 22 agroforestry. Arable may support housed cattle.
    managed = np.where(forage == 18, 1.0,
                       np.where(np.isin(forage, [20, 21, 22]), 0.45, 0.0))
    managed[cover == 231] = 1.0
    arable = (np.isin(forage, [12, 13, 14, 15, 16, 17, 19]) |
              ((cover >= 211) & (cover <= 223))).astype(np.float32)
    rough = np.zeros_like(managed)
    for category, weight in ((321, 0.80), (322, 0.58), (323, 0.25), (324, 0.17),
                             (411, 0.20), (412, 0.12), (421, 0.24)):
        rough[cover == category] = weight
    uncertain_open = (cover == 0) | ((cover >= 321) & (cover <= 324)) | (rough > 0)
    rough[(grazed == 1) & (managed == 0) & (arable == 0) & uncertain_open] = 1.0
    if crop_classes is not None:
        managed[crop_classes > 0] = 0
        managed[crop_classes == 11] = 1.0
        managed[crop_classes == 12] = 0.8
        arable[crop_classes > 0] = 0
        arable[(crop_classes >= 1) & (crop_classes <= 10)] = 1.0
        arable[crop_classes == 13] = 0.25
        rough[(crop_classes > 0) & (crop_classes != 14)] = 0.0
        rough[crop_classes == 14] = 0.72
    return managed, arable, rough


def build(raw, zones, crome, terrain):
    project = Transformer.from_crs('EPSG:4326', CRS, always_xy=True)
    boundaries = [shapely.make_valid(transform(project.transform, shape(z.geometry))) for z in zones]
    bounds = shapely.total_bounds(boundaries).reshape(2, 2)
    origin_tiles = np.floor((bounds - ORIGIN) / CELL).astype(int)
    minimum = ORIGIN + origin_tiles[0] * CELL
    steps = origin_tiles[1] - origin_tiles[0] + 1
    west, north = minimum[0], minimum[1] + steps[1] * CELL
    per_tile = CELL // SAMPLE
    grid_shape = tuple(steps[::-1] * per_tile)
    reference = from_origin(west, north, SAMPLE, SAMPLE)
    land = rasterize(((g, i) for i, g in enumerate(boundaries, 1)), out_shape=grid_shape,
                     transform=reference, dtype=np.uint16)
    cover = land_cover(raw, reference, grid_shape)
    crome_grid = crop(crome, reference, grid_shape) if crome else None
    water = (cover >= 511) & (cover <= 523)
    if crome_grid is not None:
        water |= crome_grid == 16
    mask = (land > 0) & ~water
    authorities = land[mask].astype(np.int32) - 1
    assert len(np.unique(authorities)) == len(zones)

    _, _, wkb, fields = read('zip://' + str((raw / 'sco-parish-shapes.zip').resolve()),
                             columns=['Parish'])
    parish_codes = fields[0].astype(np.int32)
    parishes = shapely.make_valid(shapely.simplify(shapely.from_wkb(wkb), 60,
                                                  preserve_topology=True))
    parish_map = rasterize(zip(parishes, range(1, len(parish_codes) + 1)),
                           out_shape=grid_shape, transform=reference, dtype=np.uint16)
    parish_samples = parish_map[mask]
    is_scottish = np.array([z.code.startswith('S') for z in zones])[authorities]
    parish_samples[~is_scottish] = 0
    mismatch = int(np.count_nonzero(is_scottish & (parish_samples == 0)))
    n_parishes = len(parish_codes) + 1
    parish_codes = np.r_[0, parish_codes]
    del parish_map, parishes, wkb, fields

    width, height = steps
    tile_count = width * height
    rows, cols = mask.nonzero()
    tiles = (height - 1 - rows // per_tile) * width + cols // per_tile
    keys = (authorities.astype(np.int64) * n_parishes + parish_samples) * tile_count + tiles
    segments, inverse = np.unique(keys, return_inverse=True)
    authorities = (segments // tile_count // n_parishes).astype(np.int32)
    parish = parish_codes[segments // tile_count % n_parishes]
    tiles = (segments % tile_count).astype(np.int32)
    del land, rows, cols, keys, parish_samples

    forage = crop(raw / 'forage.tif', reference, grid_shape)[mask]
    grazed = crop(raw / 'grazed.tif', reference, grid_shape)[mask]
    crome_classes = crome_grid[mask] if crome_grid is not None else None
    managed, arable, rough = habitat(cover[mask], forage, grazed, crome_classes)
    elevation = terrain_samples(terrain, west, north, grid_shape)[mask]
    sample_count = np.bincount(inverse)
    area_factor = (SAMPLE / 1000) ** 2
    measurements = np.column_stack((
        sample_count * area_factor,
        np.bincount(inverse, weights=((managed > 0) | (rough > 0)) * area_factor),
        np.bincount(inverse, weights=(elevation >= 250) * area_factor),
        np.bincount(inverse, weights=np.isfinite(elevation) * area_factor),
    ))

    # Units are relative allocation weights. Keep a very small base for
    # holding locations outside either grazing layer and areas without CROME.
    coefficients = np.array([
        [1.00, 0.80, 0.025, 0.008],  # sheep use rough ground
        [1.00, 0.22, 0.095, 0.008],  # all cattle
        [1.00, 0.42, 0.050, 0.008],  # beef cows use more rough ground
        [1.00, 0.035, 0.125, 0.008],  # dairy cows favor managed feed and pasture
    ])
    bases = np.column_stack((np.bincount(inverse, weights=managed),
                             np.bincount(inverse, weights=rough),
                             np.bincount(inverse, weights=arable), sample_count))
    coordinates = minimum + np.column_stack((np.arange(tile_count) % width,
                                             np.arange(tile_count) // width)) * CELL
    return Mesh(authorities, parish, tiles, bases @ coefficients.T, measurements,
                coordinates, parish_codes[1:], mismatch)
