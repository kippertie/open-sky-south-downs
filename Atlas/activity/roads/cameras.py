"""Select and frame reproducible moving actors from audit.cpp's own poses.
The simulator checks the requested journey, season and route on the real deck.
"""
from __future__ import annotations
import argparse,csv,json,math
from pathlib import Path
from typing import NamedTuple

class Aim(NamedTuple):
    place:str
    model:str
    n:int=0
    bearing:float=-132.
    distance:float=22.
    elevation:float=8.
    fov:float=52.
    style:int=-1
    lane:int=0
    width:int=1440
    drift:float=0.

def body(model,seed):
    if model in ('artic','rigid'):
        if model=='artic' and seed%42==39:return 5
        if model=='rigid':
            rare={33:5,26:6,8:7,17:7}.get(seed%57)
            if rare:return rare
        m=seed%24
        return 0 if m<8 else 1 if m<13 else 2 if m<17 else 3 if m<(21 if model=='artic' else 19) else 4
    if model=='delivery':return 2 if seed%5==2 else 1 if seed%13==10 else 0
    if model in ('coach','bus','double'):return seed&1
    if model in ('fire','ambulance'):return 0
    return seed

def choose(rows,a):
    def test(r,style=True):
        if r['site']!=a.place or r['model']!=a.model or abs(int(r['seconds']))>21000:return False
        if a.lane!=-1 and int(r['lane'])!=a.lane:return False
        if style and a.style>=0:
            if body(a.model,int(r['style']))!=a.style:return False
        return True
    opts=[r for r in rows if test(r)]
    if not opts:opts=[r for r in rows if test(r,False)]
    if not opts:raise ValueError(a)
    return opts[a.n%len(opts)]

def camera(name,a,p):
    t=float(p['seconds'])
    car=a.model
    train=car in ('diesel','electric','intercity','heritage','tram','freight')
    walk=car in ('horse','hiker','walker','cycle')
    high=car in ('artic','bus','coach','double','rigid','fire','delivery','ambulance')
    z=1.89 if high else 2.41 if train else .95 if walk else .751
    x,y,hx,hy,tx,ty=(float(p[k]) for k in ('x','y','hx','hy','tx','ty'))
    if car=='artic':
        x-=tx*5.24;y-=ty*5.24
    elif train:
        x-=hx*2.61;y-=hy*2.61
    elif walk:
        x-=hx*.55;y-=hy*.55
    x+=a.drift*hx;y+=a.drift*hy
    phi=math.atan2(hx,hy)+math.radians(a.bearing)
    e=x+502000-a.distance*math.sin(phi);n=y+108000-a.distance*math.cos(phi)
    pitch=-math.degrees(math.atan2(a.elevation,a.distance))
    yaw=math.degrees(phi)%360
    return f"{name} {e:.3f} {n:.3f} {a.elevation+z:.3f} {yaw:.4f} {pitch:.4f} {a.fov:.3f} {a.width} 172 12 R {t:.5f} -9999 {p['route']} {p['id']} 0 {a.elevation+z:.4f}"

def generate(folder,spec,world=False):
    with (folder/('roads/world/poses.csv' if world else 'roads/poses.csv')).open()as h:rows=list(csv.DictReader(h))
    cameras=[];selected={}
    for name,args in spec.items():
        a=Aim(*args)
        p=choose(rows,a)
        selected[name]={**p,'request':a._asdict()}
        cameras.append(camera(name,a,p))
    return cameras,selected

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('folder',type=Path)
    parser.add_argument('name')
    parser.add_argument('--world',action='store_true')
    args=parser.parse_args()
    base=args.folder/args.name
    cameras,selected=generate(args.folder,json.loads(base.with_suffix('.json').read_text()),args.world)
    base.with_suffix('.list').write_text('\n'.join(cameras)+'\n')
    base.with_suffix('.meta').write_text(json.dumps(selected,indent=2)+'\n')
