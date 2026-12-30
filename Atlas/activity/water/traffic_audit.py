"""Compare original and assigned hull boxes at 30-second times over one day."""

import argparse
import json
from pathlib import Path

import numpy as np
from scipy.spatial import cKDTree

from fleet_views import archived_arcs
from prepare_fleet import CHECK, ROOT, read_routes
from routes import REVERSE


def samples(routes, arcs, assignments, times):
    positions = np.full((len(times),len(routes),3),np.nan,dtype=np.float32)
    orientations = np.zeros((len(times),len(routes),2),dtype=np.float32)
    half = np.zeros((len(routes),2),dtype=np.float32)
    for i,route in enumerate(routes):
        item=assignments.get(route.key,{})
        length,beam,speed=(item.get(k,getattr(route,k)) for k in ('length','beam','speed'))
        half[i]=[length*.47,beam*.46]
        lengthwise=arcs[route.key]
        maximum=lengthwise[-1]+float(np.float32(route.idle)*np.float32(speed))
        arc=(np.float32(speed)*times+route.phase*maximum)%maximum
        visible=arc<lengthwise[-1]
        along=arc[visible]
        if route.flags&REVERSE:
            along=lengthwise[-1]-along
        positions[visible,i,:2]=np.column_stack([np.interp(along,lengthwise,v) for v in route.xy.T])
        positions[visible,i,2]=np.interp(along,lengthwise,route.z)
        u=np.column_stack([np.interp(along,lengthwise,v) for v in route.u.T])
        orientations[visible,i]=u/np.linalg.norm(u,axis=1,keepdims=True)
    return positions,orientations,half


def overlap(routes, arcs, assignments, times):
    sample,heading,half=samples(routes,arcs,assignments,times)
    hits={}
    for t,(positions,directions) in zip(times,zip(sample,heading)):
        visible=np.flatnonzero(np.isfinite(positions[:,0]))
        tree=cKDTree(positions[visible,:2])
        pairs=tree.query_pairs(110.,output_type='ndarray')
        if not len(pairs):
            continue
        i,j=visible[pairs].T
        displacement=positions[j,:2]-positions[i,:2]
        u=directions[i]; v=directions[j]
        u_across=u[:,::-1]*[-1,1]; v_across=v[:,::-1]*[-1,1]
        close=np.abs(positions[j,2]-positions[i,2])<1.25
        def dot(a,b):
            return np.einsum('ij,ij->i',a,b)
        for normal in (u,v,u_across,v_across):
            radii_i=half[i,0]*abs(dot(normal,u))+half[i,1]*abs(dot(normal,u_across))
            radii_j=half[j,0]*abs(dot(normal,v))+half[j,1]*abs(dot(normal,v_across))
            close&=abs(dot(normal,displacement)) < radii_i+radii_j
        for a,b in zip(i[close],j[close]):
            pair=(routes[a].key,routes[b].key)
            hits.setdefault(pair,[]).append(int(t))
    return hits


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--routes',type=Path,default=ROOT.parent/'assets'/'Activity'/'WaterRoutes.bin')
    p.add_argument('--cameras',type=Path,default=CHECK/'cameras.json')
    p.add_argument('--fleet',type=Path,default=CHECK/'new'/'fleet-report.json')
    p.add_argument('--report',type=Path,default=CHECK/'new'/'overlap-summary.json')
    args=p.parse_args()
    assignments={r['route_key']:r for r in json.loads(args.fleet.read_text())['assignments']}
    routes=list(read_routes(args.routes,json.loads(args.cameras.read_text())))
    arc=archived_arcs(args.routes)
    times=np.arange(0,86400,30.)
    legacy=overlap(routes,arc,{},times)
    revised=overlap(routes,arc,assignments,times)
    extra=sorted(set(revised)-set(legacy))
    dropped=sorted(set(legacy)-set(revised))
    result=dict(routes=len(routes),clock_samples=len(times),seconds_between_samples=30,
                baseline_pairs=len(legacy),baseline_events=sum(map(len,legacy.values())),
                assigned_pairs=len(revised),assigned_events=sum(map(len,revised.values())),
                additional_pairs=extra,removed_pairs=dropped)
    args.report.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
    if extra:
        raise ValueError('New hull-box intersections at the sampled times')


if __name__=='__main__':
    main()
