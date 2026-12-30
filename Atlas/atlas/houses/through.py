"""Independent recheck for narrow channels through groups of roofs.

The broad screen in rowscan does not distinguish courtyard, porch, low
link and a genuine open alley. Sample an extended cross-section, including
the two outer eaves, against the local paired metre observations. Return
small review records. These are never included in the distributed scenery.
"""
from .rowscan import *
from .relief import survey,encoded,SRC,scots,rio
from contextlib import ExitStack
from math import sin,cos,ceil
import cv2

class Samples(ExitStack):
    def __init__(self):
        super().__init__()
        def op(path):return self.enter_context(rio.open(SRC/path))
        self.sources=[op('ceh/dtm.tif'),op('ceh/dsm.tif'),
                [op('wales/wales_'+s+'.tif')for s in ('dtm','dsm')],scots()]
    def chip(self,x,y):
        ox,oy=int(x)-40,int(y)-40
        _,t=survey(ox,oy,80,*self.sources)
        return np.array([ox,oy]),encoded(t)
def runs(a):
    mark=np.diff(np.r_[False,a,False].astype('i1'))
    return list(zip(np.flatnonzero(mark==1),np.flatnonzero(mark==-1)))

def assess(q,chip):
    loc,h=chip
    angle=q['angle'];c,s=cos(angle),sin(angle)
    u=np.linspace(-5.5,5.5,111)[:,None]
    v=np.linspace(-.66,.66,39)*min(18.,q['w'])
    x=np.floor(q['x']-loc[0]+c*u-s*v).astype('i4')
    y=np.floor(q['y']-loc[1]+s*u+c*v).astype('i4')
    z=h[y,x]
    upper=(z>=17).mean(1)
    peak=((z>0)&(z<=10)).mean(1)
    # One metre of continuous low readings can be an interpolation
    # artefact from the laser raster. A bridge through the ends of the strip
    # or either end of a U-shaped building should disqualify an opening.
    a=(peak>=.84)&(upper<=.09)
    middle=(z[:,6:-6]>0)&(z[:,6:-6]<=10)
    a&=middle.mean(1)>.929
    candidates=[(b-a,a,b) for a,b in runs(a)if b>=46 and a<=64]
    if not candidates:return {}
    length,left,right=map(int,max(candidates))
    gap=round((length-1)*.1,2)
    start,end=u[left,0],u[right-1,0]
    through=z[left:right]
    if min(left,len(z)-right)<8:return {}
    flanks=[z[max(0,left-29):max(0,left-4),8:-8],z[right+4:right+29,8:-8]]
    roof=min((m>=17).mean()for m in flanks)
    floor=((through>0)&(through<=10)).mean()
    above=(through>=16).mean()
    first=np.unique(y[left:right,:]*80+x[left:right,:])
    nlow=np.count_nonzero((h.flat[first]>=1)&(h.flat[first]<10))
    sturdy=(int(q['flags'][0])&int(q['flags'][1])&32)>0 or any(k in (6,7)for k in q['kinds'])
    # Mapped party walls are a second line of evidence. Never override
    # a terrace or semi merely on a sampled dip in the ridge tiles.
    threshold=2.21 if sturdy else 1.31
    passed=gap>=threshold and roof>=.76 and floor>=.943 and above<=.024 and nlow>=10 and q['w']>=4.36
    return dict(gap=gap,a=round(float(start),2),b=round(float(end),2),roof=round(float(roof),3),
                clear=round(float(floor),3),raised=round(float(above),3),cells=int(nlow),stated=bool(sturdy),measured=bool(passed))
def run(tag):
    seq=json.loads((ROOT/'logs'/(tag+'.json')).read_bytes())['examples']
    work={};out=ROOT/'cache/study'/tag
    out.mkdir(exist_ok=True)
    with Samples()as data:
        for i,q in enumerate(seq):
            if not q['touching']:continue
            p=out/(str(i)+'.npz')
            if not p.is_file():
                loc,z=data.chip(q['x'],q['y'])
                np.savez_compressed(p,loc=loc,h=z)
            with np.load(p) as f:chip=f['loc'],f['h']
            work[i]=assess(q,chip)
    yes=[k for k,v in work.items() if v.get('measured')]
    print(len(work),'contacts screened',len(yes),'high clearance',Counter(seq[k]['d']for k in yes))
    for k in yes[:12]:print(k,seq[k]['d'],work[k])
    write(ROOT/'logs'/(tag+'-through.json'),json.dumps(work,separators=(',',':')).encode())
if __name__=='__main__':
    import sys
    run(sys.argv[1])
