"""Index BNG geometry by 12 km scenery block, with enough overlap for edge kernels.
Raw geometry remains uncut so field bearings, wall axes and roof centroids agree.
"""
import os,sys,json,time,zlib,struct,math,collections
from pathlib import Path
import numpy as np, shapely as sh
src=Path(sys.argv[1]); out=Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
STEP=12000; PAD=160; XY=np.array([460000,91800])
def write(tmp,kinds,idx,flags,widths,wkbs):
    g=sh.from_wkb(wkbs,on_invalid='ignore')
    if tmp.name.startswith('osm'):
        g=sh.transform(g,proj.transform,interleaved=False)
        wkbs=sh.to_wkb(g)
    sz=len(g)
    bounds=sh.bounds(g)
    ok=np.flatnonzero(np.isfinite(bounds).all(1)&(bounds[:,0]<714000)&(bounds[:,2]>62000)&(bounds[:,1]<1018000)&(bounds[:,3]>-5200))
    if not len(ok):return
    lo=np.floor((bounds[ok,:2]-PAD-XY)/STEP).astype(int);hi=np.floor((bounds[ok,2:]+PAD-XY)/STEP).astype(int)
    data=collections.defaultdict(bytearray)
    for j,i in enumerate(ok.tolist()):
        b=wkbs[i]
        v=struct.pack('<qBBfI',idx[i],kinds[i],flags[i],widths[i],len(b))+b
        for y in range(lo[j,1],hi[j,1]+1):
            for x in range(lo[j,0],hi[j,0]+1):
                data[x,y].extend(v)
    for (x,y),raw in data.items():
        with (tmp/f'{460000+x*STEP}_{91800+y*STEP}.z').open('ab') as f:
            blob=zlib.compress(raw,1); f.write(struct.pack('<I',len(blob)));f.write(blob)
def empty_arrays(n,k,start=1):
    return [k]*n,range(start,start+n),[0]*n,[0.]*n
def start(name):
    global tmp,final,t
    final=out/name;tmp=out/(name+'.new')
    if final.exists():return False
    tmp.mkdir(exist_ok=True)
    for p in tmp.glob('*.z'):p.unlink()
    t=time.monotonic()
    return True
def done(n):
    tmp.replace(final)
    print(final.name,n,len(list(final.glob('*.z'))),round(time.monotonic()-t,1),flush=True)
def uk():
    import duckdb
    if not start('ukfields'):return
    c=duckdb.connect()
    c.execute("SET threads=2")
    # Fetch BNG WKB directly. No spatial extension required.
    q=c.execute("select geometry from read_parquet(?)",[str(src/'ukfields.parquet')])
    n=0
    while rows:=q.fetchmany(20000):
        w=[x[0] for x in rows];write(tmp,*empty_arrays(len(w),50,n+1),w);n+=len(w)
    done(n)
def osmap(sq):
    import pyogrio.raw as ogr
    if not start('os_'+sq):return
    n=0
    for k,name in enumerate(('Woodland','Building','Glasshouse','SurfaceWater_Area','SurfaceWater_Line','RailwayTrack','Road','Roundabout'),70):
        fn=src/f'{sq}_{name}.shp'
        if not fn.exists():
            # Offshore and rural OS sheets omit empty classes.
            continue
        first=0
        while True:
            a=ogr.read(fn,columns=['CLASSIFICA'] if k==76 else [],skip_features=first,max_features=60000)
            w=a[2]
            if not len(w):break
            types,ids,flags,widths=empty_arrays(len(w),k,n+1)
            if k==76:
                widths=[{'Motorway':6.3,'A Road':4.5,'B Road':3.75,'Minor Road':3.1,'Local Street':2.75,'Pedestrianised Street':1.85,'Private Road - Publicly Accessible':2.1}.get(v,1.7) for v in a[3][0]]
            write(tmp,types,ids,flags,widths,w)
            n+=len(w);first+=len(w)
            if len(w)<60000:break
    done(n)
def osm(p):
    global proj
    import osmium,pyproj
    if not start('osm_'+p.name.split('.')[0]):return
    proj=pyproj.Transformer.from_crs('EPSG:4326','EPSG:27700',always_xy=True)
    roads=dict(motorway=1,trunk=2,primary=3,secondary=4,tertiary=5,unclassified=6,residential=7,living_street=7,service=8,track=9,cycleway=10,pedestrian=11,footway=12,path=13,bridleway=14,steps=15,motorway_link=17,trunk_link=18,primary_link=19,secondary_link=19,tertiary_link=8)
    farms=dict(grass=31,meadow=32,farmland=33,orchard=37,allotments=34,vineyard=37,plant_nursery=37,grassland=32,farmyard=35,recreation_ground=31)
    builder=osmium.geom.WKBFactory()
    class Survey(osmium.SimpleHandler):
        def __init__(self):
            super().__init__()
            self.data=[];self.n=0;self.errors=0
        def flush(self):
            if not self.data:return
            write(tmp,*map(list,zip(*self.data)));self.data=[]
        def add(self,obj,kind,flags=0,width=0.,shape='linestring'):
            try: b=bytes.fromhex(getattr(builder,'create_'+shape)(obj))
            except (RuntimeError,osmium.InvalidLocationError,ValueError):self.errors+=1;return
            self.data.append((kind,obj.id,flags,min(max(width,0.),2000.),b));self.n+=1
            if len(self.data)>=20000:self.flush()
        def way(self,w):
            if len(w.nodes)<2:return
            t=w.tags
            k=roads.get(t.get('highway'),0)
            if k:
                if t.get('area')=='yes':return
            elif t.get('railway') in ('rail','light_rail','narrow_gauge','tram'):k=16
            elif t.get('barrier')=='hedge' or t.get('natural')=='tree_row':k=20
            elif t.get('barrier') in ('wall','retaining_wall','city_wall'):k=28
            elif t.get('barrier') in ('fence','gate','hedge_bank'):k=29
            elif t.get('natural')=='cliff':k=27
            elif t.get('man_made') in ('pier','breakwater','groyne'):k=30
            elif t.get('aeroway') in ('taxiway','runway') and t.get('area')!='yes':k=21 if t['aeroway']=='taxiway' else 22
            elif t.get('power') in ('line','minor_line'):k=23 if t['power']=='line' else 24
            elif t.get('waterway') in ('river','canal','stream','ditch','drain'):k=25 if t['waterway'] in ('river','canal') else 26
            else:return
            f=int(t.get('oneway') in ('yes','1','-1') or t.get('junction')=='roundabout')+2*int(t.get('tunnel','no')!='no')+4*int(t.get('bridge','no')!='no')+8*int(t.get('horse') in ('yes','designated'))+16*int(t.get('horse')=='no')+32*int(t.get('bicycle') in ('yes','designated'))+64*int(t.get('surface') in ('grass','grass_paver','dirt','unpaved','earth'))+128*int(t.get('oneway')=='-1')
            try:width=float(t.get('width','0').split(' ')[0])
            except ValueError:width=0.
            self.add(w,k,f,width)
        def area(self,a):
            t=a.tags
            if 'building' in t:return
            k=farms.get(t.get('landuse'),0)
            if t.get('aeroway') in ('aerodrome','apron','taxiway','runway'):k={'aerodrome':40,'apron':41,'taxiway':42,'runway':43}[t['aeroway']]
            elif t.get('amenity')=='parking' and t.get('parking','surface')=='surface':k=44
            elif t.get('leisure') in ('park','pitch','golf_course','common'):k=31
            elif t.get('natural')=='grassland':k=32
            elif t.get('natural') in ('heath','moor','fell','wetland'):k=47
            elif t.get('natural')=='scrub':k=48
            elif t.get('natural') in ('sand','beach','bare_rock','scree','shingle'):k=49
            elif t.get('power') in ('plant','generator') and (t.get('plant:source')=='solar' or t.get('generator:source')=='solar'):k=45
            elif t.get('natural')=='water' or t.get('landuse') in ('reservoir','basin') and t.get('basin')!='detention':k=46
            if k:self.add(a,k,64*int(t.get('surface')=='grass'),shape='multipolygon')
        def node(self,n):
            if not len(n.tags):return
            t=n.tags
            if t.get('power')=='tower':k=60
            elif t.get('man_made') in ('mast','tower','chimney','water_tower'):k={'mast':61,'tower':62,'chimney':63,'water_tower':64}[t['man_made']]
            elif t.get('generator:source')=='wind':k=65
            elif t.get('barrier') in ('gate','stile','kissing_gate','lift_gate','cattle_grid'):
                self.add(n,66,('gate','stile','kissing_gate','lift_gate','cattle_grid').index(t.get('barrier')),0.,'point');return
            elif t.get('natural')=='tree':k=67
            elif t.get('man_made') in ('lighthouse','windmill','watermill','obelisk'):k=68
            elif t.get('railway') in ('station','halt'):k=69
            else:return
            try:h=float(t.get('height','0').split(' ')[0])
            except ValueError:h=0.
            self.add(n,k,0,h,'point')
    s=Survey()
    s.apply_file(str(p),locations=True,idx='flex_mem')
    s.flush()
    if s.errors:print('invalid geometry',p.name,s.errors,flush=True)
    done(s.n)
if __name__=='__main__':
    for name in sys.argv[3:]:
        if name=='fields':uk()
        elif name=='all':
            for path in sorted(src.glob('*.osm.pbf')):osm(path)
        elif name.isupper():osmap(name)
        else:osm(src/f'{name}.osm.pbf')
