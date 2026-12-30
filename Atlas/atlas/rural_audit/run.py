#!/usr/bin/env python3
"""Read-only corridor audit of packed rural detail.

Run from work/atlas with the Atlas environment variables documented in the
accompanying report. Reads packed Environs/.site data and Crops.tif, writes
only CSV/JSON metrics under $XC_CACHE/study/rural_audit.
"""
from __future__ import annotations
import csv, json, os, struct, sys, zlib
from collections import defaultdict, Counter
from pathlib import Path

import numpy as np
import rasterio
import shapely as sh
from rasterio.windows import Window

ATLAS = Path(os.environ.get('ATLAS_PACK', '../pack/Atlas')).resolve()
ROOT = ATLAS.parent
ENVIRONS = ROOT/'Environs'
CROPS = Path(os.environ.get('XC_CACHE', '../cache'))/'agriculture/Crops.tif'
OUT = Path(os.environ.get('XC_CACHE', '../cache'))/'study/rural_audit'
WEST, SOUTH, CELL = 64000, -4200, 600
COLS = 54
ROW = struct.Struct('<IIII')
POINT = np.dtype([('xy','<u2',(4,)),('style','u1',(4,)),('mitre','i1',(2,))])

# Existing named gliding corridors are specified in the project belt index,
# whose coordinates are absolute BNG kilometres. We add a town corridor as
# explicit map anchors, not flight telemetry.
def corridors():
    data=json.loads((Path(__file__).resolve().parents[1]/'belts.json').read_text())
    out={d['id']:{'label':d['name'],'line':[(x*1000,y*1000) for x,y in d['line']],
                  'width_m':max(1800,float(d['radius'])*1000)} for d in data}
    out['thames_vale']={'label':'Newbury · Wantage · Didcot · Bicester',
        'line':[(448000,166000),(434000,187000),(451000,190000),(457000,223000)],'width_m':7000}
    out['lasham_local']={'label':'Lasham local comparison',
        'line':[(460000,139800),(448000,145000),(470000,151000)],'width_m':3500}
    return out

def parse_site(path):
    blob=path.read_bytes()
    if len(blob)<16+400*16: raise ValueError(f'short site pack: {path}')
    magic,x0,y0=struct.unpack_from('<8sii',blob)
    if magic!=b'OSNEAR01': raise ValueError(f'wrong pack magic: {path}')
    offset=16+400*16
    for page in range(400):
        tier,roads_n,foot_n,wild_n=ROW.unpack_from(blob,16+page*16)
        if not tier:
            continue
        road=memoryview(blob)[offset:offset+roads_n]; offset+=roads_n
        foot=memoryview(blob)[offset:offset+foot_n]; offset+=foot_n
        wild=memoryview(blob)[offset:offset+wild_n]; offset+=wild_n
        if foot_n%14: raise ValueError((path,page,'bad foot record length'))
        # Encoded line pieces are local hundredths of a metre. The packed
        # boundary inventory is fence classes 11–13 and wall/screen 14–16;
        # class 17 is a hedge raster source and is excluded from this pack.
        rec=np.frombuffer(foot,dtype=POINT)
        cls=rec['style'][:,0] if len(rec) else np.empty(0,'u1')
        rawxy=rec['xy'].astype('u4')
        boundary_kinds=np.isin(cls,[11,12,13,14,15,16])
        path_kinds=np.isin(cls,[21,22,23,25])
        line_kinds=boundary_kinds|path_kinds
        if line_kinds.any() and rawxy[line_kinds].max()>60000:
            raise ValueError((path,page,'line piece outside 600 m page'))
        xy=rawxy.astype('f8')*.01
        length=np.hypot(xy[:,2]-xy[:,0],xy[:,3]-xy[:,1])
        boundary=float(length[boundary_kinds].sum())
        pathlen=float(length[path_kinds].sum())
        # Identify exact repeated page-local pieces of the same type/profile.
        # This tests for accidental route duplication in the packed output;
        # shared geometry with a different type or width remains distinct.
        duplicates=duplicate_routes=0
        if line_kinds.any():
            a,b=rawxy[line_kinds,:2],rawxy[line_kinds,2:]
            reverse=(a[:,0]>b[:,0])|((a[:,0]==b[:,0])&(a[:,1]>b[:,1]))
            lo=np.where(reverse[:,None],b,a);hi=np.where(reverse[:,None],a,b)
            kinds=cls[line_kinds]
            attrs=rec['style'][line_kinds,1:3]
            key=np.column_stack((kinds,attrs,lo,hi))
            _,counts=np.unique(key,axis=0,return_counts=True)
            duplicates=int(np.maximum(counts-1,0).sum())
            if path_kinds[line_kinds].any():
                pk=key[np.isin(kinds,[21,22,23,25])]
                _,counts=np.unique(pk,axis=0,return_counts=True)
                duplicate_routes=int(np.maximum(counts-1,0).sum())
            line_signatures=[]
            for kind,attr,ends in zip(kinds,attrs,np.column_stack((lo,hi))):
                ax,ay,bx,by=map(int,ends)
                line_signatures.append((int(kind),int(attr[0]),int(attr[1]),
                    x0*100+ax,y0*100+ay,x0*100+bx,y0*100+by))
        else: line_signatures=[]
        # W2 followed by a uint16 byte count and zlib payload containing
        # 124x124 vegetation-mask bytes and 124x124 low-return codes.
        field=rim=wood=managed=meadow=low=stations=0
        if wild_n>=4 and wild[:2].tobytes()==b'W2':
            n=struct.unpack_from('<H',wild,2)[0]
            stop=4+n
            if stop>wild_n: raise ValueError((path,page,'bad W2 payload length'))
            raw=np.frombuffer(zlib.decompress(wild[4:stop]),'u1')
            station_bytes=wild_n-stop
            if station_bytes%4: raise ValueError((path,page,'hedge station bytes not 4-byte records'))
            stations=station_bytes//4
            if len(raw)!=124*124*2: raise ValueError((path,page,'bad W2 raster length'))
            # W2 intentionally carries a two-cell (10 m) apron on all sides.
            # Count only the 120x120 page core, matching the builder's QA.
            mask=raw[:124*124].reshape(124,124)[2:-2,2:-2]
            band=raw[124*124:].reshape(124,124)[2:-2,2:-2]
            field=int(np.count_nonzero(mask&4));wood=int(np.count_nonzero(mask&1))
            rim=int(np.count_nonzero(mask&8))
            meadow=int(np.count_nonzero(mask&2));managed=int(np.count_nonzero(mask&16))
            low=int(np.count_nonzero(band))
        # Roads payload begins with counts and fixed-size records. Preserve
        # encoded size/count as a corroborating transport/access measure.
        road_segments=road_points=0
        if roads_n and roads_n<8: raise ValueError((path,page,'short road payload'))
        if roads_n>=8:
            road_segments,road_points=struct.unpack_from('<II',road)
            if roads_n!=8+24*road_segments+12*road_points:
                raise ValueError((path,page,'bad road record sizes',roads_n,road_segments,road_points))
        i=page%20;j=page//20
        yield {'e':x0+i*CELL,'n':y0+j*CELL,'tier':tier,
            'boundary_m':boundary,'path_m':pathlen,'foot_records':len(rec),
            'boundary_records':int(boundary_kinds.sum()),
            'path_records':int(path_kinds.sum()),'duplicate_segments':duplicates,
            'duplicate_path_segments':duplicate_routes,'hedge_stations':stations,
            '_line_signatures':line_signatures,
            'road_segments':road_segments,'road_points':road_points,
            'field_mask_pct':field/(120*120)*100,'wood_mask_pct':wood/(120*120)*100,
            'rim_mask_pct':rim/(120*120)*100,
            'field_meadow_mask_pct':int(np.count_nonzero((mask&6)!=0))/(120*120)*100 if wild_n>=4 and wild[:2].tobytes()==b'W2' else 0.,
            'meadow_mask_pct':meadow/(120*120)*100,'managed_mask_pct':managed/(120*120)*100,
            'low_returns_pct':low/(120*120)*100,'hedge_stations_per_km2':stations/.36}
    if offset!=len(blob): raise ValueError((path,offset,len(blob),'trailing/short bytes'))

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    lines=corridors()
    shapes={k:sh.buffer(sh.LineString(v['line']),v['width_m']) for k,v in lines.items()}
    pages={};seen_lines=defaultdict(set)
    index=ENVIRONS/'Index.bin'
    raw=index.read_bytes()
    magic,count,total=struct.unpack_from('<8sII',raw)
    if magic!=b'OSNEAR01' or len(raw)!=16+count*8: raise ValueError('bad Environs index')
    available=[struct.unpack_from('<ii',raw,16+8*i) for i in range(count)]
    with rasterio.open(CROPS) as crop:
        for bx,by in available:
            p=ENVIRONS/f'{bx}_{by}.site'
            if not p.exists(): continue
            for row in parse_site(p):
                cx,cy=row['e']+CELL/2,row['n']+CELL/2
                point=sh.Point(cx,cy)
                hit=[k for k,s in shapes.items() if s.intersects(point)]
                if not hit: continue
                win=Window((row['e']-int(crop.bounds.left))//20,
                    (int(crop.bounds.top)-row['n']-CELL)//20,30,30)
                cm=crop.read(1,window=win,masked=True)
                valid=~np.ma.getmaskarray(cm)
                vals=np.asarray(cm.filled(0))
                arable=np.count_nonzero(valid&(vals>=1)&(vals<=10))
                grass=np.count_nonzero(valid&((vals==11)|(vals==12)))
                ag=np.count_nonzero(valid&(vals>=1)&(vals<=13))
                row['agriculture_pct']=100*ag/max(1,int(valid.sum()))
                row['arable_pct']=100*arable/max(1,int(valid.sum()))
                row['grass_pct']=100*grass/max(1,int(valid.sum()))
                row['valid_crop_samples']=int(valid.sum())
                row['corridors']=hit
                row['area_km2']=.36
                for k in hit:
                    cross=0
                    for sig in set(row['_line_signatures']):
                        if sig in seen_lines[k]: cross+=1
                        else: seen_lines[k].add(sig)
                    copy=row.copy();copy.pop('_line_signatures')
                    copy['duplicate_segments_across_corridor_pages']=cross
                    pages.setdefault(k,[]).append(copy)
    rows=[]; summary={}
    for k,area in pages.items():
        # Remove overlaps within each corridor and focus on mapped agriculture
        # for rural comparison, while keeping all-page summaries for terrain.
        unique={ (r['e'],r['n']):r for r in area }
        area=list(unique.values())
        arable=[r for r in area if r['agriculture_pct']>=35 and r['valid_crop_samples']>=450]
        def stats(rs):
            if not rs:return {}
            n=len(rs); km=n*.36
            return {'pages':n,'tier1_pct':round(100*sum(r['tier']==1 for r in rs)/n,1),
              'tier2_pct':round(100*sum(r['tier']==2 for r in rs)/n,1),
              'tier3_pct':round(100*sum(r['tier']==3 for r in rs)/n,1),
              'agriculture_pct_median':round(float(np.median([r['agriculture_pct'] for r in rs])),1),
              'arable_pct_median':round(float(np.median([r['arable_pct'] for r in rs])),1),
              'grass_pct_median':round(float(np.median([r['grass_pct'] for r in rs])),1),
              'boundary_m_per_km2':round(sum(r['boundary_m'] for r in rs)/km),
              'paths_m_per_km2':round(sum(r['path_m'] for r in rs)/km),
              'boundary_records_per_km2':round(sum(r['boundary_records'] for r in rs)/km),
              'path_records_per_km2':round(sum(r['path_records'] for r in rs)/km),
              'hedge_stations_per_km2':round(sum(r['hedge_stations'] for r in rs)/km),
              'duplicate_segments':sum(r['duplicate_segments'] for r in rs),
              'duplicate_path_segments':sum(r['duplicate_path_segments'] for r in rs),
              'duplicate_segments_across_corridor_pages':sum(r['duplicate_segments_across_corridor_pages'] for r in rs),
              'field_mask_pct_median':round(float(np.median([r['field_mask_pct'] for r in rs])),2),
              'field_meadow_mask_pct_median':round(float(np.median([r['field_meadow_mask_pct'] for r in rs])),2),
              'rim_mask_pct_median':round(float(np.median([r['rim_mask_pct'] for r in rs])),2),
              'wood_mask_pct_median':round(float(np.median([r['wood_mask_pct'] for r in rs])),2),
              'low_returns_pct_median':round(float(np.median([r['low_returns_pct'] for r in rs])),2)}
        summary[k]={'label':lines[k]['label'],'buffer_m':lines[k]['width_m'],
                    'all_pages':stats(area),'agricultural_pages':stats(arable),
                    'mapped_field_meadow_pages':stats([r for r in area if r['field_meadow_mask_pct']>=10])}
        for r in area:
            r['corridor']=k
            rows.append(r)
    # Candidate pages must be cultivated, within a corridor, and in the
    # lower quartile for boundary length among agricultural corridor pages.
    # Rank by matched corridor set, then compare to the South Downs control.
    control=[r for r in pages.get('downs',[]) if r['agriculture_pct']>=35 and r['valid_crop_samples']>=450]
    control_boundary=(sum(r['boundary_m'] for r in control)/(.36*len(control))) if control else 0
    control_rim=float(np.median([r['rim_mask_pct'] for r in control])) if control else 0
    for k,area in pages.items():
        arable=[r for r in area if r['agriculture_pct']>=35 and r['valid_crop_samples']>=450]
        if len(arable)<8: continue
        for r in arable:
            b=r['boundary_m']/.36
            if (r['field_mask_pct']>=60 and control_rim and
                    r['rim_mask_pct']<.55*control_rim):
                rows_candidate=dict(r)
                rows_candidate.update(corridor=k,boundary_m_per_km2=round(b),
                    downs_control_m_per_km2=round(control_boundary),
                    downs_rim_mask_pct=round(control_rim,2),
                    rim_ratio=round(r['rim_mask_pct']/control_rim,3),
                    ratio_to_downs=round(b/control_boundary,3),
                    issue='sparse packed field-edge mask on agricultural page; inspect source completeness/render')
                # Targeted priority evidence, not an assertion of defect.
                candidates.append(rows_candidate)
    rows.sort(key=lambda r:(r['corridor'],r['n'],r['e']))
    with (OUT/'pages.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=rows[0].keys());writer.writeheader();writer.writerows(rows)
    candidates.sort(key=lambda r:(r['rim_ratio'],-r['agriculture_pct'],-r['field_mask_pct'],
                                  r['corridor'],r['n'],r['e']))
    with (OUT/'inspect_candidates.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=candidates[0].keys() if candidates else ['corridor']);writer.writeheader();writer.writerows(candidates)
    def mask_stats(rs):
        if not rs:return {'pages':0}
        km=len(rs)*.36
        return {'pages':len(rs),
            'field_mask_pct_median':round(float(np.median([r['field_mask_pct'] for r in rs])),2),
            'meadow_mask_pct_median':round(float(np.median([r['meadow_mask_pct'] for r in rs])),2),
            'field_meadow_mask_pct_median':round(float(np.median([r['field_meadow_mask_pct'] for r in rs])),2),
            'rim_mask_pct_median':round(float(np.median([r['rim_mask_pct'] for r in rs])),2),
            'wood_mask_pct_median':round(float(np.median([r['wood_mask_pct'] for r in rs])),2),
            'low_returns_pct_median':round(float(np.median([r['low_returns_pct'] for r in rs])),2),
            'boundary_m_per_km2':round(sum(r['boundary_m'] for r in rs)/km),
            'paths_m_per_km2':round(sum(r['path_m'] for r in rs)/km),
            'hedge_stations_per_km2':round(sum(r['hedge_stations'] for r in rs)/km)}
    field_meadow=lambda key:[r for r in pages.get(key,[]) if r['field_meadow_mask_pct']>=10]
    payload={'version':2,'source_pack':'Environs .site, OSNEAR01',
        'landuse_source':'Crops.tif, agricultural classes 1–13; classes 1–10 arable, 11–12 grass, 13 fallow',
        'route_buffers':{k:{'label':v['label'],'width_m':v['width_m']} for k,v in lines.items()},
        'control':'downs','south_downs_control_boundary_m_per_km2':round(control_boundary),
        'south_downs_control_median_rim_mask_pct':round(control_rim,2),
        'alternative_field_meadow_mask_comparison':{
            'selection':'field OR meadow mask covers at least 10% of the 120x120 5 m core; 2-cell apron excluded',
            'downs':mask_stats(field_meadow('downs')),
            'denbigh':mask_stats(field_meadow('denbigh')),
            'nefyn':mask_stats(field_meadow('nefyn'))},
        'corridors':summary,'candidate_count':len(candidates),
        'caveat':'Page-level comparisons are screening evidence. Low mapped boundary/path density can be natural or source-map sparse; candidates need visual/source inspection.'}
    (OUT/'summary.json').write_text(json.dumps(payload,indent=2)+'\n')
    print(json.dumps(payload,indent=2))

if __name__=='__main__':
    candidates=[]
    main()
