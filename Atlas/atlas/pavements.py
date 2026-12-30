"""Mapped pavements set back from the road in housing estates and village centres.
© OpenStreetMap contributors, regional extracts via Geofabrik, ODbL 1.0.
The close rural pass deliberately omits roadside pavements and crossings.
Build only that omitted set. Levels and material fallbacks are estimates.
"""
from pathlib import Path
import argparse,os,json,time,io,struct
import numpy as np
import osmium,pyproj
from concurrent.futures import ProcessPoolExecutor,as_completed

source=Path(os.environ['XC_CACHE'])
out=source/'pavements'
version=1
def stamp(*args):print(time.strftime('%H:%M:%S',time.gmtime()),*args,flush=True)
def write(dest,data):
    dest.parent.mkdir(exist_ok=True,parents=True)
    temp=dest.with_name('.'+dest.name+'.tmp')
    temp.write_bytes(data)
    temp.replace(dest)
def extract(path):
    target=out/(path.name.split('.')[0]+'.npz')
    if target.is_file():
        with np.load(target)as z:
            if int(z['version'])==version and int(z['size'])==path.stat().st_size:
                return len(z['ways']),len(z['xy']),int(z['dropped'])
    proc=osmium.FileProcessor(str(path),osmium.osm.NODE|osmium.osm.WAY)
    proc.with_locations().with_filter(osmium.filter.KeyFilter('footway'))
    rows=[];points=[];dropped=0
    kinds={'sidewalk':1,'crossing':2,'traffic_island':3}
    for w in proc:
        if not w.is_way():continue
        t=w.tags;kind=kinds.get(t['footway'])
        if not kind or t.get('highway') not in ('footway','path','cycleway','pedestrian'):continue
        if t.get('area')=='yes' or any(t.get(k,'no')!='no' for k in ('tunnel','bridge','indoor','covered')):continue
        if t.get('layer','0') not in ('0','0.0') or t.get('location')=='underground':continue
        if t.get('access') in ('no','private','customers'):continue
        if len(w.nodes)<2:continue
        try:pts=[(n.lon,n.lat) for n in w.nodes]
        except (osmium.InvalidLocationError,ValueError,RuntimeError):
            dropped+=1;continue
        try:width=float(t.get('width','0').split(' ')[0])
        except (TypeError,ValueError):width=0
        if not (.51<=width<=6):width=0
        surface=t.get('surface','')
        finish=(1 if surface in ('concrete','concrete:plates','paving_stones','sett','paved','cobblestone') else
                2 if surface in ('asphalt','tarmac') else
                3 if surface in ('dirt','grass','ground','unsealed','unpaved','gravel','compacted','fine_gravel') else 0)
        flag=(1 if kind==2 and (t.get('crossing:markings') in ('zebra','zebra:bicolour') or
                                 t.get('crossing_ref')=='zebra' or t.get('crossing')=='zebra') else 0)
        if t.get('highway')=='cycleway':flag|=2
        rows.append((w.id,len(points),len(pts),kind,finish,int(round(width*100)),flag))
        points.extend(pts)
    ways=np.array(rows,dtype='i8').reshape(-1,7)
    lonlat=np.array(points,dtype='d').reshape(-1,2)
    proj=pyproj.Transformer.from_crs(4326,27700,always_xy=True)
    xy=np.column_stack(proj.transform(*lonlat.T))
    assert np.isfinite(xy).all() and (np.abs(xy)<2.e6).all()
    f=io.BytesIO();np.savez_compressed(f,xy=np.rint(xy*100).astype('i4'),ways=ways,dropped=dropped,
                                         version=version,size=path.stat().st_size)
    write(target,f.getvalue())
    return len(ways),len(xy),dropped

def collect(n):
    files=list((source/'vector').glob('*.osm.pbf'))
    files.sort(key=lambda x:(x.name not in ('wales.osm.pbf','hampshire.osm.pbf'),-x.stat().st_size))
    assert len(files)==49
    out.mkdir(exist_ok=True,parents=True)
    totals=np.zeros(3,dtype=int)
    with ProcessPoolExecutor(n)as pool:
        jobs={pool.submit(extract,f):f for f in files}
        for i,done in enumerate(as_completed(jobs),1):
            result=done.result();totals+=result
            stamp(i,'/',len(files),jobs[done].name,result,'running total',*totals)
    stamp('Regional extracts complete',*totals)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--jobs',type=int,default=2)
    args=p.parse_args()
    collect(args.jobs)

