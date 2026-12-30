"""Transport attributes from the same Geofabrik extracts as the terrain.
Outputs are intermediate only. Map data © OpenStreetMap contributors, ODbL.
"""
from pathlib import Path
import os,sys,concurrent.futures,struct,re,time,collections
import numpy as np
import osmium as o
base=Path(__file__).resolve().parents[2]
F=Path(sys.argv[1]) if len(sys.argv)>1 else base.parent/'check/roads'
types='motorway trunk primary secondary tertiary unclassified residential living_street service track cycleway pedestrian footway path bridleway motorway_link trunk_link primary_link secondary_link tertiary_link'.split()
railtypes=['rail','tram','light_rail','narrow_gauge']
# Names and identities of operators and landowners are deliberately ignored.
def road_code(name):
    if not name:return 0
    m=re.match(r'([MABC])\s?([0-9]+)\s*(\(M\))?',name.upper())
    if not m:return 0
    return min(9999,int(m[2]))+10000*(1+'MABC'.index(m[1]) if not m[3] else 1)
def speed(s):
    if not s:return 0
    if s in ('GB:nsl_single','UK:nsl_single'):return 60
    if s in ('GB:nsl_dual','UK:nsl_dual','GB:motorway'):return 70
    v=s.lower().split(';')[0].strip()
    r=re.match(r'(\d+(?:\.\d+)?)',v)
    if not r:return 0
    return min(249,round(float(r[0])*(1. if 'mph' in v else .621371)))
def scan(arg):
    src,F=arg
    result=F/(src.stem+'.idx')
    if result.exists():return result.stat().st_size//16
    weights={}
    # Route membership is useful where no count is sampled on a bus road,
    # to separate goods sidings and heritage railway, and to keep path
    # parties on rights of way actually used for walking.
    for r in o.FileProcessor(src,o.osm.RELATION).with_filter(o.filter.KeyFilter('route')):
        t=r.tags
        x=t.get('route','')
        mask={'bus':1,'trolleybus':1,'train':2,'light_rail':2,'tram':2,'hiking':4,'foot':4,'bicycle':8,'horse':16,'railway':0}.get(x,0)
        if not mask:continue
        if x=='train' and t.get('service') in ('international','long_distance','high_speed'):mask|=32
        if t.get('network') in ('nwn','iwn','ncn','icn'):mask|=64
        if x=='train' and (t.get('tourism')=='yes' or t.get('service')=='tourism'):mask|=128
        for a in r.members:
            if a.type=='w':weights[a.ref]=weights.get(a.ref,0)|mask
    rec=struct.Struct('<QHBBBBBB')
    assert rec.size==16
    with result.with_suffix('.tmp').open('wb',buffering=2**20) as out:
        for w in o.FileProcessor(src,o.osm.WAY).with_filter(o.filter.KeyFilter('highway','railway')):
            t=w.tags
            h=t.get('highway')
            rail=t.get('railway')
            if h not in types and rail not in railtypes:continue
            m=weights.get(w.id,0)
            v=speed(t.get('maxspeed'))
            restricted=t.get('access') in ('no','private','permit','customers','military','delivery','agricultural','forestry')
            if h in types:
                tag=1+types.index(h)
                n=t.get('lanes','')
                lanes=min(9,int(n)) if n.isascii() and n.isdigit() and len(n)<=2 else 0
                noHGV=t.get('hgv') in ('no','destination','delivery','agricultural','private') or t.get('maxweight') in ('3','3.5','5','7.5','7','10','12','14','18')
                blocked=restricted or t.get('motor_vehicle') in ('no','private','agricultural','forestry') or t.get('vehicle') in ('no','private')
                foot=t.get('foot')
                nofoot=(restricted and foot not in ('yes','permissive','designated')) or foot in ('private','no')
                public=bool(t.get('designation') in ('public_footpath','public_bridleway','byway_open_to_all_traffic','restricted_byway','core_path') or t.get('highway')=='bridleway')
                cycling=t.get('bicycle') in ('designated','yes')
                rough=t.get('surface') in ('dirt','rock','gravel','earth','grass','mud','ground','sand','unpaved','pebblestone') or t.get('sac_scale')!=None
                flags=(int(blocked)|int(noHGV)<<1|int(nofoot)<<2|int(public)<<3|int(cycling)<<4|int(rough)<<5|
                    int(t.get('junction') in ('roundabout','circular'))<<6|int(t.get('lit')=='yes')<<7)
                extra=(int(t.get('service') in ('parking_aisle','driveway','emergency_access','alley','drive-through'))|
                       int(t.get('sidewalk') in ('yes','left','right','both','separate') or t.get('footway') in ('sidewalk','crossing'))<<1|
                       int(t.get('bus')=='designated' or t.get('psv')=='designated')<<2|
                       int(t.get('bicycle') in ('no','private'))<<3|
                       int(t.get('horse') in ('no','private'))<<4|
                       int(t.get('bus')=='no')<<5|
                       int(t.get('oneway') in ('no','0','false'))<<6|
                       int(t.get('access')=='destination')<<7)
                ref=road_code(t.get('ref'))
            else:
                tag=32+railtypes.index(rail);lanes=ref=0
                service=t.get('service','')
                usage=t.get('usage','')
                flags=(int(service in ('siding','spur','yard','crossover'))|int(usage=='main')<<1|int(usage=='branch')<<2|
                       int(usage in ('industrial','military','freight'))<<3|int(usage in ('tourism','heritage') or t.get('railway:preserved')=='yes' or t.get('preserved')=='yes' or t.get('tourism')=='yes')<<4|
                       int(t.get('electrified') in ('rail','4th_rail','contact_line','yes'))<<5|int(t.get('electrified')=='contact_line')<<6|int(t.get('highspeed')=='yes')<<7)
                extra=int(t.get('passenger_lines','')!='')|int(t.get('railway:preferred_direction')=='forward')<<1|int(t.get('railway:preferred_direction')=='backward')<<2|int(t.get('tracks') in ('2','3','4'))<<3
            out.write(rec.pack(w.id,ref,v,lanes,flags,m,tag,extra))
    result.with_suffix('.tmp').replace(result)
    return result.stat().st_size//16
dtype=np.dtype('u8,u2,u1,u1,u1,u1,u1,u1')
def run():
    F.mkdir(parents=True,exist_ok=True)
    sources=sorted((base/'cache/vector').glob('*.osm.pbf'))
    assert len(sources)==49
    t=time.time()
    with concurrent.futures.ProcessPoolExecutor(max_workers=3)as pool:
        for src,n in zip(sources,pool.map(scan,[(p,F)for p in sources])):
            print(src.name,n,round(time.time()-t,1),flush=True)
    allways=np.concatenate([np.fromfile(F/(p.stem+'.idx'),dtype=dtype) for p in sources])
    order=np.argsort(allways['f0'],kind='stable')
    W=allways[order]
    i=np.r_[0,np.flatnonzero(np.diff(W['f0']))+1]
    W['f5'][i]=np.bitwise_or.reduceat(W['f5'],i)
    ways=W[i]
    np.save(F/'ways.npy',ways)
    print('ways',len(ways),'relations',np.count_nonzero(ways['f5']),'limits',np.count_nonzero(ways['f2']),'lanes',np.count_nonzero(ways['f3']),'numbered',np.count_nonzero(ways['f1']),'elapsed',round(time.time()-t,1))
if __name__=='__main__':run()
