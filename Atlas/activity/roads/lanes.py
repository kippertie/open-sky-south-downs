"""Bake sparse, per-direction intervals for shared tapers and junctions.
All geometry comes from the displayed roads. Positions remain measured in
the original arc coordinates, so no area boundary or survey clock is moved.
"""
import sys,struct,zlib,json
from collections import defaultdict,Counter
from pathlib import Path
import numpy as np
import shapely as sh
from scipy.ndimage import gaussian_filter1d
from routes import surveys
from bake import gate,spec
ALL=255
CLOSE=0
SHIFT=1
TURN=2
class Survey:
    def __init__(self,r,move,o,part):
        self.road=r
        self.part=part
        self.d=np.memmap(move,dtype=spec,mode='r',offset=o,shape=len(r.r))
        o+=len(self.d)*32
        n=int(self.d['count'].sum())
        self.g=np.memmap(move,dtype=gate,mode='r',offset=o,shape=n)
        self.end=o+n*16+4*len(r.p)
        self.rows=[];self.st=Counter();self.details=[]
    def at(self,i,s):
        d=self.d[i]
        k=np.clip(np.int64(s*int(d['count'])/float(d['metres'])),0,int(d['count'])-1)
        return self.g[d['first']+k]
    def nodes(self,i):
        r=self.road.r[i]
        return self.road.p[r['first']:r['first']+r['n']]
    def sample(self,i,s):
        p=self.nodes(i)
        return np.stack([np.interp(s,p['s'],p[k]) for k in ('x','y')],axis=-1)
    def tangent(self,i,s,h=3.5):
        delta=self.sample(i,s+h)-self.sample(i,s-h)
        return delta/np.maximum(.001,np.linalg.norm(delta,axis=-1,keepdims=True))
    def offset(self,i,s,lane):
        d=self.d[i]
        t=np.clip(s*int(d['count'])/float(d['metres'])-.5,0,int(d['count'])-1)
        ix=np.int64(t)
        u=t-ix;u=u*u*(3.-2*u)
        def centre(g):
            pn=g['interval']*.001
            pitch=np.where(pn<2.55,max(float(d['spacing']),2.83),pn)
            return ((g['lanes']-1)*.5-lane)*pitch
        return (1-u)*centre(self.g[d['first']+ix])+u*centre(self.g[d['first']+np.minimum(ix+1,int(d['count'])-1)])
    def add(self,i,kind,lane,a,b,left,right,amt=1.):
        if not 0<=a<=b<=self.d[i]['metres']+.2:raise ValueError((i,kind,a,b))
        self.rows.append((self.part,int(i),int(kind),int(lane),0,float(a),float(b),float(left),float(right),float(amt)))
    def smooth(self,i,t,bias,lane=ALL):
        # A few linear knots suffice after low-pass filtering. A zero
        # boundary knot prevents a steering jump at either end.
        keep=np.abs(bias)>.015
        if not keep.any():return
        for k in np.flatnonzero(keep):
            self.add(i,SHIFT,lane,t[k],t[k],t[k]-t[k-1] if k else 0.,
                     t[k+1]-t[k] if k+1<len(t) else 0.,bias[k])
    def returns(self):
        # At the nose of a median, both one-way ways can end at one
        # vertex. Do not drive a U-turn or let two outside lanes intersect.
        # Independently identify a common three-stroke retrace on undivided
        # roads, where three merged ways cover virtually the same asphalt.
        r=self.road
        xy=np.stack([r.p['x'],r.p['y']],axis=1)
        delta=np.diff(xy,axis=0)
        delta/=np.maximum(.01,np.linalg.norm(delta,axis=1,keepdims=True))
        u=(delta[1:]*delta[:-1]).sum(1)
        u[r.r['first'][1:]-1]=1.
        u[r.r['first'][1:]-2]=1.
        turns=np.flatnonzero(u<-.81)+1
        owner=np.searchsorted(r.r['first'],turns,side='right')-1
        valid=(r.r['kind'][owner]<=8)&(self.d['peak'][owner]>0)
        prev=-1
        for c,i in zip(turns[valid],owner[valid]):
            L=float(r.length[i]);s=float(r.p['s'][c])
            if not r.r['one'][i]:
                if prev==i and 8.<s-old<510. and min(L-s,old)>.92*(s-old):
                    t=np.linspace(0.,s-old,17)
                    q=self.sample(i,s-t)
                    p=self.sample(i,old+t-(s-old))
                    w=self.sample(i,s+t)
                    if max(np.linalg.norm(q-p,axis=1).max(),np.linalg.norm(q-w,axis=1).max())<2.1:
                        self.add(i,CLOSE,ALL,old-(s-old)*.98,s,13.,14.)
                        self.st['retrace']+=1
                old=s;prev=i
                continue
            if min(s,L-s)<10.:continue
            n=int(self.d['lanes'][i])
            length=min(240.,s,L-s)
            t=np.linspace(0.,length,max(3,int(np.ceil(length/6))+1))
            a=self.sample(i,s-t);b=self.sample(i,s+t)
            f=self.tangent(i,s-np.maximum(5.,t));g=self.tangent(i,s+np.maximum(5.,t))
            if (f[0]@g[0])>-.7:continue
            # Separation between the returning carriageways, signed
            # positive for an intervening median to the driver's right.
            sep=(b[:,0]-a[:,0])*f[:,1]-(b[:,1]-a[:,1])*f[:,0]
            idx=min(len(t)-1,4)
            sign=1. if sep[idx]>=0 else -1.
            edge=n-1 if sign>0 else 0
            offset=self.offset(i,s-t,edge)+self.offset(i,s+t,edge)
            width=3.08-sign*offset
            bias=sign*np.clip((width-sep*sign)*.5,0.,2.34)
            bias[(f*g).sum(1)>-.72]=0.
            bias*=np.clip((length-t)/22.,0.,1.)
            if not np.any(np.abs(bias[1:])>.06):continue
            bias=gaussian_filter1d(bias,1.31,mode='nearest')
            self.smooth(i,np.r_[s-t[::-1],s+t[1:]],np.r_[bias[::-1],bias[1:]])
            self.st['median']+=1

    def branches(self):
        r=self.road
        # Only a directed approach can join a second directed stream.
        take=np.flatnonzero((r.r['kind']<=4)&(r.r['one']!=0)&(self.d['peak']>0))
        if not len(take):return
        count=r.r['n'][take].astype('i8')
        off=np.r_[0,count.cumsum()]
        ix=np.arange(off[-1])+np.repeat(r.r['first'][take]-off[:-1],count)
        p=r.p[ix]
        lines=sh.from_ragged_array(sh.GeometryType.LINESTRING,np.column_stack((p['x'],p['y'])),(off,))
        tree=sh.STRtree(lines)
        for end in (0,1):
            tips=sh.get_point(lines,-end)
            a,b=tree.query(tips,predicate='dwithin',distance=10.)
            k=a!=b;a=a[k];b=b[k]
            # Arc length on a corrected southern road is still measured
            # on its original centreline.
            u=sh.line_locate_point(lines[b],tips[a])
            lb=sh.length(lines[b])
            good=(u>12)&(lb-u>12)
            a=a[good];b=b[good];u=u[good]
            x=sh.get_coordinates(sh.line_interpolate_point(lines[a],-7. if end else 7.))
            xy=sh.get_coordinates(tips[a])
            f=x-xy;f*=(-1 if end else 1)/np.maximum(.01,np.linalg.norm(f,axis=1,keepdims=True))
            g=sh.get_coordinates(sh.line_interpolate_point(lines[b],u+7.))-sh.get_coordinates(sh.line_interpolate_point(lines[b],u-7.))
            g/=np.maximum(.01,np.linalg.norm(g,axis=1,keepdims=True))
            cosine=(f*g).sum(1)
            distance=sh.distance(lines[b],tips[a])
            valid=(cosine>.908)&((r.r['kind'][take[b]]<=r.r['kind'][take[a]])|(self.d['flags'][take[a]]&16>0))
            best={}
            for j in np.flatnonzero(valid):
                i,h=take[a[j]],take[b[j]]
                score=distance[j]+(1.-cosine[j])*17.
                if i not in best or score<best[i][0]:best[i]=(score,h,b[j],distance[j])
            for i,(score,h,j,d) in best.items():
                self.join(i,h,end,lines[j],d)


    def join(self,i,h,end,line,d):
        r=self.road
        L,H=map(float,r.length[[i,h]])
        # Look back along the actual approach. A crossing bridge or a
        # parallel service road does not confer shared lane ownership.
        depth=min(.86*L,535.)
        t=np.linspace(0.,depth,1+int(np.ceil(depth/5.5)))
        a=L-t if end else t
        p=self.sample(i,a)
        u=sh.line_locate_point(line,sh.points(p))
        u=u*(H/line.length)
        f=self.tangent(h,u)
        g=self.tangent(i,a)
        gap=p-self.sample(h,u)
        across=f[:,0]*gap[:,1]-f[:,1]*gap[:,0]
        dot=(f*g).sum(1)
        ahead=np.linalg.norm(gap,axis=1)
        k=np.argmax((dot<.80)|(ahead>25)|(u<4.)|(u>H-4.))
        if k>0:
            t,a,u,across,ahead,dot=[q[:k] for q in (t,a,u,across,ahead,dot)]
        if len(t)<3:return
        first=min(len(t)-1,15)
        side=1 if np.median(across[max(0,first-4):first+1])>0 else -1
        primary=self.d[h]
        ramp=self.d[i]
        tag=self.at(i,a[0])
        link=bool(tag['flags']&32)
        # Confirm an actual convergence, or two surveys that duplicate
        # the same stretch of tarmac. Bound the extent by host endpoints.
        if d>1.72 and not (d<5.7 and link and d+2.<ahead[-1]):return
        if (tag['flags']&16) or (self.at(h,u[0])['flags']&16):return
        if d>.52 and not link and np.min(ahead)>1.45:return
        if r.r['kind'][i]==r.r['kind'][h] and primary['metres']<r.r['speed'][i]*2:return
        if bool(primary['flags']&16) and not link:return
        n=int(ramp['lanes']);m=int(primary['lanes'])
        host=0 if side>0 else m-1
        edge=self.offset(h,u,host)*side
        if np.max(ahead)<2.4 and np.mean(dot)>.978:
            if L>H:return
            # A clipped duplicate can continue a little way past the host.
            cut=min(L,t[-1]+6.)
            self.add(i,CLOSE,ALL,L-cut if end else 0.,L if end else cut,16.,16.)
            self.st['duplicate']+=1
            return
        if d>.7 and not link and r.r['kind'][h]==r.r['kind'][i]:return
        if primary['metres']<105 and not link:return
        for lane in range(n):
            # Closest approach of the two actual running lanes. Extra
            # ramp lanes give way sooner. This prevents a pair of straight
            # traffic streams on top of one another at a mapped merge.
            space=side*(across+self.offset(i,a,lane))-edge
            required=2.65
            clear=np.flatnonzero((space>=required)&(dot>=.86))
            if not len(clear) and (t[-1]<25. or ahead[-1]<1.):continue
            k=int(clear[0]) if len(clear) else len(t)-1
            if k==0:continue
            # If no adjacent lane exists, leave the end of the through
            # ready for the host rather than driving into a facing bend.
            cut=min(t[k]+1.,L*.90)
            if cut<7.:continue
            if cut>260 and d>1.2:continue
            self.add(i,CLOSE,lane,L-cut if end else 0.,L if end else cut,25.,25.)
            self.st['join']+=1
            self.details.append([int(r.r['key'][i]),int(r.r['key'][h]),end,lane,host,round(cut,2),
                             round(L,2),round(u[k],2),round(u[0],2),round(d,2),side,link])
def build(root,out):
    r=surveys(root,out/'Routes.bin')
    original=out/'Movements.bin'
    with original.open('rb') as src:
        head=struct.unpack('<8s10I',src.read(48))
    o=48+24*4*28
    rows=[];detail=[]
    for part,world in enumerate(r):
        if part==0:
            # The alignment sidecar only changes xy. Arc length remains
            # referenced to the original surveyed points.
            for i,x,y in struct.iter_unpack('<Ihh',(out/'Approaches.bin').read_bytes()[24:]):
                world.p['x'][i]+=x*.01;world.p['y'][i]+=y*.01
        survey=Survey(world,original,o,part);o=survey.end
        survey.returns()
        survey.branches()
        rows+=survey.rows
        detail+=survey.details
        print(world.name,len(survey.rows),dict(survey.st),flush=True)
    assert o==original.stat().st_size
    data=b''.join(struct.pack('<IIBBHfffff',*item) for item in sorted(rows))
    buf=struct.pack('<8sIIII',b'OSLANE01',len(rows),head[-1],zlib.crc32((out/'Approaches.bin').read_bytes()),zlib.crc32(data))
    tmp=out/'StreetPlan.tmp'
    tmp.write_bytes(buf+data)
    tmp.replace(out/'StreetPlan.bin')
    (out.parent/'turns.json').write_text(json.dumps(detail))
    q=np.array([e[5]/e[6] for e in detail])
    print('Shared fraction quartiles',np.percentile(q,[10,25,50,75,90,97,99]))
if __name__=='__main__':build(Path(sys.argv[1]),Path(sys.argv[2]))
