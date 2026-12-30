"""Cross-country structures, anchored cable spans and landmark geometry.

Source geometry © OpenStreetMap contributors, via Geofabrik under ODbL 1.0.
Physical dimensions without usable tags are illustrative. This is a scenery
product for recreational simulation, unsuitable for navigation or training.
"""
import collections
import hashlib
import json
import math
import os
import re
import struct
from pathlib import Path

import numpy as np
from pyproj import Transformer
from scipy.spatial import cKDTree

from survey import HERE, WORK, read_survey, panels
from maps import original

PACK=Path(os.environ.get("XC_PACK",WORK/"pack/XC"))
BLOCKS=set(map(tuple,panels()))
TOWER,MAST,LATTICE,CHIMNEY,TANK,WIND,POLE,LOOKOUT,LIGHT=range(60,69)
NAMES=("pylon","mast","lattice tower","chimney","water tower","wind turbine","wood pole","lookout","floodlight")
# Bit flags used by the runtime and the source report.
HEIGHT=1
POINT=2
LOW_ARM=4
RATED=8
LIDAR=16
SITE=struct.Struct('<fffffBBH')
WIRE=struct.Struct('<IIB3x')
ORIGIN=(502000,108000)


def usable(tags):
    return (tags.get("location") not in ('roof','rooftop','underground','underwater','indoor')
            and all(tags.get(k) in (None,'no','false') for k in ('disused','demolished','abandoned','razed','construction')))


def metres(value):
    if not value:return 0.
    a=re.fullmatch(r"\s*([\d.]+)\s*(m|ft|feet|')?\s*",str(value).lower().replace(',','.'))
    if not a:return 0.
    try:return float(a[1])*(.3048 if a[2] in ("ft","feet","'") else 1.)
    except ValueError:return 0.


def power(value):
    if not value:return 0.
    a=re.fullmatch(r"\s*([\d.]+)\s*(mw|kw|w)\s*",value.lower().replace(',','.'))
    if not a:return 0.
    try:return float(a[1])*{'mw':1000.,'kw':1.,'w':.001}[a[2]]
    except ValueError:return 0.


def footprint(x,y):
    sw=460000+int((x-460000)//12000)*12000,91800+int((y-91800)//12000)*12000
    return sw in BLOCKS and not original(x,y)


def inside(a,b,r):
    # Account for crossarms, rotating blade envelope and conductor offsets.
    # A support centre outside the legacy map can still project back into it.
    return all(footprint(x,y)
               for x in (min(a[0],b[0])-r,max(a[0],b[0])+r)
               for y in (min(a[1],b[1])-r,max(a[1],b[1])+r))


def key(x,y):
    return round(x*100),round(y*100)


def point(k):
    # Test membership after float32 conversion, exactly as at runtime.
    return tuple(float(np.float32(c*.01-p))+p for p,c in zip(ORIGIN,k))


def axis(a,b):
    dx=b[0]-a[0];dy=b[1]-a[1]
    q=dx*dx+dy*dy
    return (dx*dx-dy*dy)/q,2*dx*dy/q


def landmarks(meta,nodes):
    result=[]
    turbines=[(x,y) for _,kind,x,y,h in nodes if kind==WIND]
    tree=cKDTree(turbines) if turbines else None
    for ident,kind,x,y,h in nodes:
        if kind==TOWER:continue
        tags=meta.get(str(ident),{})
        x,y=point(key(x,y))
        if not usable(tags) or not footprint(x,y):continue
        typ=tags.get('tower:type',tags.get('mast:type',''))
        if kind in (MAST,LATTICE):
            # Avoid a second marker over the architectural models. A church
            # belfry or castle tower should never receive aerial panels.
            if typ in ("church","spire","bell_tower","minaret","defensive"):continue
            form=tags.get("tower:construction","")
            if typ=="lighting":kind=LIGHT
            elif typ=="chimney":kind=CHIMNEY
            elif typ=="water":kind=TANK
            elif typ in ("observation","watchtower","lookout","clock"):kind=LOOKOUT
            elif form in ("monopole","tube","mast","pole","guyed_tube","tubular"):kind=MAST
            elif form in ("lattice","guyed_lattice","lattice_steel"):kind=LATTICE
            elif form in ("stone","brick","building") and not typ:kind=LOOKOUT
            elif form in ("concealed","microcell","fake_tree"):continue
        seed=(ident*2654435761)&0xffffffff
        unit=seed/4294967296.
        theta=math.tau*unit
        measured=metres(tags.get("height")) if tags else h
        dims={MAST:(3,335,17.+unit*11.),LATTICE:(6,335,26.+unit*16.),CHIMNEY:(3,245,11.+unit*6.),
              TANK:(5,75,19.+unit*8.),LOOKOUT:(4,160,11.+unit*7.),LIGHT:(4,86,13.+unit*6.)}
        flags=POINT
        rotor=0.
        if kind==WIND:
            theta=math.radians(219.)+.18*(unit-.5)
            kw=power(tags.get('generator:output:electricity'))
            _,b=tree.query((x,y),k=2)[0]
            estimated=107.+unit*8. if 110.<b<1200. else 28.+unit*13.
            if kw:
                estimated=min(178.,10.+2.55*math.sqrt(kw));flags|=RATED
            lo,hi=5.,275.
            rotor=.5*metres(tags.get('rotor:diameter',tags.get('generator:diameter')))
            hub=metres(tags.get('height:hub'))
            if hub and rotor and lo<hub+rotor<hi:estimated=hub+rotor
        else:lo,hi,estimated=dims[kind]
        if lo<=measured<=hi:flags|=HEIGHT
        height=measured if flags&HEIGHT else estimated
        if kind==WIND:
            if not (.18*height<rotor<.46*height):rotor=.375*height
        if not inside((x,y),(x,y),max(10.5,rotor+9.5)):continue
        result.append((x,y,height,theta,rotor,kind,flags,seed&65535))
    return result


def make():
    nodes,ways=read_survey()
    sources=json.loads((HERE/'sources.json').read_text())
    if set(map(tuple,sources["region"]))!=BLOCKS:
        raise ValueError("Source coverage changed. Repeat survey.py and attributes.py.")
    meta=json.loads((HERE/'attributes.json').read_text())
    sites=landmarks(meta['catalog'],nodes)
    towers={}
    for i,k,x,y,h in nodes:
        if k!=TOWER:continue
        tags=meta['catalog'].get(str(i),{})
        if not usable(tags):continue
        p=key(x,y)
        if inside(point(p),point(p),10.5):
            towers[p]=metres(tags.get("height")) if tags else h
    poles=meta.pop('poles')
    ll=np.asarray([(u,v) for u,v,h in poles])
    xy=Transformer.from_crs('EPSG:4326','EPSG:27700',always_xy=True).transform(*ll.T)
    # Only nodes actually used by this map's linework are instantiated.
    timber={key(x,y):metres(row[2]) for x,y,row in zip(*xy,poles)}
    del ll,xy,poles
    edges={}
    supports={}
    for ident,kind,g in ways:
        attrs=meta['line'].get(str(ident),{})
        if not usable(attrs):continue
        voltage=max([int(v) for v in re.findall(r'\d+',attrs.get('voltage','0'))] or [0])
        pts=[key(float(x),float(y)) for x,y in g]
        for a,b in zip(pts,pts[1:]):
            if a>b:a,b=b,a
            if a==b or (a,b) in edges:continue
            distance=math.hypot(a[0]-b[0],a[1]-b[1])*.01
            if distance<12 or distance>615:continue
            ca,cb=point(a),point(b)
            # Do not turn arbitrary line-shape vertices into pilot obstacles.
            # Both endpoints must be explicitly mapped supports.
            if (a not in timber and a not in towers) or (b not in timber and b not in towers):continue
            high=a in towers and b in towers
            # The complete box avoids cables crossing the old elbow, or
            # cutting a corner of an unbuilt tile between valid endpoints.
            if not inside(ca,cb,10.5 if high else 1.75):continue
            if distance>(615. if high else 260.):continue
            if not high and distance<16.:continue
            edges[a,b]=int(high)
            c,s=axis(a,b)
            for k in (a,b):
                d=supports.setdefault(k,[0.,0.,0.,0,0])
                d[0]+=c;d[1]+=s;d[2]=max(d[2],distance);d[3]=max(d[3],voltage)
                if not high:d[4]|=LOW_ARM
    # Towers may be seen where a span leaves this pack, even with no
    # eligible cable. Tiny power cabinets with a tower tag are not pylons.
    for k,h in towers.items():
        if not (0.<h<7.):supports.setdefault(k,[0.,0.,0.,0,0])
    refs={}
    for k,(c,s,dist,volts,flags) in sorted(supports.items()):
        x,y=point(k)
        seed=(k[0]*73856093 ^ k[1]*19349663)&65535
        flags|=POINT
        if k in towers:
            kind=TOWER
            tagged=towers[k]
            # Visual voltage classes only. Towers and sag are not an
            # engineering model or a verified obstacle-height dataset.
            guess=45. if volts>=300000 else 39. if volts>=200000 else 30. if volts>=100000 else 23. if volts else 31.
            if not volts and dist:guess=max(21.,min(45.,dist*.105))
            if volts:flags|=RATED
            if 12.<=tagged<=220.:flags|=HEIGHT
        else:
            kind=POLE
            tagged=timber[k]
            guess=12. if volts>=33000 else 9.8 if volts>=6000 else 8.7
            if volts:flags|=RATED
            if 5.<=tagged<=28.:flags|=HEIGHT
        height=tagged if flags&HEIGHT else guess
        refs[k]=len(sites)
        sites.append((x,y,height,.5*math.atan2(s,c),0.,kind,flags,seed))
    links=[(refs[u],refs[v],high) for (u,v),high in sorted(edges.items())]
    return sites,links


def write(sites,links,directory=PACK):
    directory.mkdir(exist_ok=True,parents=True)
    tmp=directory/'Structures.part'
    out=directory/'Structures.bin'
    counts=collections.Counter()
    with tmp.open('wb') as f:
        f.write(struct.pack('<8sII',b'OSXCPOW1',len(sites),len(links)))
        for x,y,h,theta,r,k,flags,seed in sites:
            if not footprint(x,y):raise ValueError((x,y))
            f.write(SITE.pack(x-502000,y-108000,h,theta,r,k,flags,seed))
            counts[NAMES[k-60]]+=1
            if flags&HEIGHT:counts['tagged height']+=1
            if flags&LIDAR:counts['estimated from EA returns']+=1
        for i,j,high in links:
            f.write(WIRE.pack(i,j,high))
            counts['transmission span' if high else 'distribution span']+=1
    if tmp.stat().st_size!=16+len(sites)*24+len(links)*12:
        raise ValueError("Short structure file")
    tmp.replace(out)
    report=dict(counts=counts,sites=len(sites),spans=len(links),bytes=out.stat().st_size,
                sha256=hashlib.sha256(out.read_bytes()).hexdigest())
    (HERE/'build.json').write_text(json.dumps(report,sort_keys=True,indent=2)+'\n')
    print(json.dumps(report,indent=2),flush=True)


if __name__=='__main__':write(*make())
