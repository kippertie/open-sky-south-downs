"""Verify and select repeatable in-flight camera views for assigned watercraft."""

from __future__ import annotations

import argparse
from collections import defaultdict
from itertools import product
import json
import math
from pathlib import Path
import subprocess

import numpy as np

from bake import GRID_COLS, GRID_ROWS, HIT, RECORD, RESOURCES
from prepare_fleet import CHECK, HEADER, ROOT, read_routes
from routes import MARINE, ORIGIN, REVERSE, Sea

WANTED = (
    'canal-carrier', 'canal-dayboat', 'broads-cruiser', 'traditional-punt', 'single-scull',
    'touring-kayak', 'open-canoe', 'gaff-dinghy', 'broads-gaff', 'beach-cat', 'sailing-cat',
    'creel-boat', 'stern-trawler', 'rescue-lifeboat', 'pilot-rib', 'harbour-tug',
    'fast-cat-ferry', 'sailing-barge',
)


def archived_arcs(path):
    raw = path.read_bytes()
    _, count, _, linked = HEADER.unpack_from(raw)
    start = HEADER.size + 4*(GRID_COLS*GRID_ROWS+1+linked)
    end = start + RECORD.size*count
    nodes = np.frombuffer(raw, dtype='<f4', offset=end).reshape(-1,6)
    return {key:nodes[first:first+n,3].astype(float)
            for first,n,key,*_ in RECORD.iter_unpack(raw[start:end])}


def centre(r, arc, speed, time):
    pace = np.float32(speed)
    duration = arc[-1] + float(np.float32(r.idle)*pace)
    along = (float(pace)*time+r.phase*duration) % duration
    if along>=arc[-1]:
        return None
    direction = -1 if r.flags&REVERSE else 1
    if direction<0:along=arc[-1]-along
    j = min(len(arc)-1,max(1,int(np.searchsorted(arc,along,side='right'))))
    w = (along-arc[j-1])/(arc[j]-arc[j-1])
    x,y = r.xy[j-1]*(1.-w)+r.xy[j]*w
    z = r.z[j-1]*(1.-w)+r.z[j]*w
    heading = direction*(r.u[j-1]*(1.-w)+r.u[j]*w)
    heading /= np.linalg.norm(heading)
    return np.array([x,y,z]),heading


def aims(at, eye, fov, time, label):
    dx,dy,dz=at-eye
    az=math.degrees(math.atan2(dx,dy))%360.
    tilt=math.degrees(math.atan2(dz,math.hypot(dx,dy)))
    e,n,z=eye
    return f'{label} {e:.3f} {n:.3f} 28 {az:.4f} {tilt:.4f} {fov} 1440 174 12 V {time:.3f} {z:.3f}'


def choices(args, boats, routes, distance, spec):
    probes=[]
    shots=[]
    for tag in WANTED:
        options=[r for r in boats['assignments'] if r['variant']==tag]
        options.sort(key=lambda row:(-distance[row['route_key']][-1],row['route_key']))
        for info in options[:4]:
            key=info['route_key'];r=routes[key];arc=distance[key]
            s=info['speed'];L=info['length'];B=info['beam']
            dur=float(arc[-1]);span=dur+float(np.float32(r.idle)*np.float32(s))
            for proportion in (.575,.34,.69):
                when=((dur*proportion-r.phase*span)%span)/float(np.float32(s))
                # Middle reach frames leave room for wake growth at both times.
                far=when+min(11.,max(5.,L*.65/s))
                a,f=centre(r,arc,s,when)
                other=centre(r,arc,s,far)
                if other is None:continue
                b,g=other
                y=np.array([-f[1],f[0]])
                role=spec[tag]
                high=min(role['height']*.36,3.7)
                if 'dinghy' in tag or tag in ('sailing-cat','broads-gaff','sailing-barge','beach-cat'):
                    high=min(role['height']*.28,4.3)
                target0=a+[0,0,high];target1=b+[0,0,high]
                radius=max(14.25,L*2.44,role['height']*1.9,B*2.7)
                for fore,port,raise_factor in product((-.76,-.26,.34,.77),(-1.,1.),(.46,.71,1.04)):
                    eye=a+np.r_[f*(fore*radius)+y*(port*radius),max(9.5,raise_factor*radius)]
                    blend=np.linspace(.025,.956,19)[:,None]
                    # Test bow, cabin/rig and stern sightlines at both clock samples.
                    rays=[eye]
                    for p,dir_ in ((target0,f),(target1,g)):
                        for shift in (0.,-.392,.386):
                            point=p+np.r_[dir_*shift*L,0.]
                            rays.extend(eye+(point-eye)*blend)
                    probes.extend(rays)
                    shots.append((info,r,eye,when,far,np.asarray(rays),target0,target1,fore,port))
    probes=np.asarray(probes)
    xy=args.output/'view-rays.xy'; hits=args.output/'view-rays.hits'
    probes[:,:2].astype('<f8').tofile(xy)
    subprocess.run([args.probe,args.resources,xy,hits],check=True)
    data=np.fromfile(hits,dtype=HIT).reshape(-1,115)
    ocean=Sea(args.resources/'Britain'/'Cover.bin')
    ranked=defaultdict(list)
    for shot,hit in zip(shots,data):
        info,r,eye,seconds,next_time,rays,a,b,fore,port=shot
        native=hit['pitch']>0
        if not native.all():
            if not r.flags&MARINE or not ocean.wet(rays[~native,:2]).all():continue
        canopy=((hit['bits']>>16)&255)*.25
        # The height file can classify a pier, tree or roof even if its ground
        # sample beneath it is technically wet. Clearance includes that cover.
        cover=np.maximum(hit['z'],hit['coarse'])+canopy
        wet=((hit['bits']&255)<128)|~native
        clearance=float(np.min(rays[:,2]-np.where(native,cover,0.)))
        if clearance<.50:continue
        score=min(clearance,6.)+8.0*np.mean(wet)-.039*(eye[2]-a[2])+.72*abs(fore)
        if info['variant'] in ('single-scull','traditional-punt','creel-boat'):score+=.42*abs(port)
        ranked[info['variant']].append((score,shot,clearance))
    return ranked


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--routes',type=Path,default=ROOT.parent/'assets'/'Activity'/'WaterRoutes.bin')
    p.add_argument('--old-views',type=Path,default=CHECK/'cameras.json')
    p.add_argument('--resources',type=Path,default=RESOURCES)
    p.add_argument('--probe',type=Path,default=CHECK/'terrain-samples')
    p.add_argument('--output',type=Path,default=CHECK/'new')
    args=p.parse_args()
    old=json.loads(args.old_views.read_text())
    rows={r.key:r for r in read_routes(args.routes,old)}
    arcs=archived_arcs(args.routes)
    spec={r['key']:r for r in json.loads(Path(__file__).with_name('variants.json').read_text())}
    boats=json.loads((args.output/'fleet-report.json').read_text())
    notes=choices(args,boats,rows,arcs,spec)
    report=[]
    testcases=[]
    with (args.output/'fleet-views.list').open('w') as shots:
        for tag in WANTED:
            if not notes[tag]:continue
            _,pick,clearance=max(notes[tag],key=lambda q:q[0])
            info,r,eye,t0,t1,rays,a,b,fore,port=pick
            label=f'{info["variant_id"]:02}_{tag.replace("-","_")}'
            angle=46 if info['length']<17 else 48
            print(aims(a,eye,angle,t0,label+'_A'),file=shots)
            print(aims(b,eye,angle,t1,label+'_B'),file=shots)
            p0,_=centre(r,arcs[r.key],info['speed'],t0)
            p1,_=centre(r,arcs[r.key],info['speed'],t1)
            report.append({**info,'clearance':round(clearance,3),'seconds':[round(t0,4),round(t1,4)],
                           'eye_bng':eye.tolist(),'pose_bng_a':p0.tolist(),'pose_bng_b':p1.tolist()})
            testcases.append((r.key,info['variant_id'],t0,t1,*(p0-np.r_[ORIGIN,0]),*(eye-np.r_[ORIGIN,0])))
    (args.output/'fleet-views.json').write_text(json.dumps(report,indent=2)+'\n')
    with (args.output/'fleet-cpu-cases.tsv').open('w') as f:
        for key,model,*row in testcases:
            print(key,model,*(f'{x:.6f}' for x in row),sep='\t',file=f)
    if len(report)<14:
        print('Unframed:',', '.join(tag for tag in WANTED if not notes[tag]))
        raise ValueError('Fewer than 14 independently cleared flight-view subjects')
    print(f'{len(report)} terrain-checked vessels and {len(report)*2} camera frames',flush=True)


if __name__=='__main__':
    main()
