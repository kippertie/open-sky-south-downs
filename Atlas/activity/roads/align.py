"""Recover the separate directed road centrelines in the southern survey.

The original adjusted survey follows a 2 m OS raster. Today's fine roads
are individual OSM ways. Near a median the old aligner can put both directions
of a motorway on one surface. Match by direction AND class before distance.
The original distance chain, indices, duration and gate positions are retained.
"""
import argparse, struct, zlib, json
from pathlib import Path
from collections import Counter
import shapely as sh
import numpy as np
from scipy.ndimage import gaussian_filter1d
from routes import Routes
from match import stations

DELTA=np.dtype([('index','<u4'),('east','<i2'),('north','<i2')])

def local_ways(code):
    e,n=64000+12000*(code%54),-4200+12000*(code//54)
    seen={}
    for f in stations(f'{e}_{n}.z'):
        with (f/f'{e}_{n}.z').open('rb') as h:
            while b:=h.read(4):
                block=zlib.decompress(h.read(struct.unpack('<I',b)[0]))
                j=0
                while j<len(block):
                    key,k,flags,_,l=struct.unpack_from('<qBBfI',block,j)
                    j+=18
                    if k in (1,2,3,4,17,18,19) and not flags&2 and (flags&1 or k==1):
                        seen.setdefault(key,(k,flags,block[j:j+l]))
                    j+=l
    if not seen:return None
    k,flags,raw=zip(*seen.values())
    geom=sh.from_wkb(raw)
    reverse=np.asarray(flags)&128!=0
    geom[reverse]=sh.reverse(geom[reverse])
    code=np.asarray(k)
    cls=np.where(code>=17,code-15,code)
    return geom,cls,np.asarray(list(seen))

def probe(xy,vec,kinds,cells):
    delta=np.zeros(len(xy))
    ways=np.zeros(len(xy),'i8')
    strength=np.zeros(len(xy))
    for code in np.unique(cells):
        rows=local_ways(code)
        if rows is None:continue
        poly,group,ident=rows
        ix=np.flatnonzero(cells==code)
        p=sh.points(xy[ix])
        here,there=sh.STRtree(poly).query(p,predicate='dwithin',distance=15.6)
        ok=(kinds[ix[here]]==group[there])
        a,b=here[ok],there[ok]
        if len(a)==0:continue
        line=poly[b]
        src=ix[a]
        along=sh.line_locate_point(line,p[a])
        def get(d):return sh.get_coordinates(sh.line_interpolate_point(line,np.maximum(0,along+d)))
        v=get(4.)-get(-4.)
        length=np.hypot(*v.T)
        u=v/np.maximum(.01,length)[:,None]
        d=get(0)-xy[src]
        dot=(u*vec[src]).sum(1)
        drift=(d*vec[src]).sum(1)
        side=d[:,1]*vec[src,0]-d[:,0]*vec[src,1]
        score=np.abs(side)+np.abs(drift)*2.4+np.minimum(28.,(1.-dot)*120.)
        pick=(dot>.902)&(np.abs(drift)<2.24)&(np.abs(side)<np.where(kinds[src]==1,15.12,9.52))
        # Prefer the best tangent, with stable tie breaking on way identity.
        c=np.lexsort((ident[b],score,src))
        c=c[pick[c]]
        c=c[np.unique(src[c],return_index=True)[1]]
        ind=src[c]
        strength[ind]=np.clip(1.-(1.-dot[c])*8.,.23,1.)/(1.+.5*np.abs(drift[c]))
        delta[ind]=side[c]
        ways[ind]=ident[b[c]]
    return delta,strength,ways

def filter_shift(s,t,w):
    if len(s)<3:return np.zeros_like(s)
    # Filter lateral residuals relative to the original s, never x or y.
    # Tighten to the known observations and tightly cap the join angle.
    metres=np.linspace(0.,s[-1],int(s[-1]/2.55)+2)
    known=w>0
    if known.sum()<3:return np.zeros_like(s)
    raw=np.interp(metres,s[known],t[known])
    gaps=np.interp(metres,s,w)
    q=gaussian_filter1d(gaps,1.53,mode='nearest')
    smooth=gaussian_filter1d(raw*gaps,1.53,mode='nearest')/np.maximum(.03,q)
    d=np.interp(metres,s[known],s[known])
    nearest=np.clip(np.searchsorted(s[known],metres),0,known.sum()-1)
    miss=np.minimum(np.abs(metres-s[known][nearest]),np.abs(metres-s[known][np.maximum(0,nearest-1)]))
    gain=np.clip((49.-miss)/32.,0.,1.)
    residual=(raw*.41+smooth*.59)*gain
    z=np.interp(s,metres,residual)
    bound=.142*np.diff(s)
    # A large change supported by only one or two samples is much more
    # likely to be an adjacent exit than a real crossover.
    for direction in (1,-1):
        for i in (range(1,len(s))if direction==1 else range(len(s)-2,-1,-1)):
            j=i-direction
            limit=bound[min(i,j)]
            z[i]=min(max(z[i],z[j]-limit),z[j]+limit)
    return z

def build(root,output,report):
    path=root/'Journeys.bin'
    src=Routes(path,'Pilot')
    align=np.zeros(len(src.r),bool)
    with path.open('rb')as h:
        assert h.read(8)==b'SDMOVE02'
        h.read(4)
        for i in range(len(src.r)):
            kind,flag,count,key,length=struct.unpack('<BBHIf',h.read(12))
            align[i]=flag==3 and 1<=kind<=3
            h.seek((10 if flag&2 else 8)*count,1)
    lines=np.flatnonzero(align)
    indices=np.concatenate([np.arange(int(src.r['first'][i]),int(src.r['first'][i])+int(src.r['n'][i])) for i in lines])
    owner=np.repeat(lines,src.r['n'][lines].astype('i8'))
    xy=np.stack((src.p['x'][indices],src.p['y'][indices]),axis=1).astype(float)
    prev=np.maximum(np.arange(len(xy))-1,0);nxt=np.minimum(np.arange(len(xy))+1,len(xy)-1)
    prev[owner!=owner[prev]]+=1;nxt[owner!=owner[nxt]]-=1
    vec=xy[nxt]-xy[prev]
    vec/=np.maximum(.01,np.hypot(*vec.T))[:,None]
    point=xy+[502000.,108000.]
    cells=(point[:,0]-64000).astype(int)//12000+54*((point[:,1]+4200).astype(int)//12000)
    k=src.r['kind'][owner]
    diff,w,ways=probe(point,vec,k,cells)
    totals=Counter();outcomes=[]
    cc=np.r_[0,np.cumsum(src.r['n'][lines],dtype='i8')]
    delta=np.zeros_like(xy)
    for r,a,b in zip(lines,cc[:-1],cc[1:]):
        s=src.p['s'][indices[a:b]].astype(float)
        q=xy[a:b]
        if np.count_nonzero(w[a:b])<3:continue
        off=filter_shift(s,diff[a:b],w[a:b])
        off*=np.clip((24100.-q[:,1])/155.,0.,1.)
        # Keep the first pilot's locally measured carriageways in the
        # original South Downs mesh, blend approaching its boundary.
        edge=np.maximum.reduce([-q[:,0],q[:,0]-24000,-q[:,1],q[:,1]-9000])
        off*=np.clip(edge/60.,0.,1.)
        shift=np.stack((-vec[a:b,1]*off,vec[a:b,0]*off),1)
        # Recheck local tangent and distance after centimetre quantisation.
        # If a contour is inconsistent, relax the correction locally.
        for _ in range(24):
            trial=q+np.round(shift,2)
            v=np.diff(trial,axis=0);p=np.diff(q,axis=0)
            ratio=(v*p).sum(1)/np.maximum(.0001,(p*p).sum(1))
            sideways=np.abs(v[:,0]*p[:,1]-v[:,1]*p[:,0])/np.maximum(.0001,(p*p).sum(1))
            bad=(ratio<.786)|(ratio>1.213)|(sideways>.234)
            if not bad.any():break
            ids=np.flatnonzero(bad)
            fused=(shift[ids]+shift[ids+1])*.5
            shift[ids]=fused;shift[ids+1]=fused
        else:
            totals['deferred']+=1;continue
        magnitude=np.hypot(*shift.T)
        if np.max(magnitude)<.132:continue
        delta[a:b]=np.round(shift,2)
        totals['adjusted']+=1
        outcomes.append([int(src.r['key'][r]),int(src.r['kind'][r]),int(b-a),round(float(np.max(magnitude)),2),
                         round(float(np.mean(np.abs(off))),3),round(float(np.mean(ways[a:b]>0)),3)])
    selected=np.flatnonzero(np.hypot(*delta.T)>.004)
    rows=np.zeros(len(selected),dtype=DELTA)
    rows['index']=indices[selected];rows['east'],rows['north']=np.rint(delta[selected].T*100).astype('i2')
    assert np.max(np.hypot(rows['east'].astype('f4'),rows['north']))<=1550
    assert np.diff(rows['index'].astype(int)).min()>0
    payload=rows.tobytes()
    crc=zlib.crc32(payload)
    with output.open('wb')as h:
        h.write(struct.pack('<8s4I',b'OSFORK01',len(src.p),len(rows),zlib.crc32(path.read_bytes()),crc));h.write(payload)
    for kind in range(1,4):
        use=k==kind
        if not use.any():continue
        mask=(w>.5)&use
        residual=diff-(delta[:,1]*vec[:,0]-delta[:,0]*vec[:,1])
        print(kind,'points',int(use.sum()),'matched',int(mask.sum()),'metres before and after at 50/95/99',
              *(np.round(np.quantile(np.abs(t[mask]),[.5,.95,.99]),2) for t in (diff,residual)),flush=True)
    print('Routes',len(lines),dict(totals),'nodes',len(rows),'CRC',crc,flush=True)
    report.write_text(json.dumps(dict(summary=totals,changes=outcomes),indent=1)+'\n')

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('resources',type=Path);ap.add_argument('output',type=Path);ap.add_argument('report',type=Path)
    args=ap.parse_args();build(args.resources,args.output,args.report)

