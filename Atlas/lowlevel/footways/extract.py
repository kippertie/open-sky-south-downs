"""Make a reusable, local BNG cache of OSM trail geometry and furniture."""
import argparse
from collections import defaultdict, Counter
from pathlib import Path
import re
import struct
import time
import zlib

import numpy as np
import osmium
import pyproj
import shapely as sh

HEADER = struct.Struct('<qBBBBHI')  # OSM id, class, surface, width dm, height cm, bearing, WKB bytes
TRAIL = dict(path=21, footway=21, bridleway=22, cycleway=22, track=23,
             service=24, steps=25, pedestrian=21)
BARRIER = dict(gate=1, swing_gate=1, lift_gate=1, stile=2, kissing_gate=3,
               cattle_grid=9, cycle_barrier=10)
INFO = dict(guidepost=4, board=7, map=7, route_marker=8)
RAIL = dict(fence=11, wall=14, stone_wall=14, hedge=17)
TAGSET = [('barrier', k) for k in (*BARRIER, *RAIL)] + [('highway', k) for k in TRAIL] + [
    ('amenity','bench'), ('leisure','picnic_table'), ('amenity','picnic_table'),
    *(('information', k) for k in INFO)]
PROJ = pyproj.Transformer.from_crs(4326, 27700, always_xy=True)
ORIGIN = np.array([460000,91800])
PBF = osmium.geom.WKBFactory()


def measure(text, factor):
    value = re.match(r'^(\d+(?:\.\d+)?)(?:\s*m)?$', text)
    if not value:
        return 0
    return round(min(255., float(value.group(1))*factor))


def classify(obj):
    t = obj.tags
    if t.get('indoor') == 'yes' or t.get('location') == 'underground':
        return None
    b = t.get('barrier')
    w, h = measure(t.get('width',''), 10), measure(t.get('height',''), 100)
    surface, bearing = 0, 65535
    if obj.is_node():
        k = BARRIER.get(b) or INFO.get(t.get('information'))
        if t.get('amenity') == 'bench':
            k = 5
            surface = int(t.get('backrest') == 'no')
        if t.get('leisure') == 'picnic_table' or t.get('amenity') == 'picnic_table':
            k = 6
        if not k:
            return None
        if k == 1:
            surface = int(t.get('material') in ('steel','metal','iron','aluminium')) + 2*int(b == 'lift_gate')
        d = t.get('direction','').upper()
        if d in ('N','NE','E','SE','S','SW','W','NW'):
            bearing = 45*('N','NE','E','SE','S','SW','W','NW').index(d)
        elif d.replace('.','',1).isnumeric() and d.isascii():
            bearing = round(float(d) % 360)
        geom = PBF.create_point(obj)
    else:
        if len(obj.nodes)<2 or t.get('area') == 'yes' or t.get('tunnel','no') != 'no' or t.get('bridge','no') != 'no':
            return None
        k = RAIL.get(b)
        if k:
            style = t.get('fence_type','').lower()
            mat = t.get('material','').lower()
            if k == 11:
                if style in ('wood','wooden','post_and_rail','split_rail','rail','railing_wood','ranch','horse'):
                    k = 12
                elif style in ('metal','railing','chain_link','metal_bars','wire_mesh','metal_railings','mesh') or mat in ('iron','steel','metal'):
                    k = 13
                elif style in ('wooden_privacy','palisade','closeboard','board','picket','wooden_panels'):
                    k = 16
                elif mat == 'wood' and not style:
                    k = 12
            elif k == 14:
                if t.get('wall') in ('noise_barrier','retaining_wall','sea_wall','flood_wall','seawall','castle_wall'):
                    return None
                if mat in ('brick','bricks','red_brick') or t.get('wall') == 'brick':
                    k = 15
                elif t.get('wall') in ('dry_stone','dry_stone_wall') or mat in ('stone','limestone','sandstone','dry_stone'):
                    surface = 1
        else:
            k = TRAIL.get(t.get('highway'))
            if not k:
                return None
            if t.get('footway') in ('sidewalk','crossing','traffic_island') or t.get('service') in ('parking_aisle','drive-through'):
                return None
            s = t.get('surface')
            if s in ('asphalt','paved','concrete','paving_stones','concrete:plates','sett','concrete:lanes','tarmac'):
                surface = 1
            elif s in ('gravel','fine_gravel','compacted','pebblestone','chipseal','rock','stone'):
                surface = 2
            elif s in ('grass','grass_paver','grass_pavers'):
                surface = 3
            elif s in ('dirt','earth','ground','unpaved','mud','sand','woodchips','soil'):
                surface = 4
            elif s in ('wood','metal','boardwalk'):
                surface = 5
            if t.get('bicycle') == 'designated' or t.get('horse') == 'designated':
                k = max(k,22)
            # Preserve the original classification for opening clearances.
            # For lines the unused point bearing stores the richer trail
            # profile. The low nibble selects a material, the remaining
            # bits describe wear and track construction recorded in OSM.
            grade = t.get('tracktype')
            hard = grade in ('grade1','grade2')
            soft = grade in ('grade4','grade5')
            profile = {
                'chalk':6, 'limestone':6, 'flint':6, 'crushed_limestone':6,
                'compacted':7, 'fine_gravel':7, 'hardcore':7,
                'mud':8, 'clay':8, 'sand':9, 'woodchips':10, 'wood_chips':10,
                'pebbles':2, 'stone':2, 'cobblestone':2, 'grass_and_gravel':2,
                'concrete:lanes':11, 'paving_stones':12, 'sett':12,
                'brick':12, 'bricks':12, 'concrete:plates':12, 'metal':1,
            }.get(s,surface)
            if not profile and k == 23:
                profile = 7 if hard else 4 if soft else 0
            faint = t.get('trail_visibility') in ('bad','horrible','no')
            named = t.get('designation') in ('public_footpath','public_bridleway',
                          'restricted_byway','byway_open_to_all_traffic')
            bearing = profile | hard*16 | soft*32 | faint*64 | named*128
        geom = PBF.create_linestring(obj)
    return obj.id, k, surface, w, h, bearing, bytes.fromhex(geom)


def flush(directory, rows):
    if not rows:
        return
    geom = sh.transform(sh.from_wkb([r[-1] for r in rows]), PROJ.transform, interleaved=False)
    bounds = sh.bounds(geom)
    wkb = sh.to_wkb(geom)
    rows_ok = np.flatnonzero(np.isfinite(bounds).all(1) &
        (bounds[:,0]<712050)&(bounds[:,1]<1015850)&(bounds[:,2]>63950)&(bounds[:,3]>-4250))
    lo = ((bounds[rows_ok,:2]-ORIGIN-30)//12000).astype(int)
    hi = ((bounds[rows_ok,2:]-ORIGIN+30)//12000).astype(int)
    bins = defaultdict(bytearray)
    for j,i in enumerate(rows_ok.tolist()):
        blob = HEADER.pack(*rows[i][:-1], len(wkb[i])) + wkb[i]
        for a in range(lo[j,0], hi[j,0]+1):
            for b in range(lo[j,1], hi[j,1]+1):
                bins[460000+a*12000,91800+b*12000].extend(blob)
    for (x,y), data in bins.items():
        packed = zlib.compress(data,1)
        with (directory/f'{x}_{y}.z').open('ab') as out:
            out.write(struct.pack('<I',len(packed)))
            out.write(packed)
    rows.clear()


def extract(path, cache):
    start = time.monotonic()
    name = path.name.split('.')[0]
    final = cache / name
    if final.is_dir():
        return
    tmp = cache / (name+'.tmp')
    tmp.mkdir(parents=True,exist_ok=True)
    for old in tmp.glob('*.z'):
        old.unlink()
    counts = Counter()
    proc = osmium.FileProcessor(str(path),osmium.osm.NODE|osmium.osm.WAY)
    proc.with_locations().with_filter(osmium.filter.TagFilter(*TAGSET))
    rows = []
    for obj in proc:
        try:
            row = classify(obj)
        except (osmium.InvalidLocationError, RuntimeError, ValueError, OverflowError):
            counts[0] += 1
            continue
        if not row:
            continue
        rows.append(row)
        counts[row[1]] += 1
        if len(rows)>=16000:
            flush(tmp,rows)
    flush(tmp,rows)
    tmp.replace(final)
    print(name,round(time.monotonic()-start,2),sum(counts.values()),dict(sorted(counts.items())),flush=True)


if __name__=='__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('raw',type=Path,help='directory of county .osm.pbf extracts')
    ap.add_argument('cache',type=Path)
    ap.add_argument('counties',nargs='*',help='county stems or empty for all')
    args = ap.parse_args()
    paths = [args.raw/(name+'.osm.pbf') for name in args.counties] or sorted(args.raw.glob('*.osm.pbf'))
    if not paths:
        ap.error('no .osm.pbf files')
    for p in paths:
        extract(p,args.cache)
