"""Direction and number of visible roof pitches on wide working buildings.

A despatch shed or a converted farm can have one long span, two ridges
with a valley between them, or a whole series of joined bays. Test the
measured transverse section rather than imposing a corrugation at a
fixed interval. Store up to three measured ridges in the two spare bits
of the roof form. Zero is the old automatic behaviour.
"""
import numpy as np
from .masses import limit,MEASURED

V=np.linspace(-.4375,.4375,39)
U=np.linspace(-.394,.394,9)
RUNS=np.arange(1,4)
T=1.-np.abs(((V[:,None]+.5)*RUNS)%1.-.5)*2.
MEAN=T.mean(0)
X=T-MEAN
POWER=(X*X).sum(axis=0)

def model(sections):
    """Fit a constant sill plus a symmetric triangle on each lane.
    Return the dominant mode and its support, amplitude and eave."""
    y=sections.astype(float)*.2-.2
    a=y.mean(1)
    centred=y-a[:,None]
    cov=centred@X
    slope=np.maximum(0.,cov/POWER)
    goodness=cov*slope/np.maximum(.01,np.sum(centred**2,axis=1)[:,None])
    i=np.argmax(goodness,axis=1)
    picks=np.arange(len(i)),i
    amp=slope[picks]
    return i+1,goodness[picks],amp,a-MEAN[i]*amp

def span(bays,surface,stats):
    if surface.grid is None:return
    selected=[p for p in bays if p.flags&MEASURED and (p.use in (1,2,8)or p.meta[0]==15)
              and p.meta[4]in (0,2)and p.l>=10 and p.w>=7.6 and not p.meta[3]]
    for a in range(0,len(selected),2048):
        group=selected[a:a+2048]
        x,y,r,l,w=np.array([(p.x,p.y,p.angle,p.l,p.w)for p in group]).T
        u=l[:,None,None]*U[None,None,:]
        v=w[:,None,None]*V[None,:,None]
        c=np.cos(r)[:,None,None];s=np.sin(r)[:,None,None]
        i=((x-surface.x)[:,None,None]+u*c-v*s).astype('i4').clip(0,surface.side-1)
        j=((y-surface.y)[:,None,None]+u*s+v*c).astype('i4').clip(0,surface.side-1)
        measured=surface.grid[j,i]
        strips=np.sort(measured,axis=2)[:,:,len(U)//2]
        full=((measured>0).mean((1,2))>.942)&(strips.min(1)>9)
        n,q,rise,plate=model(strips)
        for k in np.flatnonzero(full):
            p=group[k]
            if np.ptp(strips[k])<=3 and p.meta[4]!=2:
                # A measured level deck must not grow secondary ridges.
                p.runs=1
                p.h=p.meta[2]*2 if 10<=p.meta[2]<=127 else int(np.clip(2*(np.median(strips[k])-1),20,254))
                p.rise=0
                stats['deck']+=1
                continue
            # A steep edge may turn the apparent centre of a pitched
            # shed into a valley. A broad high crest across the centre
            # with no interior dip is still one roof.
            if not (q[k]>=.731 and .62<rise[k]<=min(5.8,w[k]/n[k]*.44) and plate[k]>=1.87):
                v=strips[k].astype(float)
                convex=np.minimum(np.maximum.accumulate(v),np.maximum.accumulate(v[::-1])[::-1])-v
                if convex.max()<=2 and v[9:30].max()>=np.median(v)+2 and p.rise>6:
                    p.runs=1
                    stats['spans_single_offset']+=1
                continue
            if w[k]/n[k]<5.36 or plate[k]>25.:continue
            high=int(round((plate[k]+rise[k])*10))
            top=2*p.meta[2] if 13<=p.meta[2]<=127 else high
            if abs(top-high)>16 or abs(p.h+p.rise-high)>23:continue
            p.runs=int(n[k]);p.rise=int(round(10*rise[k]));p.h=int(limit(top-p.rise,19,254))
            stats['spans_'+str(int(n[k]))]+=1

