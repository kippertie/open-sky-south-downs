"""Measure shelter fronts against the simulator's coastline and quay paths.
Use only mapped physical beach huts. Keep pitch points, caravan parks and
adjoining buildings outside this pass.
"""
from ..model import *
from ..sample import evaluate,shore,water,route
from ...houses.holiday import read
from ...terrain import full
from scipy.spatial import cKDTree
import math,json
from collections import Counter
from dataclasses import dataclass
from bake.maps import axes

@dataclass
class Hut:
    x:float
    y:float
    r:float
    l:float
    w:float
    low:float
    deck:float
    height:float
    hove:bool
    raised:bool
    key:int
    spit:bool=False

def block(x,y):
    return 64000+12000*((int(x)-64000)//12000),-4200+12000*((int(y)+4200)//12000)

def collect(final=False):
    totals=Counter()
    # Read in strips so no single lookup returns geometry for all holiday parks.
    polys=[];info=[];sandbank=[]
    for south in range(-4200,1015800,48000):
        for v in read(64000,south,712000,south+48000,kinds='structure'):
            if v['subtype']not in ('beach_hut','cabin'):continue
            g=v['geometry']
            if not (south<=g.centroid.y<south+48000):continue
            spit=v['subtype']=='cabin'
            if spit and not (418010<g.centroid.x<418395 and 90570<g.centroid.y<91530):continue
            totals['sandbank_source' if spit else 'source']+=1
            if g.area<1.75 or g.area>193:continue
            if not g.is_valid:g=sh.make_valid(g)
            x,y=g.centroid.coords[0]
            if block(x,y)not in full:continue
            polys.append(g)
            info.append(v['attributes']);sandbank.append(spit)
    g=np.asarray(polys,object)
    p,l,w,a=axes(g)
    groups=[]
    for t in range(len(g)):
        ar=g[t].area
        if not (1.16<=w[t]<=5.42 and l[t]<=52.5 and ar>.669*w[t]*l[t]):
            totals['irregular']+=1;continue
        x,y=p[t]
        # Do not divide a long polygon unless the map contains the
        # separate footprints. Avoid guessing a run of false neighbours.
        if l[t]>9.4 or (l[t]>6.5 and l[t]>2.98*w[t]):
            totals['collective']+=1;continue
        groups.append(t)
    hits=set();i,j=sh.STRtree(g).query(g,predicate='intersects')
    for t,u in zip(i[i<j],j[i<j]):
        if g[t].intersection(g[u]).area>.56*min(g[t].area,g[u].area):
            hits.add(t if g[t].area>=g[u].area else u)
    valid=np.asarray([t for t in groups if t not in hits],int)
    totals['duplicates']=len(groups)-len(valid)
    p,l,w,a=[q[valid] for q in (p,l,w,a)]
    n=len(p)
    axis=a[:,None]+np.arange(4)[None,:]*(math.pi*.5)
    vectors=np.stack((np.cos(axis),np.sin(axis)),axis=2)
    distances=np.array([4.,8.,14.,22.,35.,54.,82.,127.,183.,261.,402.])
    uv=p[:,None,None,:]+vectors[:,:,None,:]*distances[None,None,:,None]
    corners=p[:,None,:]+.43*(l[:,None,None]*vectors[:,0:1,:]*np.array([-1,1,1,-1])[None,:,None]+
                          w[:,None,None]*vectors[:,1:2,:]*np.array([-1,-1,1,1])[None,:,None])
    points=np.concatenate((p[:,None,:],corners,uv.reshape(n,-1,2)),axis=1)
    raw=evaluate(points.reshape(-1,2)).reshape(n,-1)
    q=raw[:,5:].reshape(n,4,-1);first=raw[:,:5]
    # Score the open direction of the land/water boundary. A single
    # angular sample across a breakwater must not turn a whole frontage.
    wet=((water(q)>0)|(shore(q)<=0))&(q['pitch']>0)
    sea=(wet*np.exp(-distances[None,None,:]/99.)).sum(axis=2)
    # Local rows of huts tend to face in one direction. Along-row faces
    # are unlikely to carry the main double doors.
    tree=cKDTree(p)
    near,ix=tree.query(p,9)
    delta=p[ix[:,1:]]-p[:,None,:]
    weight=np.where(near[:,1:]<18.,1./(near[:,1:]+1),0)
    unit=delta/np.maximum(.05,near[:,1:,None])
    beside=(np.abs(np.einsum('nad,nbd->nab',vectors,unit))**4*weight[:,None,:]).sum(2)
    smooth=sea[:,:,None]*vectors
    desire=smooth.sum(1)
    average=np.sum(desire[ix]*(1/(near[:,:,None]+7.)),axis=1)
    reference=desire+average*2.63
    seaward=np.einsum('nad,nd->na',vectors,reference)
    # Favour a narrow gable. On the open coast the shoreline is the
    # deciding evidence, especially on nearly square plans.
    score=seaward-beside*2.17
    score[:,[0,2]]+=np.clip(.93*(l-w),0.,1.57)[:,None]
    score+=.27*np.isin(route(q[:,:,:3]),[44,104,155,206]).sum(2)
    # Inside buildings or over an estuary, use the unobstructed face.
    # Test each face just beyond the recorded wall and again at the
    # threshold. In a double row the sea may lie behind another hut.
    dims=np.stack([l,w,l,w],1)
    probes=p[:,None,None,:]+vectors[:,:,None,:]*(.5*dims[:,:,None,None]+np.array([.32,.91,1.78])[None,None,:,None])
    i,j=sh.STRtree(g[valid]).query(sh.points(probes.reshape(-1,2)),predicate='within')
    occupied=np.zeros((n,4,3),bool)
    occupied.ravel()[i[i//12!=j]]=True
    score-=occupied@np.array([42.,21.,5.1])
    spit=np.array(sandbank)[valid]
    score[spit,1::2]-=17.4
    side=np.argmax(score,1)
    output=[];dropped=Counter()
    for k,t in enumerate(valid):
        x,y=p[k]
        z=first['z'][k]
        if not first['pitch'][k,0]:dropped['outside']+=1;continue
        if shore(first[k,0])<-.56 or water(first[k,0])and z[0]<.1:
            dropped['wet']+=1;continue
        if route(first[k,0]) in (206,246,210,225):dropped['traffic']+=1;continue
        if z.max()-z.min()>1.94 or z.max()>167:dropped['steep']+=1;continue
        if np.max(sea[k])<.2 and z.max()>18.:dropped['inland']+=1;continue
        u=side[k]
        # r points along the row. The entrance always faces local -y.
        angle=axis[k,u]+math.pi*.5
        width,depth=(w[k],l[k]) if u%2==0 else (l[k],w[k])
        if width>5.85 or depth<1.17:dropped['large']+=1;continue
        hove=526100<x<530300 and 103760<y<104990 and width<2.73 and depth<2.92
        if hove:width=depth=1.83
        else:width=max(1.23,width-.123);depth=max(1.22,depth-.152)
        base=max(float(z.max())+.079,.22)
        key=(round(x*10)*4493^round(y*10)*263047)&0xffffffff
        roof=info[t].get('height_m',0)
        is_spit=sandbank[t]
        total=2.47 if hove else float(roof)if roof and 2.07<roof<5.3 else 2.45+.17*min(3.,max(0.,width-1.7))+.221*((key>>11)%17/17.)
        if is_spit:
            total=min(4.82,max(3.65,2.47+.409*width+.255*((key>>5)%31/31.)))
            if roof and 3.25<roof<5.33:total=float(roof)
            totals['sandbank']+=1
        output.append(Hut(float(x),float(y),float(angle%tau),float(width),float(depth),float(z.min()),base,total,
                          bool(hove),bool(base-z.min()>.45),key,bool(is_spit)))
        totals['hove']+=int(hove)
        totals['fit']+=1
    totals.update(dropped)
    return output,totals
if __name__=='__main__':
    from dataclasses import asdict
    data,totals=collect()
    file=SRC/'roofs/holiday/fronts.json'
    file.write_text(json.dumps([asdict(v)for v in data]))
    print(totals)

