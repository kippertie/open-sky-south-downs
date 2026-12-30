"""Odd-sized native returns should be independent of the reading window."""
import unittest
import numpy as np
from rasterio.io import MemoryFile
from rasterio.transform import from_origin
from .registered_grid import half_grid,clipped

class GridEdge(unittest.TestCase):
    def sample(self,left,top,w,h):
        with MemoryFile() as buf:
            with buf.open(driver='GTiff',width=w,height=h,count=1,dtype='float32',
                          nodata=-9999.,transform=from_origin(left,top,.5,.5))as f:
                data=np.arange(w*h,dtype='f4').reshape(h,w)*.25
                data[1:3,2:5]=-9999
                data[4,4]=2800 # nonphysical high return
                f.write(data,1)
                self.assertTrue(half_grid(f.bounds,f.res))
                x,y=280000,550000
                out=clipped(f,x,y,15)
                # Independent test using the measured centres and without resampling.
                cells={}
                for j,row in enumerate(data):
                    for i,z in enumerate(row):
                        if not -400<z<1500:continue
                        cell=(int(top-y-j*.5-.25),int(left-x+i*.5+.25))
                        cells.setdefault(cell,[]).append(z)
                ref=np.full_like(out,np.nan)
                for k,q in cells.items():
                    if len(q)>=2:ref[k]=np.mean(q)
                np.testing.assert_array_equal(out,ref)
                for u,v in [(0,0),(2,3),(5,2),(7,7)]:
                    np.testing.assert_array_equal(clipped(f,x+u,y+v,8),ref[v:v+8,u:u+8])
    def test_edges(self):
        for l,t,w,h in [(1,12,22,19),(2,12,17,20),(2.5,13.5,17,21),(2.5,11.5,16,18)]:
            with self.subTest(l=l,t=t,w=w,h=h):self.sample(280000+l,550000+t,w,h)
    def test_regular(self):
        self.assertFalse(half_grid((0,0,500,500),(.5,.5)))
        self.assertFalse(half_grid((0,0,500.5,500),(1.,1.)))
if __name__=='__main__':unittest.main()
