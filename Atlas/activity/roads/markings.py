"""The route and surface streams share measured carriageway widths.
Keep the existing 24 byte street records intact. Their short OSM key is
only meaningful within a local grid cell and a single road class.
"""
import numpy as np,struct,zlib
from pathlib import Path
WIDTH=np.array([0,5.9,4.95,4.3,3.55,3.15,2.82,2.95,1.98])

def section(s,p,one,count):
    k=s['kind']
    base=WIDTH[np.minimum(k,8)]
    width=.1*p['width']
    half=np.clip(np.where(width>.3,np.clip(.5*width,.45*base,3*base),base),1.25,7.4)
    dual=one&(k<=3)
    # Do not fit additional streams through measured pinches and ramps.
    streams=np.clip(np.where(dual,np.where(half<2.93,1,np.where(half<4.28,2,
                      np.where(half<5.68,3,4))),np.where(one,1,np.where(half<5.89,1,2))),1,4)
    n=np.minimum(count,streams)
    # The two outside tyre centres straddle the centre of each painted
    # lane. On motorway shoulders leave extra clearance to the edge line.
    new=np.maximum(half,np.select([n==4,n==3,n==2],[6.42,4.93,3.22],0.))
    pitch=np.where(n==1,0.,np.minimum(3.91,1.907*new/n))
    pitch=np.where(~one,np.minimum(3.65,.939*half/n),pitch)
    pitch=np.where((n==1)&~one,np.minimum(2.06,.496*half),pitch)
    pitch=np.where((k==8)&~one,.22,pitch)
    return n,pitch

def record(s,p,one,lanes,gauge):
    good=((one&(s['kind']<=3)&(s['kind']>=1))|(gauge>0))&(p['way']!=0)
    # Include a neighbouring block when the sample point is less than
    # one sample spacing from the edge. The renderer also uses a gutter.
    x=s['x'][good]-64000.;y=s['y'][good]+4200.
    # Zero identifies the optional railway gauge profile, 1–3 the road classes.
    ident=(np.where(gauge[good],0,s['kind'][good]).astype('i8')<<16)|(p['way'][good]&65535)
    way=p['way'][good]
    n=np.where(gauge[good],gauge[good],lanes[good])
    entries=[]
    for dx in (-191,0,191):
        for dy in (-191,0,191):
            xi=(x+dx)//12000;yi=(y+dy)//12000
            mask=(xi>=0)&(xi<54)&(yi>=0)&(yi<85)
            if dx:mask &= xi!=x//12000
            if dy:mask &= yi!=y//12000
            key=((((xi+yi*54).astype('i8')<<18)|ident)[mask])
            entries.append(np.stack([key,way[mask],n[mask]],axis=1))
    return np.concatenate(entries)

def store(path,records):
    z=np.concatenate(records)
    z=z[np.argsort(z[:,0],kind='stable')]
    idx=np.flatnonzero(np.r_[True,np.diff(z[:,0])!=0])
    # A reused 16-bit key with different lane assignments is ambiguous.
    # Preserve the previous road markings in precisely those cases.
    hi=np.maximum.reduceat(z[:,2],idx);lo=np.minimum.reduceat(z[:,2],idx)
    ok=hi==lo
    places=np.ascontiguousarray((z[idx[ok],0]<<3)|hi[ok],dtype='<u8')
    assert len(places)<500000 and (np.diff(places)>0).all()
    data=places.tobytes()
    tmp=path.with_suffix('.work')
    tmp.write_bytes(struct.pack('<8sII',b'OSLANE01',len(places),zlib.crc32(data))+data)
    tmp.replace(path)
    narrow=((places>>19)&3)==0
    print('road sections',len(places)-narrow.sum(),'ambiguous',int((~ok).sum()),'lanes',np.bincount(hi[ok][~narrow]),
          'track width profiles',np.bincount(hi[ok][narrow]),flush=True)
