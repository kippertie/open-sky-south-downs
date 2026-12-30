"""Index the exact three flight route archives for spatial sampling, occupancy
summaries and retiming. This reads the installed format including the pilot area.
"""
import numpy as np
from pathlib import Path
import struct,os,json,sys
base=Path(__file__).resolve().parents[2]
C=Path(os.getenv('C',base.parent/'check'))/'roads'
C.mkdir(exist_ok=True,parents=True)
record=np.dtype([('first','u4'),('n','u4'),('key','u4'),('kind','u2'),('one','u2'),('speed','f4'),('bounds','f4',(4,))])
node=np.dtype([('x','f4'),('y','f4'),('s','f4'),('t','f4')])
class Routes:
 def __init__(self,path,name):
    self.path=Path(path)
    self.name=name
    sig=self.path.open('rb').read(8)
    if sig in (b'OSGBMV01',b'OSXCMV01'):
      with self.path.open('rb') as f:
        magic,w,s,nx,ny,refs,n,npnt=struct.unpack('<8sii5I',f.read(36))
      start=36+4*(nx*ny+1+refs)
      assert start+36*n+16*npnt==self.path.stat().st_size
      self.r=np.memmap(path,dtype=record,mode='r',offset=start,shape=n)
      self.p=np.memmap(path,dtype=node,mode='r',offset=start+36*n,shape=npnt)
    elif sig in (b'SDMOVE01',b'SDMOVE02'):
      with self.path.open('rb') as f:
        f.read(8);n=struct.unpack('<I',f.read(4))[0]
        self.r=np.zeros(n,record)
        pts=[]
        first=0
        for i in range(n):
            kind,one,m,seed,length=struct.unpack('<BBHIf',f.read(12))
            step=10 if one&2 else 8
            q=np.ndarray((m,2),dtype='<f4',buffer=f.read(m*step),strides=(step,4)).copy()
            self.r[i]=(first,m,seed,kind,one&1,0.,[*q.min(axis=0),*q.max(axis=0)])
            pts.append(q)
            first+=m
        assert not f.read(1)
      q=np.concatenate(pts)
      self.p=np.zeros(len(q),node)
      self.p['x'],self.p['y']=q.T
      d=np.r_[0.,np.hypot(*np.diff(q,axis=0).T)].cumsum(dtype='f8')
      self.p['s']=d-np.repeat(d[self.r['first']],self.r['n'].astype('i8'))
    else:raise ValueError(sig)
    self.index=self.r['first']+self.r['n']-1
    self.length=self.p['s'][self.index]
    assert (self.length>39.9).all()
    print(self.name,len(self.r),len(self.p),round(self.length.sum(dtype='f8')*.001,1),'km',flush=True)
 def samples(self):
    # Four quintiles on short sections, centre on the very shortest. Long
    # roads see each change of identity or speed limit to roughly 180 m.
    r,p=self.r,self.p
    k=r['kind']
    n=np.ceil(self.length/np.where((k<=4)|(k==16),171.,320.)).astype('i8')
    n=np.maximum(n,np.where(self.length>250.,3,1))
    n+=1-n%2
    a=np.repeat(np.arange(len(r),dtype='i4'),n)
    i=np.arange(len(a))-np.repeat(n.cumsum()-n,n)
    u=(i+.5)*self.length[a]/n[a]
    # The route number separates per-route arc lengths at this precision.
    seek=p['s'].astype('f8')
    seek+=np.repeat(np.arange(len(r),dtype='f8')*1.e6,r['n'].astype('i8'))
    j=np.searchsorted(seek,a*1.e6+u)
    b,c=p[j-1],p[j]
    assert (j>r['first'][a]).all() and (j<=self.index[a]).all()
    f=(u-b['s'])/(c['s']-b['s'])
    xy=np.stack([b['x']+(c['x']-b['x'])*f+502000,b['y']+(c['y']-b['y'])*f+108000],axis=1)
    dx,dy=c['x']-b['x'],c['y']-b['y']
    z=np.hypot(dx,dy)
    return xy,a,n,u,dx/z,dy/z
 def density(self):
    r,p=self.r,self.p
    # These are route kilometres, not a daily traffic prediction. Split
    # each short segment at its midpoint into 12 km inspection squares.
    tot=np.zeros((85*54,4))
    for start in range(0,len(r),50000):
        rr=r[start:start+50000]
        j=rr['first'][0]
        q=p[j:rr['first'][-1]+rr['n'][-1]]
        ds=np.diff(q['s']);valid=ds>0
        x=(q['x'][1:]+q['x'][:-1])*.5
        y=(q['y'][1:]+q['y'][:-1])*.5
        cell=((x+438000)//12000+54*((y+112200)//12000)).astype('i4')
        k=np.repeat(rr['kind'],rr['n'].astype('i8'))[:-1]
        typ=np.select([k<=8,k==16,k==11],[0,1,3],2)
        assert cell[valid].min()>=0 and cell[valid].max()<len(tot)
        tot+=np.bincount((cell*4+typ)[valid],ds[valid],len(tot)*4).reshape(len(tot),4)
    assert abs(tot.sum()-self.length.sum(dtype='f8'))<2
    return tot
def surveys(root,outer):
    return [Routes(Path(root)/a,b)for a,b in [('Journeys.bin','Pilot'),('XC/Journeys.bin','XC')]]+[Routes(outer,'Atlas')]
def main(root,outer):
    base=surveys(root,outer)
    grid=np.array([r.density()for r in base])
    np.save(C/'network.npy',grid)
    print(np.round(grid.sum(axis=1)/1000))
    stats={x.name:dict(lines=len(x.r),km=round(x.length.sum(dtype='f8')*.001,2),bytes=x.path.stat().st_size,
        kind={str(k):dict(lines=int((x.r['kind']==k).sum()),km=round(x.length[x.r['kind']==k].sum(dtype='f8')*.001,2))for k in range(1,17)})for x in base}
    (C/'routes.json').write_text(json.dumps(stats))
if __name__=='__main__':main(sys.argv[1],sys.argv[2])
