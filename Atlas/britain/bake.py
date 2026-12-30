"""Pack south-first OS Terrain 50 + OS OpenMap Local. All cells centred."""
from pathlib import Path
import sys,numpy as np,cv2
src,dst=map(Path,sys.argv[1:])
dst.mkdir(exist_ok=True,parents=True)
dem=np.load(src/'t50.npy',mmap_mode='r')
assert dem.shape==(20000,14000)
with open(dst/'Cover.bin','wb') as f,open(dst/'Ground.bin','wb') as g:
    for n in range(0,1000000,100000):
        coast=np.hstack([np.load(src/'cover'/f'{e}_{n}.npy') for e in range(0,700000,100000)])
        assert coast.shape==(5000,35000) and coast.dtype==np.uint8 and coast.max()<=7
        (coast[:,::2]|(coast[:,1::2]<<4)).tofile(f)
        h=dem[n//50:n//50+2000].copy()
        sea=cv2.resize((coast==0).astype(np.uint8)*255,(14000,2000),interpolation=cv2.INTER_AREA)
        h[sea>=180]=0
        assert np.isfinite(h).all() and h.max()<1350 and h.min()>-500,(n,h.min(),h.max())
        np.rint(h*10).astype('<i2').tofile(g)
        print(n,h.min(),h.max(),flush=True)
