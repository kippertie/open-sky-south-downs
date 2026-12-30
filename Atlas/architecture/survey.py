"""Measure elevated forms inside mapped church and defensive footprints.
Each 6 km cache entry is independent. The last partial run can be resumed.
"""
from pathlib import Path
import json,math,argparse,collections
import numpy as np
import shapely as sh
import rasterio as rio
from footprints import block

def angle(g):
    outline=max(sh.get_parts(g),key=lambda a:a.area).exterior
    x=np.diff(sh.get_coordinates(outline),axis=0)
    lengths=np.linalg.norm(x,axis=1)
    phi=np.arctan2(x[:,1],x[:,0])
    w=np.minimum(lengths,19.)*np.minimum(lengths/2.,1.)
    z=(w*np.exp(4j*phi)).sum()
    a=math.atan2(z.imag,z.real)/4
    p=sh.get_coordinates(outline)
    c,s=math.cos(a),math.sin(a)
    l,d=np.ptp(p@np.array([[c,-s],[s,c]]),axis=0)
    if d>l:a+=math.pi*.5;l,d=d,l
    return round(a,5),round(l,2),round(d,2)
def read(p):
    with rio.open(p) as src:
        if src.crs.to_epsg()!=27700 or not np.allclose(src.res,(5.,5.),rtol=0.,atol=1e-7) or (src.height,src.width)!=(1232,1232):
            raise ValueError('Expected an Open Sky 5 m EA elevation tile')
        a=src.read(1,masked=True).astype('f4',copy=False).filled(np.nan)[::-1]
        a[(a<=-400.)|(a>=1500.)]=np.nan
        return a,src.bounds
def sample(b,z,x,y,g,os,kind):
    west,south,east,north=b
    l,b,r,t=g.bounds
    i0=max(0,int((l-west)//5)-3);j0=max(0,int((b-south)//5)-3)
    i1=min(z.shape[1],int((r-west)//5)+4);j1=min(z.shape[0],int((t-south)//5)+4)
    h=z[j0:j1,i0:i1]
    if not h.size:return
    xx,yy=np.meshgrid(west+2.5+np.arange(i0,i1)*5,south+2.5+np.arange(j0,j1)*5)
    inside=sh.contains_xy(g,xx,yy)&np.isfinite(h)
    if kind=='church' and os is not None:
        inside&=sh.contains_xy(os.buffer(.65),xx,yy)
    count=int(inside.sum())
    if count<(4 if kind=='church' else 1):return
    # The highest return must be within the footprint, with supporting
    # roof samples. A single high pixel in the adjacent garden is a tree.
    values=h[inside];level=float(np.median(values))
    j,i=np.unravel_index(np.argmax(np.where(inside,h,-1)),h.shape)
    E,N,peak=xx[j,i],yy[j,i],float(h[j,i])
    if kind=='church' and (peak<14.3 or level<3.7 or peak-level<5.1 or count<5 or peak>125):return
    if kind=='defence' and (peak<8.5 or peak>60 or level<4.):return
    if kind=='tower' and (peak<13.5 or peak>125):return
    d=np.hypot(xx-E,yy-N)
    hood=(d<=8.1)&inside
    neighbours=hood&(d>.1)
    next_peak=float(h[neighbours].max()) if neighbours.any() else 0
    ridge=inside&(d<=8.1)&(h>=max(level+2.,peak*.64))
    # Reject peaks continuous with taller tree crowns beyond the walls.
    outside=~sh.contains_xy(g.buffer(.85),xx,yy)&np.isfinite(h)
    crown=int((outside&(d<=7.5)&(h>=peak*.88)).sum())
    support=int((hood&(h>=max(level+1.,peak*.53))).sum())
    if kind=='church' and (next_peak<max(10.,.72*level) or crown>1 or (crown and support<2) or support<2 and peak<22.):return
    if kind=='defence' or kind=='tower' and g.area<240:
        anchor=g.centroid
    else:
        weights=np.where(ridge,(np.maximum(h-level,0.)+.25)**1.45,0.)
        if not np.isfinite(weights).all() or weights.sum()<=0:return
        anchor=sh.Point(float((xx*weights).sum()/weights.sum()),float((yy*weights).sum()/weights.sum()))
    a,l,w=angle(g)
    if kind=='church' and (l<13 or w<5.6 or w>77 or l>178 or g.area>8100):return
    if kind in ('defence','tower') and (w>40 or l>42):return
    # Pull a partially sampled peak into its masonry outline, by no more
    # than a single sample spacing. Retain a physically plausible width.
    if kind=='church':
        inner=g.buffer(-min(3.2,.33*w))
        if inner.is_empty:inner=g.buffer(-2.2)
        if inner.is_empty:return
        if not inner.covers(anchor):
            edge=sh.shortest_line(anchor,inner)
            if edge.length>4.0:return
            anchor=sh.Point(edge.coords[-1])
        width=max(4.6,min(11.5,2.05*anchor.distance(g.boundary),w*.88,5.55+1.28*math.sqrt(support)))
        if sh.Point(E,N).distance(anchor)>6.3:return
    else:
        if not g.covers(anchor):return
        width=max(3.6,min(w,21.))
    return [round(anchor.x,2),round(anchor.y,2),a,round(width,2),round(peak,2),round(next_peak,2),
            round(level,2),count,support,crown,round(E,2),round(N,2),l,w]
def process(candidates,elevation,results):
    rows=collections.defaultdict(list)
    for uid,(kind,t,wkt,os,overlap) in json.loads(candidates.read_text()).items():
        if kind in ('cooling','reviewed'):continue
        g=sh.from_wkt(wkt);p=g.centroid
        rows[block(p,6000)].append((uid,kind,g,os))
    results.mkdir(exist_ok=True,parents=True)
    skipped=ready=accepted=0
    for (x,y),items in sorted(rows.items()):
        dest=results/f'{x}_{y}.json'
        pair=[elevation/f'{tag}-{x}-{y}.tif' for tag in ('dtm','first')]
        if not all(p.exists() for p in pair):skipped+=1;continue
        extra=[elevation/'wales'/p.name for p in pair]
        wales=all(p.exists() for p in extra)
        sources=pair+extra if wales else pair
        if dest.exists() and max(p.stat().st_mtime_ns for p in sources)<=dest.stat().st_mtime_ns:
            ready+=1;continue
        ground,b=read(pair[0]);first,bb=read(pair[1])
        if not np.allclose(b,bb,rtol=0.,atol=1e-6) or abs(b.left-x+80)>1e-6 or abs(b.bottom-y+80)>1e-6:raise ValueError('Misaligned survey')
        z=first-ground
        if wales:
            # Never difference heights acquired by different surveys.
            # Only paired Welsh DSM/DTM pixels can fill a missing return.
            dtm,b1=read(extra[0]);dsm,b2=read(extra[1])
            if not all(np.allclose(p,b,rtol=0.,atol=1e-6) for p in (b1,b2)):raise ValueError('Misaligned Welsh survey')
            fill=~np.isfinite(z)&np.isfinite(dtm)&np.isfinite(dsm)
            z[fill]=dsm[fill]-dtm[fill]
        z[(z<-.7)|(z>155)]=np.nan
        observed={}
        for uid,kind,g,os in items:
            v=sample(b,z,x,y,g,sh.from_wkt(os) if os else None,kind)
            if v is not None:
                if uid[0]=='n' and kind in ('tower','defence') and os:
                    v[2]=angle(sh.from_wkt(os))[0]
                if wales and fill[int((v[11]-b.bottom)//5),int((v[10]-b.left)//5)]:
                    v.append('DMW5')
                observed[uid]=v
        tmp=dest.with_suffix('.part');tmp.write_text(json.dumps(observed,separators=(',',':'))+'\n');tmp.replace(dest)
        ready+=1;accepted+=len(observed)
    print('Available',ready,'of',len(rows),'tiles with candidates, awaiting',skipped,'new features',accepted,flush=True)
    return skipped

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('candidates','elevation','results'):p.add_argument(k,type=Path)
    p.add_argument('--complete',action='store_true')
    a=p.parse_args()
    missing=process(a.candidates,a.elevation,a.results)
    if missing and a.complete:raise ValueError('The full set of first returns is required')
