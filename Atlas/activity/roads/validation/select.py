#!/usr/bin/env python3
"""Select survey gates by geometry and route identity, without passage counts."""

import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path

import numpy as np

from reference import stable


def load_geometry(source,output):
    schema=json.loads((source/'compiled.json').read_bytes())
    offsets=np.cumsum([0,*[schema[a]['gates'] for a in ('Pilot','XC','Atlas')]])
    tags=np.load(source/'match.npy',mmap_mode='r')
    assert offsets[-1]==len(tags)
    grouped=defaultdict(list)
    with (output/'geometry.tsv').open() as stream:
        for row in csv.DictReader(stream,delimiter='\t'):
            float_cols=('arc','length','distance','x','y','dx','dy','straight','leftEdge','peak','weight')
            g={k:float(v) if k in float_cols else int(v) for k,v in row.items()}
            offset=offsets[g['part']]
            wanted=[offset+g[k] for k in ('localGate','prevGate','nextGate')]
            a=tags[wanted]
            g['osm']=[int(x) for x in a['ref']]
            g['way']=int(a[0]['way'])
            g['osmWidthDm']=int(a[0]['width'])
            g['osmType']=int(a[0]['tag'])
            g['osmLanes']=int(a[0]['lanes'])
            g['osmRamps']=int(16<=a[0]['tag']<=20 or bool(a[0]['flags']&64))
            grouped[g['site']].append(g)
    return grouped


def fits_road(site,g):
    cls=site['kind']
    signed=site['code']
    if cls=='M':return 1<=g['kind']<=2 and signed in g['osm']
    if cls=='A':return 2<=g['kind']<=4 and signed in g['osm']
    if cls=='B':return 3<=g['kind']<=6 and signed in g['osm']
    if signed and signed in g['osm']:return g['kind']>=5
    return g['kind']>=5 and all(k//10000 not in (1,2,3) for k in g['osm'])


def counterpart(a,b):
    alignment=a['dx']*b['dx']+a['dy']*b['dy']
    dx,dy=b['x']-a['x'],b['y']-a['y']
    along=abs(dx*a['dx']+dy*a['dy'])
    aside=abs(dx*a['dy']-dy*a['dx'])
    return alignment<-.933 and along<17.5 and 3.3<aside<58. and math.hypot(dx,dy)<60.


def choose(site,available):
    if not available:return [],'Outside route footprint or missing geometry'
    same=[g for g in available if fits_road(site,g) and not (g['flags']&24 or g['osmRamps'])]
    if not same:return [],'Road identity absent or only ramps/roundabouts'
    local=[g for g in same if g['owner']==g['part']]
    if not local:return [],'Geometry belongs to another world section'
    short=site['kind'] in ('Minor','B')
    distance=30. if short else 47.
    reasonable=[g for g in local if (g['straight']>.79 and g['leftEdge']>(10. if short else 19.)) and g['distance']<distance]
    if not reasonable:return [],'Close route end or curve, or count point offset'
    score=lambda a: a['distance']+(0. if a['osm'][0]==site['code'] or site['code']==0 else 12.)
    a=min(reasonable,key=score)
    if short and not site['code']:
        # A close crossing of two equally plausible unsigned roads does
        # not support a location-specific count comparison.
        for b in reasonable:
            if b['key']==a['key'] or counterpart(a,b) or a['way'] and b['way']==a['way']:continue
            if b['distance']<a['distance']+6. and abs(a['dx']*b['dx']+a['dy']*b['dy'])<.88:
                return [],'Ambiguous unsigned junction'
    if not a['one']:return [a],'Two-way centreline'
    options=[b for b in reasonable if b['one'] and b['key']!=a['key'] and counterpart(a,b)]
    if options:
        b=min(options,key=lambda g: abs(g['distance']-a['distance'])+.45*score(g))
        return sorted([a,b],key=lambda g:(g['part'],g['index'])),'Paired one-way carriageways'
    if site['kind']=='M' or a['flags']&1:return [],'Opposite carriageway unresolved'
    return [a],'Sole one-way route, directional evidence required'


def cohort(rows,primary=95):
    keep={}
    by_bucket=defaultdict(list)
    for r in rows:
        by_bucket[r['bucket'],r['quality']].append(r)
    for bucket,available in sorted(by_bucket.items()):
        geography=Counter()
        used=0
        max_here=9 if bucket[1]=='Counted' else 6
        for r in sorted(available,key=lambda x:stable(x['site'])):
            if r['match'].startswith('Sole') or geography[r['region']]>=2:continue
            keep[r['site']]=r
            geography[r['region']]+=1
            used+=1
            if used>=max_here or len(keep)>=primary:break
    return keep


def add_cases(rows,keep):
    def insert(available,n,label):
        for r in available[:n]:
            keep[r['site']]=r
            r.setdefault('diagnostics',[]).append(label)
    rest=sorted(rows,key=lambda x:stable(x['site']))
    for area in (0,1):
        available=[r for r in rest if r['gates'][0]['part']==area and not r['match'].startswith('Sole')]
        insert(available,10,'Pilot' if area==0 else 'XC')
    insert([r for r in rest if r['boundary'] and not r['match'].startswith('Sole')],8,'Boundary')
    insert(sorted([r for r in rest if r['kind']=='M'],key=lambda a:-a['daily'][0]),8,'High-volume motorway')
    insert(sorted([r for r in rest if r['kind'] in ('Minor','B') and not r['match'].startswith('Sole')],
                  key=lambda a:a['daily'][0]),8,'Low-volume minor')
    insert([r for r in rest if len(r['gates'])==2 and r['kind'] in ('A','B') and any(g['lanes']==1 for g in r['gates'])],10,
           'Paired A/B carriageways with a single lane')
    insert([r for r in rest if r['match'].startswith('Sole') and r['quality']=='Counted'],7,'Direction check only')


def main(source,output):
    population=json.loads((output/'pool.json').read_bytes())
    groups=load_geometry(source,output)
    accepted=[]
    rejection=Counter()
    sampled=Counter()
    mapped=Counter()
    for r in population['points']:
        sampled[r['bucket']]+=1
        a,status=choose(r,groups.get(r['site'],[]))
        if not a:
            rejection[status]+=1
            continue
        mapped[r['bucket']]+=1
        r['gates']=a
        r['match']=status
        accepted.append(r)
    keep=cohort(accepted)
    representative=set(keep)
    add_cases(accepted,keep)
    routes=sorted(keep.values(),key=lambda r:r['site'])
    frame_scan=[r['site'] for label in ('M','A','B','Minor') for r in
                [next((r for r in routes if r['kind']==label and not r['match'].startswith('Sole')),None)] if r]
    frame_scan.extend([r['site'] for r in routes if r['gates'][0]['part']==0][:3])
    for r in routes:r['representative']=r['site'] in representative
    (output/'sites.json').write_text(json.dumps(dict(sites=routes,geometry=dict(pool=len(population['points']),matched=len(accepted),
                  sampled=sampled,mapped=mapped,rejections=rejection),),separators=(',',':'))+'\n')
    (output/'gates.in').write_text(''.join(f"{r['site']} {g['part']} {g['index']} {g['arc']:.7f} {int(r['site'] in frame_scan)}\n"
                                           for r in routes for g in r['gates']))
    print('Selected',len(routes),'sites across',len({r['region'] for r in routes}),'regions with',
          sum(len(r['gates']) for r in routes),'gates. Main sample',len(representative),'sites.',dict(rejection))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('road_inputs',type=Path)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    main(a.road_inputs,a.output)
