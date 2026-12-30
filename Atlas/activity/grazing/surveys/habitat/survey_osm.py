"""Supplement the Atlas OSM land-use index with explicit habitat and exclusion tags."""

from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, as_completed
from contextlib import closing
import json
from pathlib import Path
import sqlite3
import time

import osmium
from pyproj import Transformer
import shapely


PROJECTION = Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()

KEEPING = ('horse', 'horses', 'pony', 'ponies', 'equine', 'donkey', 'donkeys')
FARM_STOCK = ('cattle', 'cow', 'cows', 'sheep', 'goat', 'goats', 'beef', 'dairy')
TURF = ('grass', 'hay', 'silage', 'grass_silage', 'ryegrass', 'pasture', 'fodder_grass')
GROWING = ('no', 'yes', 'none', 'unknown', 'mixed', 'rotation', 'fallow')
CROPLAND = ('vineyard', 'greenhouse_horticulture', 'plant_nursery', 'flowerbed', 'orchard')
GRAZE = ('farmland', 'meadow', 'grass', 'pasture', 'paddock', 'animal_keeping')
HARD_LEISURE = ('recreation_ground', 'dog_park', 'playground', 'amusement_arcade', 'swimming_pool')
HARD_MILITARY = ('base', 'barracks', 'airfield', 'naval_base', 'school')
HARD_BUILD = ('institutional', 'recreation_ground', 'village_green', 'landfill', 'garages',
              'animal_keeping:facility', 'logging', 'aquaculture')
EXCLUDED_SURFACE = ('sand', 'gravel', 'rubber', 'asphalt', 'concrete', 'paved', 'artificial_turf')
REVISION = 1


OSM_KEYS = ('landuse', 'natural', 'leisure', 'amenity', 'military', 'aeroway', 'tourism', 'waterway',
            'animal_keeping', 'animal_keeping:type', 'meadow', 'crop', 'paddock', 'animal', 'livestock')


def values(tags, names):
    return {item.strip().lower() for name in names for item in tags.get(name, '').split(';') if item.strip()}


def classify(tags):
    if (tags.get('area') == 'no' or tags.get('building', 'no') != 'no' or tags.get('admin_level') or
            tags.get('boundary') in ('administrative', 'protected_area', 'national_park') or
            tags.get('location') in ('roof', 'indoor', 'underground') or
            tags.get('bridge', 'no') != 'no' or tags.get('tunnel', 'no') != 'no'):
        return 0
    landuse = tags.get('landuse')
    leisure = tags.get('leisure')
    natural = tags.get('natural')
    surface = tags.get('surface')
    if (leisure in HARD_LEISURE or landuse in HARD_BUILD or tags.get('military') in HARD_MILITARY or
            tags.get('amenity') in ('school', 'university', 'college') or tags.get('aeroway') == 'airstrip' or
            tags.get('tourism') in ('zoo', 'theme_park', 'picnic_site') or leisure == 'marina' or
            tags.get('waterway') in ('riverbank', 'dock') or landuse == 'reservoir' or natural == 'wetland'):
        return 8
    if landuse in CROPLAND:
        return 7
    crops = values(tags, ('crop',)) - set(GROWING)
    if landuse in GRAZE and crops:
        return 6 if crops <= set(TURF) else 7
    animals = values(tags, ('animal', 'livestock', 'animal_keeping'))
    paddock = (landuse == 'paddock' or tags.get('meadow') == 'paddock' or
               tags.get('animal_keeping:type') == 'paddock' or tags.get('paddock') in ('yes', 'horse'))
    if paddock or (landuse in GRAZE and animals.intersection(KEEPING)):
        if surface in EXCLUDED_SURFACE:
            return 8
        horse_cue = animals.intersection(KEEPING) or tags.get('sport') == 'equestrian' or tags.get('paddock') == 'horse'
        return 5 if horse_cue else 4
    if landuse in GRAZE and animals.intersection(FARM_STOCK):
        return 6
    if landuse in GRAZE and tags.get('meadow') in ('agricultural', 'hay'):
        return 6
    if landuse == 'pasture' or (landuse in GRAZE and tags.get('meadow') in ('pasture', 'perpetual')):
        return 4
    if natural == 'grassland':
        return 2
    return 0


def signature(source):
    stat = source.stat()
    return dict(name=source.name, size=stat.st_size, mtime=stat.st_mtime_ns, revision=REVISION)


def reuse(dest, spec):
    if not dest.is_file():
        return None
    with closing(sqlite3.connect(dest.resolve().as_uri() + '?immutable=1', uri=True)) as db:
        info = dict(db.execute('SELECT key,value FROM meta'))
    return json.loads(info['stats']) if json.loads(info['source']) == spec else None


def extract(job):
    source, folder = job
    target = folder / f'{source.name.removesuffix(".osm.pbf")}.sqlite'
    spec = signature(source)
    existing = reuse(target, spec)
    if existing is not None:
        return source.name, existing
    begin = time.monotonic()
    processor = osmium.FileProcessor(source, thread_pool=osmium.io.ThreadPool(1))
    selector = osmium.filter.KeyFilter(*OSM_KEYS)
    processor.with_locations('flex_mem').with_areas(selector)
    processor.with_filter(osmium.filter.EntityFilter(osmium.osm.AREA)).with_filter(selector)
    temp = target.with_suffix('.part')
    temp.unlink(missing_ok=True)
    count = Counter()
    sql = 'INSERT INTO poly VALUES (?,?,?,?,?)'
    try:
        with closing(sqlite3.connect(temp)) as db:
            db.executescript('''
                PRAGMA journal_mode=OFF;
                PRAGMA synchronous=OFF;
                CREATE TABLE poly (id INTEGER PRIMARY KEY, version INTEGER, code INTEGER, area REAL, wkb BLOB);
                CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT NOT NULL);
            ''')
            for entity in processor:
                code = classify(entity.tags)
                if not code:
                    continue
                try:
                    polygon = shapely.from_wkb(FACTORY.create_multipolygon(entity))
                    polygon = shapely.transform(polygon, PROJECTION.transform, interleaved=False)
                    if not shapely.is_valid(polygon):
                        polygon = shapely.make_valid(polygon, method='structure', keep_collapsed=False)
                except (RuntimeError, ValueError, osmium.InvalidLocationError, shapely.errors.GEOSException):
                    count['invalid_geometry'] += 1
                    continue
                area = polygon.area
                if area < 4 or area > 4e8 or polygon.is_empty:
                    count['outside_area_bounds'] += 1
                    continue
                osm_id = entity.orig_id() * 2 + int(not entity.from_way())
                db.execute(sql, (osm_id, entity.version, code, area, shapely.to_wkb(polygon)))
                count[f'code_{code}'] += 1
            count['elapsed_s'] = round(time.monotonic() - begin, 2)
            db.executemany('INSERT INTO meta VALUES (?,?)', [('source', json.dumps(spec)), ('stats', json.dumps(count))])
            db.commit()
        temp.replace(target)
    except BaseException:
        temp.unlink(missing_ok=True)
        raise
    return source.name, dict(count)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('osm', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--jobs', type=int, choices=(1, 2, 3), default=2)
    parser.add_argument('--region', action='append', help='Select regional stem(s) for a small check')
    options = parser.parse_args()
    files = sorted(options.osm.glob('*.osm.pbf'), key=lambda f: (-f.stat().st_size, f.name))
    if options.region:
        wanted = set(options.region)
        files = [f for f in files if f.name.removesuffix('.osm.pbf') in wanted]
        assert len(files) == len(wanted)
    if not files:
        parser.error('No PBF inputs selected')
    options.output.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(options.jobs) as pool:
        futures = [pool.submit(extract, (source, options.output)) for source in files]
        for future in as_completed(futures):
            name, counts = future.result()
            print(name, counts, flush=True)


if __name__ == '__main__':
    main()
