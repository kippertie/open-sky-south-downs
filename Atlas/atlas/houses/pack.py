"""Emit a complete replacement housing plan per block, independent of
the older 11-byte plan stored in the general maps. A marker on an empty
page is intentional. The old contents need to be suppressed there too.
"""
from .outline import fused,match_points,shared
from .relief import Surface
from .reconcile import separate,register
from .masses import *
from .read_roofs import cache
from ..terrain import SRC,HOME,areas,legacy,write,name
from bake.maps import axes
import shapely as sh
import argparse,struct,collections,json,time,os,zlib,io
from pathlib import Path
from scipy.spatial import cKDTree
ROOT=SRC.parent
DEST=ROOT/'pack/Houses'
record=struct.Struct('<HHhHHB6BHB')
assert record.size==20
header=struct.Struct('<8sii400I')
def profiles(bays,surface,stats):
    # A 5 x 7 interior profile, with the central pitch and both eaves
    # sampled independently. Roof peaks are trimmed to reject a chimney
    # or foliage just inside an outline.
    stats['bays']=len(bays)
    for o in range(0,len(bays),32768):
        group=bays[o:o+32768]
        x,y,r,l,w=np.array([(t.x,t.y,t.angle,t.l,t.w)for t in group],'f8').T
        u=(l[:,None,None]*np.array([[-.348,-.172,0,.172,.348]]))
        v=(w[:,None,None]*np.array([[-.39,-.26,-.13,0,.13,.26,.39]]).T)
        c=np.cos(r)[:,None,None];s=np.sin(r)[:,None,None]
        a=(x[:,None,None]+c*u-s*v-surface.x).astype('i4').clip(0,surface.side-1)
        b=(y[:,None,None]+s*u+c*v-surface.y).astype('i4').clip(0,surface.side-1)
        cell=surface.sparse[b//5,a//5]
        fine=np.zeros(len(group),bool)
        if surface.grid is not None:
            large=surface.grid[b,a];fine=(large>0).sum((1,2))>=27
            cell[fine]=large[fine]
        vals=(cell.astype('f4')-1)*.2
        lo,med,peak=np.sort(vals.reshape(len(group),-1),axis=1)[:,[7,18,31]].T
        span=np.round(np.median(vals,axis=2),1)
        ridge=np.maximum(0,np.mean(span[:,2:5],axis=1)-.5*(span[:,0]+span[:,-1]))
        # On a broad deck one outside strip may fall in a yard. A
        # high level central platform outweighs a false steep roof fitted
        # to the sudden drop at that edge. Require support along both
        # directions and preserve any stated pitch.
        middle=vals[:,1:-1,1:-1].reshape(len(group),-1)
        deck=(np.ptp(np.sort(middle)[:,[2,-3]],axis=1)<1.14)&(med>=4.)&(peak-med<1.21)
        for j,t in enumerate(group):
            if t.flags&ANNEX and t.flags&MEASURED and t.h:
                # A lower link was measured away from both adjoining
                # gables before the generic whole-roof fit.
                stats['link_height']+=1
                continue
            k,levels,mapped,rise,shape,wall,roof=t.meta
            high=float(peak[j]);mid=float(med[j]);low=float(lo[j]);d=float(ridge[j])
            domestic=t.use in (0,7)
            if t.flags&ANNEX:levels=mapped=rise=0
            if fine[j] and high<1.36 and low>=0 and k in (0,1,12,13) and t.use==5:
                # A small obsolete shed has no measurable surface.
                t.use=-1;stats['absent_small']+=1;continue
            maxheight=15.8 if domestic else 7.4 if t.use==5 else 26.
            tag=mapped*.2 if 13<=mapped<=maxheight*5 else 0.
            if tag:high=tag
            # Tall unlabelled wings can sit just above the generic
            # decimetre byte range. Keep the top of that range if the
            # whole floor plate supports it. Dedicated tower geometry
            # still takes precedence over any such basic block.
            if (high>26 and t.use==3 and k in (8,16,17) and fine[j] and
                mid>=18.7 and low>=12.34 and high<=max(36.,mid*1.34)):
                stats['upper_limit']+=1
                high=min(25.4,mid+.46)
                mid=min(high,mid);low=min(low,mid)
            if high<2.5 or high>maxheight or mid<1.15 or (high>mid*2.45 and domestic):
                if not tag:
                    if 1<=levels<=7:t.h=min(253,round(levels*27+.5))
                    continue
                mid=high*.82
            if not fine[j] and not tag:
                # Broad DSM samples can straddle the entire cottage and
                # its garden. Trust their storey cue only with support.
                if domestic:
                    if mid<2.65 or mid<high*.57:continue
                    high=limit(.62*high+.38*mid+1.08,3.45,13.5)
                else:
                    # The broad centre of a hall commonly contains dozens
                    # of reliable 5 m cells. Preserve a measured deck or
                    # parapet when no metre survey reaches this district.
                    if t.use not in (1,3,8) or min(t.l,t.w)<10.5 or t.l*t.w<385 or mid<2.55:continue
                    if low<mid*.53 or high>mid*1.43 or levels or rise:continue
                    high=limit(.58*high+.42*mid+.33,2.7,25.4)
                    stats['coarse_hall']+=1
            reason='metre'if fine[j]else 'tag'if tag else 'coarse'
            if rise and rise<high*6:cap=.1*rise
            elif shape==1:cap=0.
            elif t.use==3 and deck[j] and t.w>=11. and t.l>=19 and not shape and k in (0,1,8,15,16,17):
                cap=0.;stats['flat_hall']+=1
            elif t.use==5 and fine[j] and (d>.34 or high-mid>.56 and high-low>1.21 or
                          high>3.51 and high-low>.86 and d>.17):
                # Short measured garage roofs have only a few samples
                # from eave to ridge. Use the low and central strips too.
                cap=limit(max(d*1.34,(high-low)*.95,(high-mid)*1.4),.62,min(1.88,.45*t.w))
                stats['small_pitch']+=1
            elif fine[j] and (d>.42 or (domestic and high-mid>.63)):
                cap=limit(.52*d*1.57+.48*(high-mid)*1.9,.85,min(.51*high,.51*t.w,4.6))
            elif not domestic and not fine[j] and not tag and shape!=2 and high-low<1.73:cap=0.
            elif not domestic and ((fine[j]and (high-low<.87 or high-mid<.28))or t.use in (2,5)):cap=0.
            elif domestic and fine[j] and d<.18 and high-low<.7:cap=0.
            else:cap=min(high*.38,t.w*(.28 if domestic else .125),4.3)
            if t.use==5:cap=min(1.88 if fine[j]and t.w>=3.36 else 1.34,cap)
            if k==4 and high>6.3 and not tag:high=6.3
            if 1<=levels<=7 and not fine[j] and not mapped:high=2.74*levels+cap
            plate=limit(high-cap,1.96,25.4)
            if domestic and plate<2.58:plate=2.58
            if t.flags&ANNEX:plate=min(4.45,plate)
            t.h=int(round(plate*10));t.rise=int(round(max(0.,cap)*10));t.flags|=MEASURED
            stats[reason]+=1
def assemble(x,y,fine=True,region=None):
    started=time.monotonic()
    surface=Surface(x,y,fine)
    stats=collections.Counter()
    g,m,stats['os']=fused(x,y,surface,stats)
    if region:
        sel=sh.intersects(g,sh.box(*region))
        g=g[sel];m=m[sel]
    stats['osm']=int((m[:,0]!=0).sum())
    if not len(g):return [],stats
    a=sh.area(g);centres,l,w,r=axes(g)
    points=match_points(g,x,y);joint=shared(g,m,centres,a)
    stats['occupied_shapes']=len(points)
    from .purpose import classify
    purpose=classify(x,y,m,centres,l,w,r,a,points,joint,surface,stats,g)
    density=cKDTree(centres).query_ball_point(centres,85,return_length=True)
    bays=[]
    for i,(poly,xy,length,width,angle,area,meta)in enumerate(zip(g,centres,l,w,r,a,m.tolist())):
        for t in fit(poly,xy,(length,width,angle),area,meta,points.get(i,[]),joint.get(i,[]),density[i]>=16,surface,stats,purpose.get(i,0)):
            if x-100<=t.x<x+12100 and y-100<=t.y<y+12100 and t.l<=209 and t.w<=98 and t.l>=1.7 and t.w>=1.7:
                if not (502000<=t.x<526000 and 108000<=t.y<117000):bays.append(t)
    from .passages import resolve
    bays=resolve(separate(register(bays,surface,stats),stats),surface,stats)
    bays=[t for t in bays if x<=t.x<x+12000 and y<=t.y<y+12000]
    from . import ridgelines
    ridgelines.orient(bays,surface,stats)
    profiles(bays,surface,stats)
    from . import portal
    portal.span(bays,surface,stats)
    ridgelines.transverse(bays,surface,stats)
    ridgelines.common(bays,surface,stats)
    bays=[t for t in bays if t.use>=0]
    stats['attached']=sum(bool(t.flags&ATTACHED)for t in bays)
    stats['storeys']=sum(1<=t.meta[1]<=7 and not t.flags&ANNEX for t in bays)
    stats['residential']=sum(t.use in (0,7)for t in bays)
    stats['overlong']=sum(t.use in (0,7) and t.l>24 for t in bays)
    stats['total']=len(bays);stats['seconds']=round(time.monotonic()-started,2)
    return bays,stats
def binary(x,y,bays):
    pages=[bytearray()for _ in range(400)]
    for t in bays:
        i=int((t.x-x)//600);j=int((t.y-y)//600)
        assert 0<=i<20 and 0<=j<20
        q=min(59999,round(((t.x-x)%600)*100));p=min(59999,round(((t.y-y)%600)*100))
        k,levels,top,rise,shape,material,cover=t.meta
        # The lower three bits are the roof form. Retain an explicit
        # storey count even where a height survey also measures the ridge.
        floors=levels if 1<=levels<=7 and not t.flags&ANNEX else 0
        pages[j*20+i]+=record.pack(q,p,round(normal(t.angle)*1e4),round(t.l*100),round(t.w*100),t.use,t.flags,t.h,t.rise,
                      material,cover,shape|(floors<<3)|(t.runs<<6),t.family,k)
    if max(map(len,pages))>20000*record.size:raise ValueError('too many dwellings on one page')
    return header.pack(b'OSHOME01',x,y,*[len(p)for p in pages])+b''.join(pages)
def one(x,y,dst=DEST,fine=True,debug=False):
    bays,stats=assemble(x,y,fine)
    body=binary(x,y,bays)
    write(dst/(name(x,y)+'.roof'),body)
    stats.update(x=x,y=y,bytes=len(body),fine=fine)
    audit=cache/'stats'/dst.parent.name;audit.mkdir(exist_ok=True,parents=True)
    write(audit/(name(x,y)+'.json'),json.dumps(stats,default=int).encode())
    print(time.strftime('%T'),x,y,dict(stats),flush=True)
    if debug:
        from .test_fit import show
        near=[sh.Polygon(b.corners())for b in bays if 395860<=b.x<=396330 and 81734<=b.y<=82180]
        show(homes=near,stem='village-fit')
    return stats
def index(dst):
    data=[]
    for f in sorted(dst.glob('*.roof')):
        x,y=map(int,f.stem.split('_'))
        with f.open('rb')as fp:tag,a,b,*lengths=header.unpack(fp.read(header.size))
        assert f.stat().st_size==header.size+sum(lengths) and tag==b'OSHOME01' and (x,y)==(a,b)
        assert (x,y)in areas|legacy and all(k%20==0 for k in lengths)
        data.append((x,y,sum(lengths)//20))
    n=sum(r[2]for r in data)
    write(dst/'Index.bin',struct.pack('<8sII',b'OSROOF01',len(data),n)+b''.join(struct.pack('<ii',x,y)for x,y,_ in data))
    print('Blocks',len(data),'homes and other roof masses',n)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--trial',action='store_true');p.add_argument('--coarse',action='store_true')
    p.add_argument('names',nargs='*')
    args=p.parse_args()
    dst=ROOT/'stage/Houses'if args.trial else DEST
    dst.mkdir(exist_ok=True,parents=True)
    for key in args.names:
        xy=tuple(map(int,key.split('_')))
        one(*xy,dst,not args.coarse,args.trial and key=='388000_79800')
    index(dst)
