"""Verify close, repeatable flight views of swimmer groups."""
from __future__ import annotations

import argparse
from collections import defaultdict
from itertools import product
import json
import math
from pathlib import Path
import subprocess

import numpy as np

from bake import HIT, RESOURCES
from pool_birds import variate
from routes import ORIGIN
from survey import CHECK


def swimmer(p, t):
    phase = math.tau * (t / p['period'] + variate(p['key'] + 845))
    cosine, sine = math.cos(p['bearing']), math.sin(p['bearing'])
    u, v = np.array([cosine, sine]), np.array([-sine, cosine])
    loc = np.array([p['e'],p['n']]) + p['a']*math.cos(phase)*u + p['b']*math.sin(phase)*v
    along = -p['a']*math.sin(phase)*u + p['b']*math.cos(phase)*v
    return np.r_[loc,p['z']], along/np.linalg.norm(along)


def region(p):
    # Broad geographical groups for the review. Border classification is
    # deliberately limited to these interiors.
    e,n = p['e'],p['n']
    if n>642000.:return 'Scotland'
    if 178000.<n<365000. and e<298000.:return 'Wales'
    if e>335000. and n<580000.:return 'England'
    return None


def prepare(pools):
    by_role = defaultdict(list)
    for p in pools:
        country = region(p)
        if country:
            role = 'swan-family' if p['young'] else p['species'].replace(' ','-')
            by_role[(country,role)].append(p)
    probes, cases = [], []
    for (country,role), options in sorted(by_role.items()):
        ranked = sorted(options,key=lambda p:(-min(42.,p['clearance']),p['key']))
        for p in ranked[:6]:
            cycles = (92.,229.,347.)
            for t,fore,port in product(cycles,(-.33,.57),(-1.,1.)):
                a,front = swimmer(p,t)
                b,later = swimmer(p,t+6.)
                side = np.array([-front[1],front[0]])
                target_a = a-np.r_[front*min(1.33,.49*(p['adults']+p['young'])),0.]
                target_b = b-np.r_[later*min(1.33,.49*(p['adults']+p['young'])),0.]
                target_a[2] += .36
                target_b[2] += .36
                eye = a+np.r_[front*fore*8.+side*port*8.,5.35 if role.startswith('swan') else 4.9]
                rays=[eye]
                for target,forward in ((target_a,front),(target_b,later)):
                    for shift in (0.,-1.9,.85):
                        bird=target+np.r_[forward*shift,0.]
                        rays.extend(eye+(bird-eye)*np.linspace(.035,.938,15)[:,None])
                probes.extend(rays)
                cases.append((country,role,p,t,eye,target_a,target_b,np.asarray(rays)))
    return np.asarray(probes),cases


def angles(target, eye):
    dx,dy,dz = target-eye
    return math.degrees(math.atan2(dx,dy))%360., math.degrees(math.atan2(dz,math.hypot(dx,dy)))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--resources',type=Path,default=RESOURCES)
    parser.add_argument('--probe',type=Path,default=CHECK/'terrain-samples')
    parser.add_argument('--output',type=Path,default=CHECK/'new')
    args=parser.parse_args()
    pools=json.loads((args.output/'pool-report.json').read_text())['sites']
    probes,cases=prepare(pools)
    xy=args.output/'pool-views.xy';result=args.output/'pool-views.hits'
    probes[:,:2].astype('<f8').tofile(xy)
    subprocess.run([args.probe,args.resources,xy,result],check=True)
    hits=np.fromfile(result,dtype=HIT).reshape(len(cases),91)
    best={}
    for case,hit in zip(cases,hits):
        country,role,p,t,eye,a,b,rays=case
        canopy=((hit['bits']>>16)&255)*.25
        ground=np.maximum(hit['z'],hit['coarse'])+canopy
        clearance=float(np.min(rays[:,2]-ground))
        if not (hit['pitch']>0).all() or clearance<.26 or not ((hit['bits']&255)<128).all():continue
        score=clearance+.017*min(30.,p['clearance'])+.12*(p['label']!='Mapped freshwater')
        key=(country,role)
        if key not in best or score>best[key][0]:best[key]=(score,clearance,case)
    report=[]
    with (args.output/'pool-views.list').open('w') as list_file,(args.output/'pool-test-cases.txt').open('w') as test_file:
        for (_,clearance,case) in best.values():
            country,role,p,t,eye,a,b,_=case
            tag=country.lower()+'_'+role.replace('-','_')
            x,y=eye[:2]-ORIGIN
            for i,target in enumerate((a,b)):
                yaw,tilt=angles(target,eye)
                name=f"{tag}_{'AB'[i]}"
                print(f'{name} {x:.3f} {y:.3f} 10 {yaw:.4f} {tilt:.4f} 48 1440 176 12 V {t+6.*i:.3f} {eye[2]:.3f}',file=list_file)
            print(p['key'],p['e']-ORIGIN[0],p['n']-ORIGIN[1],p['z'],t,x,y,eye[2],file=test_file)
            report.append({'label':tag,'site':p['label'],'near_water_clearance':round(clearance,3),
                           'bng_centre':[p['e'],p['n']],'key':p['key'],'t0':t,'t1':t+6.,'eye':[x,y,eye[2]]})
    (args.output/'pool-views.json').write_text(json.dumps(report,indent=2)+'\n')
    if len(report)<8:raise RuntimeError(f'Only {len(report)} verified flight subjects')
    print(f'{len(report)} verified swimmer groups, each with two movie-ready flight frames.')


if __name__=='__main__':
    main()
