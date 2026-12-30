"""Build close street, rail and roadside layers from the same centrelines used
by the surface mask. © OpenStreetMap contributors, ODbL 1.0 via Geofabrik."""
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
from collections import Counter,defaultdict
import csv,numpy as np,shapely as sh,sys,struct,time,json
if __package__:from .payload import write
else:from payload import write
WEST,SOUTH,COLS=244000,79800,660
class Index:
    def __init__(self,root):self.folders=sorted(p for p in root.glob('osm_*') if not p.name.endswith('.new'))
    def glob(self,pattern):
        for d in self.folders:
            f=d/pattern.split('/')[-1]
            if f.is_file():yield f
def setup(path,stations,priority):
    global items,idx,tiers,read
    idx=Index(Path(path)/'layers')
    sys.path.insert(0,str(Path(path)/'bake'))
    from maps import read
    items=np.load(stations)
    tiers=np.zeros(660*580,dtype=np.uint8)
    for r in csv.DictReader(open(priority)):tiers[int(r['id'])]=int(r['tier'])
def cell(x,y):
    return np.floor((y-SOUTH)/600).astype('i4')*COLS+np.floor((x-WEST)/600).astype('i4')
def idsxy(q):
    return np.rint(q[:,0]*100).astype('i8')*100000000+np.rint(q[:,1]*100).astype('i8')
def chunk(block,db=None):
    x,y=block
    if db is None:db,_=read(idx,x,y)
    parts=[]
    widths=[0,5.9,4.95,4.3,3.55,3.15,2.82,2.95,1.98,0,0,0,0,0,0,0,1.85,3.3,3.2,2.95]
    for k in [1,2,3,4,5,6,7,8,16,17,18,19]:
        if k not in db:continue
        g,ident,flags,w=db[k]
        keep=((flags&6)==0)&((flags&64)==0)
        if not keep.any():continue
        g=g[keep];ident=ident[keep];flags=flags[keep];w=w[keep]
        base=widths[k]
        w=np.where((w>.3)&(w<100),np.clip(.5*w,base*.45,base*3),base)
        w=np.clip(w,1.25,7.4)
        if k==16:w[:]=1.72
        # Keep whole-way cumulative arc length and mitres until after
        # cutting into pages. Each result is owned by its midpoint only.
        g=sh.segmentize(g,18.)
        v,owner=sh.get_coordinates(g,return_index=True)
        good=owner[1:]==owner[:-1]
        a,b=v[:-1][good],v[1:][good]
        lens=np.linalg.norm(b-a,axis=1)
        valid=lens>.08
        a,b,lens,owner=a[valid],b[valid],lens[valid],owner[:-1][good][valid]
        if not len(a):continue
        f=(b-a)/lens[:,None];left=np.stack([-f[:,1],f[:,0]],axis=1);u=left.copy();v=left.copy()
        same=owner[1:]==owner[:-1]
        m=left[1:]+left[:-1]
        r=(left[1:]*m).sum(axis=1)
        m/=np.maximum(.65,r)[:,None]
        u[1:][same]=m[same];v[:-1][same]=m[same]
        run=np.cumsum(lens)-lens
        first=np.r_[True,~same]
        run-=run[np.maximum.accumulate(np.where(first,np.arange(len(a)),0))]
        mid=(a+b)*.5
        mask=(mid[:,0]>=x-60)&(mid[:,0]<x+12060)&(mid[:,1]>=y-60)&(mid[:,1]<y+12060)
        parts.append(np.column_stack((a,b,u,v,run,w[owner],flags[owner],ident[owner],lens,np.full(len(lens),k)))[mask])
    if not parts:return {},{}
    allrows=np.vstack(parts)
    if not len(allrows):return {},{}
    a,b=allrows[:,:2],allrows[:,2:4]
    mid=(a+b)/2
    ti=allrows[:,-1].astype(int)
    widths=allrows[:,9]
    # Genuine connected graph nodes. Do not mark every change of way ID.
    keys=np.concatenate((idsxy(a),idsxy(b)))
    _,back,counts=np.unique(keys,return_inverse=True,return_counts=True)
    deg=counts[back]
    n=len(a)
    flags=allrows[:,10].astype('i4')&1
    flags|=((deg[:n]>2)*2+(deg[n:]>2)*4)
    # A through road meeting a lower-order approach, within 30 deg of straight.
    links=np.flatnonzero(deg==3)
    if len(links):
        groups=links[np.argsort(keys[links])].reshape(-1,3)
        f=(b-a)/allrows[:,12:13]
        directions=np.concatenate((f,-f))[groups]
        quality=(directions*np.roll(directions,-1,1)).sum(axis=2)
        cols=np.argmin(quality,axis=1);rows=np.arange(len(cols))
        c=groups[rows,(cols+2)%3]
        ix=c%n
        main=np.maximum(ti[groups[rows,cols]%n],ti[groups[rows,(cols+1)%3]%n])
        give=(quality[rows,cols]<-.86)&(ti[ix]>main)&(ti[ix]>=4)&(ti[ix]<=7)&(allrows[ix,12]>7.5)
        np.bitwise_or.at(flags,ix[give],np.where(c[give]<n,8,16))
    # Point features remain at the mapped positions. A local projection
    # supplies a direction and width for signs and crossings.
    feats=items[(items[:,0]>=x)&(items[:,0]<x+12000)&(items[:,1]>=y)&(items[:,1]<y+12000)]
    lanes=(ti!=16)
    furniture=defaultdict(bytearray)
    sizes=Counter()
    if len(feats) and lanes.any():
        tree=sh.STRtree(sh.linestrings(np.stack([a[lanes],b[lanes]],1)))
        use=np.flatnonzero(lanes)[tree.nearest(sh.points(feats[:,:2]))]
        f=(b[use]-a[use])/allrows[use,12:13]
        d=feats[:,:2]-a[use]
        dist=np.clip((d*f).sum(axis=1),0.,allrows[use,12])
        projected=a[use]+f*dist[:,None]
        off=d[:,1]*f[:,0]-d[:,0]*f[:,1]
        pg=cell(feats[:,0],feats[:,1])
        for i in np.flatnonzero((np.linalg.norm(feats[:,:2]-projected,axis=1)<13)&(tiers[pg]>0)):
            typ=int(feats[i,2]);j=use[i];z=int(pg[i])
            if typ in (3,4,5,6,7,11,12) and abs(off[i])>widths[j]+1:continue
            xx,yy=feats[i,:2];dx,dy=f[i]
            if typ in (3,4,5,6,7,11,12):xx,yy=projected[i]
            px=xx-(WEST+(z%COLS)*600);py=yy-(SOUTH+(z//COLS)*600)
            furniture[z]+=struct.pack('<hhhhBBh',round(px*32),round(py*32),round(dx*16000),round(dy*16000),typ,round(widths[j]*24),round(off[i]*100))
            sizes['node_'+str(typ)]+=1
    own=(mid[:,0]>=x)&(mid[:,0]<x+12000)&(mid[:,1]>=y)&(mid[:,1]<y+12000)
    page=cell(*mid.T)
    chosen=np.flatnonzero(own & (tiers[np.clip(page,0,len(tiers)-1)]>0))
    chosen=chosen[np.argsort(page[chosen],kind='stable')]
    p=page[chosen]
    rows=allrows[chosen]
    kinds=ti[chosen]
    bx=WEST+(p%COLS)*600;by=SOUTH+(p//COLS)*600
    # 24 bytes per segment, angles in mitered local XY and run modulo 36 m
    data=np.zeros((len(p),12),dtype='<i2')
    data[:,0:4]=np.rint((rows[:,0:4]-np.column_stack((bx,by,bx,by)))*32.)
    data[:,4:8]=np.rint(rows[:,4:8]*10000.)
    data[:,8]=np.rint((rows[:,8]%36.)*500.)
    data[:,9]=np.rint(rows[:,9]*1000)
    data[:,10]=(kinds+256*flags[chosen]).astype('i2')
    data[:,11]=(rows[:,11].astype('i8')&65535).astype('i2')
    res={}
    for z,start,count in zip(*np.unique(p,return_index=True,return_counts=True)):
        res[int(z)]=struct.pack('<II',count,len(furniture[z])//12)+data[start:start+count].tobytes()+furniture[z]
    for z,props in furniture.items():
        if z not in res and props:res[z]=struct.pack('<II',0,len(props)//12)+props
    sizes['segments']=len(p);sizes['junctions']=int(((flags[chosen]&24)>0).sum())
    for k in np.unique(kinds):sizes['metres_'+str(k)]=float(rows[kinds==k,12].sum())
    return res,sizes
if __name__=='__main__':
    root,stations,priority,out=sys.argv[1:5]
    groups=sorted({(460000+(int(r['e'])-460000)//12000*12000,91800+(int(r['n'])-91800)//12000*12000) for r in csv.DictReader(open(priority))})
    total=Counter();pages={};t=time.monotonic()
    with ProcessPoolExecutor(4,initializer=setup,initargs=(root,stations,priority)) as pool:
        for i,(part,sizes) in enumerate(pool.map(chunk,groups)):
            assert pages.keys().isdisjoint(part)
            pages.update(part);total.update(sizes)
            if i%25==0:print(i,len(groups),len(pages),round(time.monotonic()-t,2),flush=True)
    write(out,pages)
    print(json.dumps(total,indent=1))
