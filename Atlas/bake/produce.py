"""Build independently pageable Open Sky scenery. SW origins and widths in BNG metres.
Derived from Open Sky Tools/Northern.py and LashamFinish.py by John Marchant.
"""
import sys,os,time,json,struct,zlib,collections,math,io
from pathlib import Path
import numpy as np,cv2,shapely as sh
from PIL import Image
from rasterio.features import rasterize
from rasterio.transform import Affine
from maps import vector,original,axes,decks
import tone
here=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(here))
from elevation.heights import Heights
from satellite.seasonal import Seasonal,blend
cv2.setNumThreads(1)
def save(path,data):
    tmp=path.with_suffix(path.suffix+'.part')
    tmp.write_bytes(data)
    tmp.replace(path)
def jpg(path,data):
    f=io.BytesIO()
    Image.fromarray(data[::-1]).save(f,format="JPEG",quality=95,subsampling=0,comment=b'Contains modified Copernicus Sentinel data. Contains OS data Crown copyright 2026. OSM contributors ODbL 1.0. UKFields Bancroft and Wilkins.')
    save(path,f.getvalue())
def bake(X,Y,data,out,preview=False,national=False,seasonal=None):
    t0=time.monotonic()
    W=H=12000
    P=60;S=2400;D=S+P*2
    base=out/f'{X}_{Y}'
    def path(s):return base.with_suffix(s)
    if national:
        from atlas import terrain,fields as parcels
        dtm,first,valid=terrain.returns(X,Y)
    else:dtm,first,valid=Heights(data/'elevation').read(X-P,Y-P,W+2*P,H+2*P)
    # Tide polygons end at OS sheet edges offshore. The Sentinel water
    # mask is continuous across sheets and includes only water bodies
    # connected to the sea. Require local low ground or a missing return
    # as well, so that high ground and reclaimed land remain playable.
    offshore=None
    if national:
        offshore=terrain.cover(X-P,Y-P,dtm.shape[1],dtm.shape[0],5)==0
    elif not valid.all() or np.any(dtm<=.04):
        extent=json.loads((here/'extent.json').read_bytes())
        west=min(e for e,n in extent)-18000
        north=max(n for e,n in extent)+12000+18000
        water_path=here/'pack/XC/Water.png'
        coast=cv2.imread(str(water_path),cv2.IMREAD_GRAYSCALE)
        if coast is None:raise FileNotFoundError(water_path)
        i=(X-P-west+2+5*np.arange(dtm.shape[1]))//40
        j=(north-Y+P-3-5*np.arange(dtm.shape[0]))//40
        offshore=coast[np.ix_(j,i)]>5
        del coast
    reliable=valid & np.isfinite(first)
    tops=np.where(reliable,first-dtm,0).clip(0,31.5)
    if national:
        z=np.memmap(path('.dtm'),mode='r',dtype='<i2',shape=(1201,1201))
    elif preview:
        assert valid.all()
        z=np.rint(cv2.blur(dtm,(2,2))[12:2413:2,12:2413:2]*10).astype('<i2')
    else:
        from elevation.ground import ground
        z=ground(X,Y)
    assert z.shape==(1201,1201) and z.dtype=='<i2'
    sat,may,conf=Seasonal(seasonal or data/'satellite').read(X-P,Y-P,W+2*P,H+2*P)
    trees,cl,directions,homes,spans,inputs,db=vector(here/'layers',X,Y)
    croptype=parcels.refine(trees['farm'],cl) if national else None
    outline=decks(X,Y,spans,first,z.astype('f4')*.1)
    air=np.zeros((240,240,4),dtype='u1')
    # A 4-pixel common border allows mipmapped filtering through a block edge.
    summer=np.zeros((1208,1208,3),'u1');spring=np.zeros_like(summer)
    pack={};stats=collections.Counter()
    print('sources',inputs,'dtm',float(valid.mean()),'prepared',round(time.monotonic()-t0,2),flush=True)
    def process(x,y):
        ax,ay=X+x-P,Y+y-P
        region=sh.box(ax,ay,ax+D,ay+D)
        def get(name):
            if name not in trees:return np.empty(0,int),np.empty(0,object)
            tree=trees[name]
            ids=np.sort(tree.query(region))
            return ids,tree.geometries[ids]
        def make(polys,m,values=None,dtype='u1'):
            shape=(D//m,D//m)
            if not len(polys):return np.zeros(shape,dtype)
            return rasterize(polys if values is None else zip(polys,values),out_shape=shape,transform=Affine(m,0,ax,0,m,ay),default_value=1,dtype=np.dtype(dtype).name)
        def layer(k,m,w=0):
            ids,q=get(k)
            return make(sh.buffer(q,w,quad_segs=2) if w else q,m)
        def resize(img,m,how=cv2.INTER_LINEAR):return cv2.resize(img,(D//m,D//m),interpolation=how)
        def shrink(img,m):return resize(img,m,cv2.INTER_AREA)
        def source(img,m):return img[y//m:(y+D)//m,x//m:(x+D)//m]
        tide=layer('tide',2)
        beach=layer('foreshore',2)
        water=layer('SurfaceWater_Area',2)|(tide&(beach==0))
        # OS coastal no-return cells over sea are omitted from inland water polygons.
        void=~source(valid,5)
        if offshore is not None:
            coarse=source(dtm,5)
            wet=void | (coarse<=.04)
            if national or Y>=120000 or not void.any():
                wet &= source(offshore,5)
            mask=cv2.morphologyEx(wet.astype('u1'),cv2.MORPH_OPEN,np.ones((9,9),'u1'))
            water|=resize(mask,2)&(beach==0)
        drain=layer('SurfaceWater_Line',2)
        def dist(mask):return cv2.distanceTransform(mask,cv2.DIST_L2,5)
        gap=np.clip(dist(1-water)-dist(water),-15,15)
        bank=np.clip(np.rint(128+8*cv2.GaussianBlur(gap,(7,7),.94)),8,248).astype('u1')
        bank[(drain>0)&(gap>2)]=108
        asphalt=layer('parking',1)
        paths=np.zeros_like(asphalt)
        for k in (52,74,64,'parking',155,206,246,104,'RailwayTrack','apron','taxiway','runway'):
            m=layer(k,1,1.52 if k=='RailwayTrack' else 0)
            paths[m!=0]={'parking':138,'RailwayTrack':104,'apron':210,'taxiway':210,'runway':225}.get(k,k)
        if 'osroad' in trees:
            missed=(layer('osroad',1)!=0)&(cv2.dilate(paths,np.ones((9,9),'u1'))==0)
            paths[missed]=155
        mown=layer('mown',1)
        # The flight model reserves 44 for maintained turf. Paint it separately
        # from paved taxiways, aprons and tarmac, including strips outside fences.
        grass=(shrink(mown.astype('f4'),2)>=.5)
        roads=shrink(paths,2)
        roads[grass&(roads<130)]=44
        decks=layer('bridges',2)
        roads[(water!=0)&(decks==0)]=0
        built=layer('Building',5)|layer('Glasshouse',5)
        woodland=layer('Woodland',5)
        hedge=layer('hedge',5,1.65)
        canopy=source(tops,5).copy()
        missing=~source(reliable,5)
        canopy[missing & (woodland!=0)]=11.5
        canopy[missing & (built!=0)]=6.5
        if national:
            scrub=layer('scrub',5)
            # Break up missing paired returns with a reproducible canopy.
            # Neighbouring samples share knots across every page boundary.
            if missing.any():
                cover_noise=tone.noise(ax//5,ay//5,D//5,D//5,5)
                canopy[missing&(woodland!=0)]+=np.clip(3.1*cover_noise[missing&(woodland!=0)],-6,9)
                screen=missing&(scrub!=0)&(woodland==0)&(built==0)
                canopy[screen]=np.clip(2.2+1.65*cover_noise[screen],.2,5.4)
            # A cliff edge is often detected in a surface scan several
            # metres away from the terrain return. It is not a row of trees.
            ground=np.nan_to_num(source(dtm,5),nan=0.)
            step=cv2.dilate(ground,None)-cv2.erode(ground,None)
            bare=((step>7.5)|((layer('stone',5)!=0)&(step>3.3))|(layer('cliff',5,3.8)>0))
            canopy[bare&(built==0)&(woodland==0)]=0.
        h=canopy.copy()
        h[(woodland!=0)&(h<2)&(cv2.blur(h,(5,5))>5.4)]=3.
        h[hedge!=0]=np.maximum(h[hedge!=0],2.12)
        # Ignore transient aircraft returns on the grass, keep the measured perimeter woods.
        mask=layer('field',5)|shrink(mown,5)
        h[(h<1.48)|(built!=0)|(shrink(paths,5)>66)|(resize(water,5)>0)|(resize(decks,5)>0)|((mask!=0)&(woodland==0)&(h<8.5))]=0
        c=np.minimum(63,np.rint(h*2)).astype('u1')
        ii,lots=get('parking');lots=lots[sh.area(lots)>85]
        if len(lots):
            codes=64+np.rint(64*axes(lots)[3]/np.pi).astype(int)%64
            align=make(lots,5,codes)
            park=(align>0)&(shrink(asphalt.astype('f4'),5)>.94)&(built==0)&(c==0)
            c[park]=align[park]
        c[built!=0]=128+np.maximum(12,np.rint(canopy[built!=0]*2)).astype('u1')
        ii,plots=get('farm')
        ids=make(plots,2,np.arange(1,len(ii)+1),'u2')
        code=np.r_[0,cl[ii]].astype('u1')[ids]
        if national:cropcode=np.r_[0,croptype[ii]].astype('u1')[ids]
        kind=np.r_[0,directions[ii]].astype('u1')[ids]
        kind[(bank<197)|(roads!=0)]=0
        kind[(drain>0)&(water==0)]=3
        # Use the estuary mud class on surveyed foreshore, retaining
        # heights from the survey even on steep exposed banks.
        kind[(beach!=0)&(bank<190)&(roads==0)]=2
        kind[decks!=0]=4
        inside=(cv2.dilate(ids,None)==cv2.erode(ids,None))&(ids>0)
        edge=np.where(code>0,np.minimum(31,1+np.rint(2*dist(inside.astype('u1')))),0).astype('u1')
        # Remove crop marks under measured roofs, open water and transport.
        shelter=resize((c>=128).astype('u1'),2)>0
        code[(bank<128)|(roads>35)|shelter]=0
        edge[code==0]=0
        photo=source(sat,10).astype('f4')
        if national:parcels.tint(photo,cropcode,code)
        def tint(rgb,u):
            a=u[:,:,None]
            photo[:]=photo*(1-a)+np.array(rgb,'f4')*a
        top=np.minimum(np.where((c&64)!=0,0,c&63),45).astype('f4')
        shade=np.clip(resize(np.roll(cv2.GaussianBlur(top,(5,5),1.25),(1,-1),(0,1)),10)/31,0,1)
        photo*=1-.17*shade[:,:,None]
        if national:
            tint([109,105,80],.14*shrink(layer('heath',5).astype('f4'),10))
            tint([65,83,51],.17*shrink(scrub.astype('f4'),10))
            tint([143,138,124],.32*shrink(layer('stone',5).astype('f4'),10))
        tint([52,74,43],.44*shrink(((c>0)&(c<64)).astype('f4'),10))
        residential=cv2.GaussianBlur(shrink(built.astype('f4'),10),(9,9),2)
        tint([120,113,105],np.clip((residential-.16)*2,0,.72))
        tint([121,110,99],.52*shrink(built.astype('f4'),10))
        tint([132,152,89],.56*shrink(mown.astype('f4'),10))
        tint([126,126,118],.91*shrink(np.minimum(1.,paths.astype('f4')/170),10))
        tint([112,109,101],.85*shrink(asphalt.astype('f4'),10))
        tint([160,147,118],.73*shrink(beach.astype('f4'),10))
        tint([69,95,96],.8*shrink(water.astype('f4'),10))
        tint([87,96,78],.35*shrink(drain.astype('f4'),10))
        solar=layer('solar',2)
        tint([64,76,86],.78*shrink(solar.astype('f4'),10))
        eligible=shrink(((bank>146)&(roads<25)&(code>=64)).astype('f4'),10)
        late,early=blend(photo,source(may,10),source(conf,10),eligible)
        # Only emit outer gutters on the corresponding outside edges.
        a,b=x//10,y//10; L=4 if not a else 0; B=4 if not b else 0
        R=4 if x+S==W else 0; T=4 if y+S==H else 0
        for dst,src in [(summer,late),(spring,early)]:
            dst[b+4-B:b+244+T,a+4-L:a+244+R]=src[6-B:246+T,6-L:246+R]
        tone2=tone.make(ax,ay,code,edge,np.where(c<64,.5*c,0).astype('f4'),late,early)
        # Same 10m quadrature and 50m cover channels as Tools/RangeAir.cpp.
        cells=np.s_[32:1230:5,32:1230:5]; oc=c[13:492:2,13:492:2]
        fields=code[cells]>>5
        water10=bank[cells]<128
        tree10=(~water10)&(((oc<64)&(oc>5))|(fields>=6))
        dry10=(~water10)&(~tree10)&((oc>=128)|(roads[cells]>74)|(fields==4)|(fields==5))
        for k,src in enumerate((tree10,water10,dry10,~(tree10|water10|dry10))):
            air[y//50:y//50+48,x//50:x//50+48,k]=np.rint(255.*src.reshape(48,5,48,5).mean(axis=(1,3)))
        for j in range(4):
            for i in range(4):
                u=x+i*600;v=y+j*600
                idx=v//600*20+u//600
                if original(X+u,Y+v):continue
                def crop(img,m,n,p=0):
                    s=(P+i*600)//m-p;t=(P+j*600)//m-p
                    return img[t:t+n,s:s+n]
                alt=z[v//10:v//10+61,u//10:u//10+61].copy()
                alt[:,1:]=np.diff(alt,axis=1)
                wet=crop(bank,2,308,4)
                lane=crop(roads,2,308,4); obs=crop(c,5,124,2)
                raw=wet.tobytes()+lane.tobytes()+crop(kind,2,308,4).tobytes()+obs.tobytes()+alt.tobytes()+homes[idx]
                field=crop(code,2,308,4)
                turf=zlib.compress(field.tobytes()+crop(edge,2,308,4).tobytes()+crop(tone2,2,308,4).tobytes(),4) if field.any() else b''
                pack[idx]=(zlib.compress(raw,4),len(raw),int(np.any(wet<128)),turf)
                stats['roofs']+=len(homes[idx])//11
                stats['water_m2']+=int((wet[4:-4,4:-4]<128).sum()*4)
                stats['woody_m2']+=int(((obs[2:-2,2:-2]>0)&(obs[2:-2,2:-2]<64)).sum()*25)
                stats['fields_m2']+=int((field[4:-4,4:-4]!=0).sum()*4)
                stats['transport_m2']+=int((lane[4:-4,4:-4]>35).sum()*4)
    for y in range(0,H,S):
        for x in range(0,W,S):process(x,y)
        print(X,Y,y,len(pack),round(time.monotonic()-t0,1),flush=True)
    assert len(pack)==sum(not original(X+i*600,Y+j*600) for j in range(20) for i in range(20))
    buf=io.BytesIO()
    buf.write(struct.pack('<8sii',b'OSXC0002',X,Y))
    for i in range(400):
        compressed,n,wet,turf=pack.get(i,(b'',0,0,b''))
        buf.write(struct.pack('<4I',len(compressed),n,wet,len(turf)))
    buf.write(outline)
    for i in sorted(pack):
        compressed,n,wet,turf=pack[i]
        buf.write(compressed);buf.write(turf)
    assert summer.max(axis=2).mean()>15 and (summer.max(axis=2)==0).mean()<.002
    jpg(path('.jpg'),summer);jpg(path('.may.jpg'),spring)
    save(path('.air'),air.tobytes())
    save(path('.pages'),buf.getvalue())
    stats.update(dict(pages=len(pack),e=X,n=Y,seconds=round(time.monotonic()-t0,1),size=buf.tell(),bridges=struct.unpack_from('<I',outline,8)[0]))
    print(dict(stats),flush=True)
    stats=dict(stats,inputs=inputs,valid=float(valid.mean()),returns=float(reliable.mean()))
    dst=(data/'metrics')if national else out.parent
    dst.mkdir(exist_ok=True,parents=True)
    if national:stats['cropFields']=int((croptype>0).sum())
    save(dst/(base.name+'.json'),json.dumps(stats).encode())
    return stats
if __name__=='__main__':
    data=Path(os.environ.get('XC_INPUTS',str(Path(__file__).resolve().parents[1]/'cache')))
    preview='--preview' in sys.argv
    out=here/('trial' if preview else 'pack')/'XC'
    out.mkdir(parents=True,exist_ok=True)
    bake(int(sys.argv[1]),int(sys.argv[2]),data,out,preview)
