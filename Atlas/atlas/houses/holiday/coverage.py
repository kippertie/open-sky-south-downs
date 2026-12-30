"""Audit mapped holiday-building coverage against existing 12 km roof plans.

Reads only roof tiles containing explicitly mapped holiday structures. Writes
an aggregate report without OSM IDs or site names.
"""
from __future__ import annotations
import argparse,json,math,sqlite3,statistics
from collections import Counter,defaultdict
from pathlib import Path
import numpy as np
import shapely as sh
from ..pack import name
from ..decorate import plans,rectangles
from functools import lru_cache

GRID_E,GRID_N,STEP=64000,-4200,12000
REGIONS={
 'southern coast':(410000,93000,32000), 'Isle of Wight':(450000,86000,24000),
 'Jurassic coast':(370000,79000,33000), 'Welsh ridges':(275000,300000,70000),
 'Kent':(620000,150000,35000), 'south Hampshire':(445000,105000,27000),
 'East Sussex':(550000,105000,30000), 'Scotland':(290000,750000,230000),
}
def block(x,y): return GRID_E+((int(x)-GRID_E)//STEP)*STEP,GRID_N+((int(y)-GRID_N)//STEP)*STEP
@lru_cache(maxsize=24)
def unpack(path):
    if not path.is_file():return np.empty((0,8))
    return plans(path.read_bytes(),path.name=='Downs.bin')[2]

def candidates_at(houses,x,y,geoms):
    # Include any cross-boundary plan, plus the 24 x 9 km Downs core.
    lo,south,hi,north=sh.total_bounds(geoms)
    t=[]
    for u in (x-STEP,x,x+STEP):
        if u>hi+264 or u+STEP<lo-264:continue
        for v in (y-STEP,y,y+STEP):
            if v>north+264 or v+STEP<south-264:continue
            t.append(unpack(houses/(name(u,v)+'.roof')))
    if hi>501736 and lo<526264 and north>107736 and south<117264:
        t.append(unpack(houses/'Downs.bin'))
    a=np.concatenate(t)
    span=.51*np.hypot(a[:,3],a[:,4])
    return a[(a[:,0]+span>=lo)&(a[:,0]-span<=hi)&(a[:,1]+span>=south)&(a[:,1]-span<=north)]

def main():
    p=argparse.ArgumentParser();p.add_argument('--db',type=Path,required=True);p.add_argument('--houses',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    with sqlite3.connect(a.db) as db:
        rows=db.execute("select kind,subtype,geometry from feature where kind='structure'").fetchall()
    grouped=defaultdict(list);polygon_features=0;excluded=Counter()
    for kind,sub,g in rows:
        geom=sh.from_wkb(g)
        if geom.geom_type not in ('Polygon','MultiPolygon') or geom.area<=0:excluded[sub]+=1;continue
        if not geom.is_valid:geom=sh.make_valid(geom)
        polygon_features+=1
        cx,cy=geom.centroid.x,geom.centroid.y;x,y=block(cx,cy)
        grouped[(x,y)].append((sub,geom))
    totals=Counter();sizes=Counter();tiles=[];use_counts=defaultdict(Counter);substats=defaultdict(Counter);orientation=defaultdict(list)
    for (x,y),items in sorted(grouped.items()):
        geoms=np.array([g for _,g in items],dtype=object);subs=np.array([s for s,_ in items])
        bays=candidates_at(a.houses,x,y,geoms);polys=rectangles(bays)
        tree=sh.STRtree(polys) if len(polys) else None
        n=len(items);total=len(bays);counts=Counter();sizes_tile=Counter();per_use=defaultdict(Counter);tile_use=Counter();roof_hits=Counter();best=np.zeros(n);partial=np.zeros(n);shared=[];shared_features=set()
        if tree is not None and n:
            ii,jj=tree.query(geoms,predicate='intersects')
            if len(ii):
                inter=sh.area(sh.intersection(geoms[ii],polys[jj]));fa=sh.area(geoms[ii]);ra=sh.area(polys[jj]);fc=inter/np.maximum(fa,1e-9);rc=inter/np.maximum(ra,1e-9)
                for q,r,vf,vr in zip(ii,jj,fc,rc):
                    if vf>.10: roof_hits[int(r)]+=1
                    if vf>partial[int(q)]:partial[int(q)]=vf
                    if vf>=.50 and vr>=.18:
                        best[int(q)]=max(best[int(q)],vf);per_use[subs[int(q)]][int(bays[int(r),5])]+=1;orientation[subs[int(q)]].append(math.degrees(bays[int(r),2])%180)
                shared=[r for r,k in roof_hits.items() if k>=2]
                # Track structures that overlap a genuinely shared current roof.
                for q,r,vf in zip(ii,jj,fc):
                    if int(r) in shared and vf>.10:shared_features.add(int(q))
        # Count every footprint even when the entire tile has zero intersections.
        for q,(sub,g) in enumerate(items):
            area=g.area; b=g.bounds;dx=b[2]-b[0];dy=b[3]-b[1];long=max(dx,dy);ratio=long/max(.1,min(dx,dy))
            band='<10' if area<10 else '10-40' if area<40 else '40-100' if area<100 else '100+'
            sizes_tile[(sub,band)]+=1
            status='matched' if best[q]>=.50 else 'partial' if partial[q]>=.15 else 'missing'
            counts[(sub,status)]+=1
            totals[(sub,status)]+=1;substats[sub][status]+=1
            if ratio>=2.8 and long>=20:substats[sub]['long_shape']+=1
            if q in shared_features:substats[sub]['in_shared_roof']+=1
        for (sub,band),v in sizes_tile.items():sizes[(sub,band)]+=v
        for sub,uses in per_use.items():use_counts[sub].update(uses);tile_use.update(uses)
        if n:
            misses=sum(v for (s,st),v in counts.items() if st in ('missing','partial'));mapped=n
            angles=[math.degrees(b[2])%180 for b in bays if b[5] in (0,7) and b[3]>=7]
            tiles.append({'x':x,'y':y,'mapped':mapped,'matched':sum(v for (s,st),v in counts.items() if st=='matched'),'partial':sum(v for (s,st),v in counts.items() if st=='partial'),'missing':sum(v for (s,st),v in counts.items() if st=='missing'),'roof_bays':total,'shared_roof_bays':len(shared),'long_shapes':sum(1 for s,g in items if max(g.bounds[2]-g.bounds[0],g.bounds[3]-g.bounds[1])>=20 and max(g.bounds[2]-g.bounds[0],g.bounds[3]-g.bounds[1])/max(.1,min(g.bounds[2]-g.bounds[0],g.bounds[3]-g.bounds[1]))>=2.8),'median_roof_axis_deg':round(float(np.median(angles)),1) if angles else None,'uses':dict(tile_use),'types':dict(Counter(subs))})
    assert sum(totals.values())==polygon_features==sum(sizes.values())==sum(t['mapped'] for t in tiles)
    assert polygon_features+sum(excluded.values())==len(rows)
    # Region-targeted block candidates with high unexplained/multi-unit counts.
    candidates=[];seen_blocks=set()
    for region,(cx,cy,radius) in REGIONS.items():
        nearby=[t for t in tiles if math.hypot(t['x']+6000-cx,t['y']+6000-cy)<=radius and t['mapped']>=4]
        nearby.sort(key=lambda t:(t['missing']+0.45*t['partial']+2*t['shared_roof_bays']+t['long_shapes'],t['mapped']),reverse=True)
        for t in nearby:
            key=(t['x'],t['y'])
            if key in seen_blocks:continue
            c=dict(t);c['region']=region;c['e']=c.pop('x')+6000;c['n']=c.pop('y')+6000;c['coverage_pct']=round(100*t['matched']/t['mapped'],1);c['angle_deg']=t['median_roof_axis_deg'];candidates.append(c)
            seen_blocks.add(key)
            if sum(1 for v in candidates if v['region']==region)>=2:break
    report={'crs':'EPSG:27700','definition':'matched: >=50% feature area and >=18% roof area; partial: >=15% feature area; missing: lower overlap or no roof. Shared roof: >=2 mapped features with >10% of each feature overlapping the same roof. Long shape: mapped bounding-box long axis >=20 m and aspect >=2.8. Point/non-polygon records are excluded from footprint coverage.','structures_in_index':len(rows),'polygon_features_analyzed':polygon_features,'non_polygon_features_excluded':len(rows)-polygon_features,'excluded_by_type':dict(excluded),'subtypes':{},'size_bands_m2':{f'{s}:{b}':v for (s,b),v in sorted(sizes.items())},'candidates':candidates,'tiles_with_features':len(tiles)}
    for sub in sorted(set(k[0] for k in totals)):
        c=substats[sub];den=sum(c[k] for k in ('matched','partial','missing'));report['subtypes'][sub]={'total':den,'matched':c['matched'],'partial':c['partial'],'missing':c['missing'],'matched_pct':round(100*c['matched']/max(1,den),1),'long_shape_count':c['long_shape'],'shared_roof_overlap_count':c['in_shared_roof']}
    report['uses_by_subtype']={s:{str(k):v for k,v in sorted(c.items())} for s,c in use_counts.items()}
    out=a.out/'coverage.json';out.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    lines=['# Holiday structures vs current roof plans','','Coverage uses mapped polygon/roof overlap; point/non-polygon records are excluded. `matched` requires at least 50% of holiday footprint area and 18% of roof area; `partial` means 15% or more of the footprint overlaps. A shared roof intersects at least two mapped structures by 10% each. Long shapes are 20 m or longer with bounding-box aspect at least 2.8. Roof use values are the existing binary plan codes.','','## Grouped type coverage','','| Type | Polygon total | Matched | Partial | Missing | Matched % | Long shapes | Shared-roof overlaps |','|---|---:|---:|---:|---:|---:|---:|---:|']
    for sub,c in report['subtypes'].items():lines.append(f"| {sub} | {c['total']} | {c['matched']} | {c['partial']} | {c['missing']} | {c['matched_pct']}% | {c['long_shape_count']} | {c['shared_roof_overlap_count']} |")
    lines+=['','## Footprint size bands (m²)','','| Type | <10 | 10–40 | 40–100 | 100+ |','|---|---:|---:|---:|---:|']
    for sub in sorted(report['subtypes']):lines.append('| '+sub+' | '+' | '.join(str(sizes.get((sub,b),0)) for b in ('<10','10-40','40-100','100+'))+' |')
    lines+=['','## Priority camera blocks','','Centers are BNG easting/northing. Angle is the median current domestic roof axis in that tile, degrees from grid east (modulo 180); it is a useful first camera bearing, not a recommended flight heading. Counts are mapped structures, with matched/partial/missing overlap totals. `uses` reports existing plan use codes among matched roofs.','','| Region | Center E,N | Block origin | Structures | Matched / partial / missing | Shared roofs | Long shapes | Axis ° | Uses |','|---|---:|---:|---:|---:|---:|---:|---:|---|']
    for c in candidates:lines.append(f"| {c['region']} | {c['e']}, {c['n']} | {c['e']-6000}, {c['n']-6000} | {c['mapped']} | {c['matched']} / {c['partial']} / {c['missing']} | {c['shared_roof_bays']} | {c['long_shapes']} | {c['angle_deg']} | {c['uses']} |")
    lines+=['','Full grouped counts and selected block details are in `coverage.json`. Source is the local holiday index and existing local roof plans including the central Downs supplement and adjacent tiles where a footprint approaches a seam.']
    (a.out/'coverage.md').write_text('\n'.join(lines)+'\n')
    print(json.dumps({'structures_in_index':len(rows),'polygon_features_analyzed':polygon_features,'tiles':len(tiles),'candidates':len(candidates),'output':str(out)},sort_keys=True))
if __name__=='__main__':main()
