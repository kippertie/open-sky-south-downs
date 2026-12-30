"""Supplement the wild survey with scrub, heath and open grass in OSM.
Each file contains the tagged closed ways in a single county extract.
"""
from pathlib import Path
import argparse
import struct
import zlib
import time
import numpy as np
import osmium
import shapely as sh
import pyproj

TAGS = [('natural', v) for v in ('scrub', 'heath', 'grassland', 'fell', 'moor')]
PROJ = pyproj.Transformer.from_crs(4326, 27700, always_xy=True)
FACTORY = osmium.geom.WKBFactory()
HEADER = struct.Struct('<qBI')


def extract(path, target):
    if target.exists():
        return
    start = time.monotonic()
    proc = osmium.FileProcessor(str(path), osmium.osm.NODE | osmium.osm.WAY)
    proc.with_locations().with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
    proc.with_filter(osmium.filter.TagFilter(*TAGS))
    data = bytearray()
    n = 0
    for way in proc:
        if len(way.nodes) < 4 or not way.is_closed() or way.tags.get('area') == 'no':
            continue
        value = way.tags['natural']
        # Both bits indicate heath, one denotes scrub or grassland alone.
        typ = 192 if value in ('heath', 'moor') else 128 if value == 'scrub' else 64
        try:
            geom = sh.from_wkb(bytes.fromhex(FACTORY.create_linestring(way)))
            p = sh.Polygon(sh.get_coordinates(sh.transform(geom, PROJ.transform, interleaved=False)))
            if not sh.is_valid(p):
                p = p.buffer(0)
            if p.is_empty or p.area < 12. or p.area > 45e6:
                continue
            wkb = p.wkb
        except (RuntimeError, ValueError, osmium.InvalidLocationError, sh.errors.GEOSException):
            continue
        data.extend(HEADER.pack(way.id, typ, len(wkb)))
        data.extend(wkb)
        n += 1
    tmp = target.with_suffix('.part')
    tmp.write_bytes(zlib.compress(data, 4))
    tmp.replace(target)
    print(path.name, n, 'areas', round(time.monotonic()-start, 2), 's', flush=True)


def cache(directory):
    seen = set()
    records = []
    for path in sorted(directory.glob('*.natural')):
        data = zlib.decompress(path.read_bytes())
        pos = 0
        while pos < len(data):
            ident, kind, length = HEADER.unpack_from(data, pos)
            pos += HEADER.size
            if ident not in seen:
                records.append((kind, data[pos:pos+length]))
                seen.add(ident)
            pos += length
        assert pos == len(data)
    assert records
    kinds, wkbs = zip(*records)
    return sh.STRtree(sh.from_wkb(wkbs)), np.array(kinds, dtype='u1')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('raw', type=Path, help='directory containing county .osm.pbf files')
    parser.add_argument('out', type=Path, help='working cache for supplemental area masks')
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    order = ['hampshire', 'berkshire', 'oxfordshire', 'wiltshire', 'west-sussex', 'surrey']
    files = list(args.raw.glob('*.osm.pbf'))
    assert files
    def rank(p):
        name = p.name.split('.')[0]
        return (order.index(name) if name in order else len(order), name)
    for path in sorted(files, key=rank):
        extract(path, args.out / (path.name.split('.')[0] + '.natural'))
