"""Check both halves of every door-to-kerb strip crossing a map page."""
import struct,numpy as np
from pathlib import Path
from .terrain import SRC

def validate(path):
    ncols=1080;nrows=1700
    fmt=np.dtype([('page','<u4'),('seed','<u4'),('x','<f4'),('y','<f4'),('u','<f4'),
                  ('v','<f4'),('half','<f4'),('length','<f4'),('skew','<f4')])
    with path.open('rb')as f:
        tag,n,pairs=struct.unpack('<8sII',f.read(16))
        assert tag==b'OSWALK01'and n==pairs*2 and 0<n<=3600000
        a=np.fromfile(f,dtype=fmt)
        assert len(a)==n and f.tell()==path.stat().st_size==16+36*n
    ids=a['page'].astype('i4')
    assert np.all(np.diff(ids)>=0)and ids.max()<ncols*nrows
    i=ids%ncols;j=ids//ncols
    x=600*i+a['x'];y=600*j+a['y']
    f1=abs(a['u']**2+a['v']**2-1.)
    def inside(k,l,h):return np.all((a[k]>=l)&(a[k]<=h))
    assert np.all(f1<.001)and inside('half',.31,.75)and inside('length',1.,21.)
    assert np.all(np.abs(a['skew'])<1.36)and inside('x',-24,624)and inside('y',-24,624)
    order=np.lexsort((y,x,a['u'],a['v'],a['length'],a['seed']))
    one=order[0::2];two=order[1::2]
    for key in ('seed','u','v','half','length','skew'):
        assert np.array_equal(a[key][one],a[key][two]),key
    assert np.all(abs(i[one]-i[two])+abs(j[one]-j[two])==1)
    e=np.hypot(x[one]-x[two],y[one]-y[two])
    assert e.max()<.001,float(e.max())
    print('Verified',pairs,'paths across',len(np.unique(ids)),'pages. Max disagreement',
          round(float(e.max())*1000.,4),'mm')
    return pairs

if __name__=='__main__':validate(SRC.parent/'pack/Houses/Access.bin')
