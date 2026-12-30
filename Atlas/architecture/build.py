"""Build a deterministic, compact Open Sky XC architecture index and audit trail."""
import argparse,math,zlib,struct,collections,json,csv,re,hashlib
from pathlib import Path
import shapely as sh
import numpy as np
from landmarks import *
from footprints import block
HEADER=struct.Struct('<8sII')
SITE=struct.Struct('<7f4BI')
def height(t):
    token=t.get('height',t.get('building:height','')).strip().lower()
    if re.fullmatch(r'\d+(\.\d+)?\s*m?',token):return float(token.rstrip('m'))
    return 0.
def legacy(x,y):return 460000<=x<568000 and 91800<=y<152400 and (x<488800 or y<132000)
def utilities(path):
    data=path.read_bytes()
    magic,n,m=HEADER.unpack_from(data)
    if magic!=b'OSXCPOW1' or len(data)!=16+24*n+12*m:raise ValueError('Wrong XC structure index')
    records=np.frombuffer(data,dtype=np.dtype([('p','<f4',5),('kind','u1'),('flags','u1'),('seed','<u2')]),offset=16,count=n)
    keep=~np.isin(records['kind'],[60,66])
    return sh.STRtree(sh.points(records['p'][keep,:2].astype(float)+[502000,108000]))
def pack(a):
    d=json.loads(a.candidates.read_text());z={}
    for f in sorted(a.measurements.glob('*.json')):z.update(json.loads(f.read_text()))
    region=set(map(tuple,json.loads(a.region.read_text())))
    tree=utilities(a.structures)
    records=[];ledger=[];count=collections.Counter()
    def owned(x,y,r):
        return all(block(sh.Point(x+i,y+j)) in region and not legacy(x+i,y+j) for i in (-r,r) for j in (-r,r))
    def add(uid,x,y,angle,l,w,h,high,kind,flags,palette,source):
        assert owned(x,y,math.hypot(l,w)*.5+2.),(uid,x,y)
        assert 2.5<=l<=164 and 2.5<=w<=100 and 2.5<=h<=high<=145 and abs(angle)<6.29,(uid,l,w,h,high,angle)
        seed=zlib.crc32(uid.encode())
        records.append(SITE.pack(x-502000,y-108000,angle,l,w,h,high,kind,flags,palette,0,seed))
        label="Windsor Castle" if uid=='w23580556' else d[uid][1].get('name','')
        ledger.append([uid,label,NAMES[kind],round(x,2),round(y,2),round(angle,5),round(l,2),round(w,2),round(h,2),round(high,2),flags,palette,source])
        count[NAMES[kind]]+=1
    plans(add)
    special={row[0] for row in ledger}
    windsor(add)
    guard=sh.union_all([sh.from_wkt(d[uid][2]).buffer(3.) for uid in special|{'w1162821758','w131189024'}])
    reviewed=collections.Counter()
    for uid,(kind,t,wkt,_,_) in sorted(d.items()):
        if kind!='cooling':continue
        g=sh.from_wkt(wkt);x,y=g.centroid.coords[0];pick=station(x,y)
        if not pick:continue
        label,h=pick;diam=(4.*g.area/math.pi)**.5
        assert 60.<diam<95. and not len(tree.query(g.centroid.buffer(diam*.45))),(uid,label)
        add(uid,x,y,0.,diam,diam,h,h,COOLER,STATIC|REPLACE,GREY,label)
        reviewed[label]+=1
    assert reviewed==dict(Willington=5,Ratcliffe=8,Drax=12,**{'West Burton':4}),reviewed
    # Prefer explicit tower outlines to nearby peaks and mapped building
    # outlines to a duplicate worship amenity node on the same building.
    sites=[];used=[];rejected=collections.Counter();naves=0
    order=lambda uid:(3 if uid[0]=='n' else {'defence':0,'tower':1,'church':2}[d[uid][0]],-z[uid][4],uid)
    for uid in sorted(z,key=order):
        role,t,wkt,os,overlap=d[uid]
        x,y,angle,width,peak,second,level,n,support,crown,px,py,l,w,*origin=z[uid]
        point=sh.Point(x,y);g=sh.from_wkt(wkt)
        if uid in special or guard.intersects(point) or not owned(x,y,max(19.,math.hypot(l,w)*.5+2. if role=='defence' else 0.)):
            rejected['authored or outside']+=1;continue
        if len(tree.query(point.buffer(width*.4+1.25),predicate='intersects')):
            rejected['competing utility']+=1;continue
        limit=12.5 if role=='church' else 8.5 if uid[0]=='n' and role=='tower' else 4.2
        if any(abs(x-X)<limit and abs(y-Y)<limit and math.hypot(x-X,y-Y)<limit for X,Y in sites):
            rejected['duplicate']+=1;continue
        if role=='church' and any(abs(x-X)<l and abs(y-Y)<l and g.covers(q) for X,Y,q in used):
            rejected['shares building']+=1;continue
        if role=='church' and (peak<16. and (l<16 or support<2 or crown or overlap<.75 or t.get('building')!='church') or
            t.get('religion') and t.get('religion') not in ('christian','church_of_england')):
            rejected['weak return']+=1;continue
        material=t.get('building:material',t.get('material',''))
        palette=RED if material in ('brick','red_sandstone') else (
            HONEY if x<440000 and y>163000 else GREY if x>476000 or y<154000 else PALE)
        source=(origin[0] if origin else 'EA5')+' '+role
        tag=height(t)
        high=peak
        if .92*peak<=tag<=min(peak+23.,peak*1.72,142.):
            high=tag;source+=' + height'
        flags=SURVEY
        if role=='defence':
            circular=4.*math.pi*g.area/g.length**2>.8 or uid=='w92729166'
            kind=ROUND if circular else KEEP
            length,width=(math.sqrt(4.*g.area/math.pi),)*2 if circular else (l,w)
            h=high-max(.6,min(1.4,high*.06))
            if 496710<x<497210 and 176890<y<177120:flags|=STATIC
            flags|=REPLACE
        else:
            # Pointed roofs are inferred only for a distinct narrow peak,
            # otherwise keep a square belfry. A tag wins over the profile.
            roof=t.get('roof:shape')
            pointed=roof in ('spire','pyramidal','onion','cone') or t.get('tower:type') in ('steeple','spire')
            if roof not in ('flat','gabled','hipped','dome') and peak>=23. and peak-second>=max(3.85,.14*peak) and support<=4:
                pointed=True
            if role=='tower' and l>1.45*w and not pointed:width=min(width,11.5)
            if role=='church' and peak>40. and support>=7:width=min(17.,w*.78,2.1*point.distance(g.boundary))
            length=width
            kind=SPIRE if pointed else BELFRY
            h=max(.56*high,min(second*.91,.68*high)) if pointed else high-min(3.7,.092*high)
            if pointed and (high>30 and t.get('roof:material') not in ('slate','lead','metal') or t.get('roof:material')=='stone'):
                flags|=STONE
            if role=='church' and os and overlap>=.84 and 15.<=l<=64. and 7.1<=w<=24. and l>1.53*w and g.area>=.64*l*w and n>=6 and peak-level>6.:
                # Only replace an isolated, single-building church whose
                # principal axis is well supported by both footprint layers.
                outline=sh.from_wkt(os)
                if .64*g.area<=outline.area<=1.34*g.area:
                    c,s=math.cos(angle),math.sin(angle)
                    u,v=sh.get_coordinates(g).T
                    along=u*c+v*s;across=v*c-u*s
                    mid=.5*(along.max()+along.min());side=.5*(across.max()+across.min())
                    X,Y=c*mid-s*side,s*mid+c*side
                    width2=math.sqrt(w*g.area/l)
                    ridge=min(high*.83,level+min(3.7,.24*width2))
                    wall=max(3.15,ridge-min(.43*width2,.42*ridge))
                    if ridge>wall+.7 and g.contains(sh.Point(X,Y)) and owned(X,Y,.5*math.hypot(l,width2)+2.):
                        add(uid,X,Y,angle,l*.985,width2,wall,ridge,NAVE,SURVEY|REPLACE|(STATIC if high>=38 else 0),palette,source)
                        naves+=1
        if high>=38.:flags|=STATIC
        add(uid,x,y,angle,length,width,h,high,kind,flags,palette,source)
        sites.append((x,y));used.append((x,y,point))
    data=HEADER.pack(b'OSXCARCH',1,len(records))+b''.join(records)
    assert len(records)==len(set(records))
    a.report.mkdir(exist_ok=True,parents=True)
    tmp=a.report/'architecture.part'
    with tmp.open('w') as f:
        out=csv.writer(f);out.writerow('osm,name,role,e,n,angle_rad,length,width,eaves,top,flags,palette,source'.split(','))
        out.writerows(ledger)
    tmp.replace(a.report/'architecture.csv')
    status=dict(by_type=count,cooling_stations=reviewed,modelled_church_bodies=naves,
                reviewed_landmarks=[k for k,v in IDS.items() if v in special],
                surveyed_extra_towers=len(sites),rejected=rejected,records=len(ledger),bytes=len(data),
                static=sum(bool(r[10]&STATIC) for r in ledger),available_tiles=len(list(a.measurements.glob('*.json'))),
                sha256=hashlib.sha256(data).hexdigest())
    print(json.dumps(status),flush=True)
    tmp.write_text(json.dumps(status,indent=2)+'\n')
    tmp.replace(a.report/'summary.json')
    a.dest.parent.mkdir(exist_ok=True,parents=True);tmp=a.dest.with_suffix('.part')
    tmp.write_bytes(data);tmp.replace(a.dest)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('candidates','measurements','region','structures','dest','report'):p.add_argument(k,type=Path)
    pack(p.parse_args())
