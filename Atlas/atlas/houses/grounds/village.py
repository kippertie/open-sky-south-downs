"""Lightweight geometry hints for village street furniture and churchyards.

The kiosk and postal mount locations and masonry runs use mapped geometry.
Stone groups are explicitly illustrative. Their spacing and orientation
come from the shape of the burial ground and nearby church. No individual
grave data, text, addressees or personal details are retained.
"""
from .pack import DT,COLS,ROWS,SRC,WEST,SOUTH,stamp
from ...monuments import greens
from ...monuments.greens.historic import OBJECTS
from ...terrain import full
from contextlib import closing
from collections import Counter
import numpy as np,shapely as sh
from math import cos,sin,pi,floor,ceil
import json,zlib,sqlite3

class Collect:
    def __init__(self):
        self.parts=[];self.facts=Counter()
        self.cells=np.zeros((ROWS//20,COLS//20),bool)
        for x,y in full:self.cells[(y-SOUTH)//12000,(x-WEST)//12000]=True
    def group(self,k,x,y,a,l,flags):
        u=np.rint((x-WEST)*10).astype('i4');v=np.rint((y-SOUTH)*10).astype('i4')
        i=u//6000;j=v//6000
        valid=(i>=0)&(j>=0)&(i<COLS)&(j<ROWS)
        if not valid.any():return
        valid&=self.cells[(j//20).clip(0,ROWS//20-1),(i//20).clip(0,COLS//20-1)]
        # The pilot core retains its surveyed, hand-authored near scene.
        valid&=~((x>=502000)&(x<526000)&(y>=108000)&(y<117000))
        rows=np.flatnonzero(valid)
        if not len(rows):return
        b=np.empty(len(rows),DT)
        b['x']=300+u[rows]%6000;b['y']=300+v[rows]%6000
        b['a']=np.rint(np.rad2deg(a[rows])*100).astype('i4')%18000
        b['l']=l[rows];b['flags']=flags[rows]
        ids=(i[rows]+COLS*j[rows])*8+k
        self.parts.append((ids,b))

def prepare():
    f=SRC/'towns/towns.sqlite3'
    with closing(sqlite3.connect(f.resolve().as_uri()+'?mode=ro&immutable=1',uri=True))as db:
        churches=db.execute("""SELECT easting,northing,angle_rad,area_m2 FROM feature
         WHERE kind IN ('church','chapel','abbey','cathedral','minster','worship')
         AND angle_rad IS NOT NULL AND area_m2>36 AND major_m>1.22*minor_m ORDER BY id""").fetchall()
    q=np.asarray(churches,'f8')
    return q,sh.STRtree(sh.points(q[:,:2]))

def direction(p,shape,index):
    hits=index.query(p,predicate='intersects')
    if len(hits):
        church=shape[hits[np.argmax(shape[hits,3])]]
        return float(church[2]),True
    # Keep the surveyed bearing of the parcel, with the long axes of
    # the graves tending east-west within the enclosure.
    box=p.minimum_rotated_rectangle
    if box.area<3:return 0.,False
    a,b,c,*_=box.exterior.coords
    axis=np.arctan2(b[1]-a[1],b[0]-a[0])
    return float((axis+pi/4)%(pi/2)-pi/4),False

def burial(db,data):
    churches,index=prepare()
    mask=np.fromfile(SRC/'priority/environs.bin','u1').reshape(ROWS,COLS)
    rows=db.execute("""SELECT uid,kind,anchor_e,anchor_n,area_m2,geometry FROM feature
        WHERE kind IN ('churchyard','cemetery') AND role='area' AND area_m2>64
        AND coalesce(area_peer_basis,'')!='same_kind_contains' ORDER BY id""")
    for uid,kind,x,y,area,wkb in rows:
        i=int((x-WEST)//600);j=int((y-SOUTH)//600)
        if not (0<=i<COLS and 0<=j<ROWS and mask[j,i]):continue
        grade=mask[j,i]
        if kind=='cemetery' and area>60000 and grade<3:continue
        g=sh.from_wkb(wkb);church=kind=='churchyard'
        seed=zlib.crc32(uid.encode());rng=np.random.default_rng(seed)
        for p in sh.get_parts(sh.make_valid(g)):
            if p.geom_type!='Polygon'or p.area<92:continue
            angle,known=direction(p,churches,index)
            data.facts['by church'if known else'by parcel']+=1
            c,s=cos(angle),sin(angle)
            matrix=np.array([[c,-s],[s,c]])
            xy=sh.get_coordinates(p.exterior)@matrix
            lo=xy.min(axis=0);hi=xy.max(axis=0)
            style=int(rng.integers(0,4))
            # Group the rows irregularly, with deliberate gaps and grass
            # lanes. The local renderer clips to the actual route network,
            # buildings, water, existing mature trees and the plot mask.
            step=(4.55 if church else 3.94)+rng.uniform(-.33,.44)
            run=(2.31 if church else 2.06)+rng.uniform(-.17,.37)
            f=max(1.,np.sqrt(p.area/74000.))
            U=np.arange(lo[0]+1.97,hi[0]-1.8,step*f)
            V=np.arange(lo[1]+1.63,hi[1]-1.5,run*f)
            if len(U)*len(V)>230000:continue
            if len(U)and len(V):
                uu,vv=np.meshgrid(U,V,indexing='ij')
                uu+=rng.uniform(-.74,.74,(len(U),1));vv+=rng.uniform(-.82,.82,(len(U),1))
                probability=.32 if church else .48
                probability*=1.09 if grade>=2 else .83
                if len(U)>5:
                    density=rng.uniform(.47,1.56,(len(U),1))
                    density[rng.integers(len(U))]=0.
                else:density=1.
                clump=np.repeat(rng.uniform(.2,1.84,(len(U),(len(V)+4)//5)),5,axis=1)[:,:len(V)]
                ok=rng.random(uu.shape)<probability*density*clump
                if ok.any():
                    xy=np.column_stack([uu[ok]+rng.uniform(-.28,.28,ok.sum()),vv[ok]+rng.uniform(-.16,.16,ok.sum())])@matrix.T
                    xy=xy[sh.contains_xy(p,xy[:,0],xy[:,1])]
                    if len(xy):
                        n=len(xy);a=angle+pi/2+rng.uniform(-.073,.073,n)
                        h=np.rint(np.clip(rng.normal(.92,.237,n),.41,1.63)*100).astype('u1')
                        flags=rng.integers(0,64,n,dtype='u1')+64*style
                        data.group(4,xy[:,0],xy[:,1],a,h,flags)
            # Infer a restrained enclosure only at a recorded churchyard.
            # Preserve its actual outline and any gate in other sources.
            if not church or p.area>47000 or p.length>1800:continue
            ring=sh.segmentize(p.simplify(.31).exterior,5.37)
            path=sh.get_coordinates(ring)
            dif=np.diff(path,axis=0);centre=(path[1:]+path[:-1])*.5
            lengths=np.hypot(dif[:,0],dif[:,1])
            a=np.arctan2(dif[:,1],dif[:,0])
            ok=lengths>.48
            flag=style+(8 if known else 0)+(16 if uid in OBJECTS else 0)+32*(seed%7)
            data.group(5,centre[:,0][ok],centre[:,1][ok],a[ok],np.rint(10*lengths[ok]).astype('u1'),
                       np.full(ok.sum(),flag,'u1'))
def furniture(db,data):
    rows=db.execute("""SELECT uid,kind,anchor_e,anchor_n,attributes FROM feature
        WHERE kind IN ('post_box','telephone_kiosk') ORDER BY id""")
    batches={6:[],7:[]}
    for uid,kind,x,y,attributes in rows:
        a=json.loads(attributes)
        colour=next(iter(a.get('colour',[])),None)
        col={'white':1,'black':2,'gold':3,'blue':4,'green':5,'cream':6,'yellow':7}.get(colour,0)
        if kind=='telephone_kiosk':
            family=next(iter(a.get('kiosk_model',[])),None)
            if not family and uid in OBJECTS and 'K6'in OBJECTS[uid]['shape']:family='K6'
            if not family and colour=='red':family='K6'
            tag={'K2':2,'K6':6,'K8':8}.get(family)
            if not tag:continue
            key=6
        else:
            form=a.get('post_box_type',[])
            if form==['pillar']:tag=1
            elif form==['lamp']:tag=2
            else:continue
            key=7
        direction=a.get('direction_grid_deg')
        h=(90-direction)%360 if direction is not None else 0.
        flags=col+(8 if direction is not None else 0)+(16 if h>=180 else 0)+(32 if uid in OBJECTS else 0)
        data.facts[(kind,tag)]+=1
        batches[key].append([x,y,np.deg2rad(h),tag,flags])
    for k,pack in batches.items():data.group(k,*np.array(pack,'f8').T)

def hints():
    data=Collect()
    with closing(greens.connect())as db:
        furniture(db,data);burial(db,data)
    ids=np.concatenate([k for k,r in data.parts])
    records=np.concatenate([r for k,r in data.parts])
    stamp('civic hints',len(records),data.facts)
    return ids,records
if __name__=='__main__':hints()
