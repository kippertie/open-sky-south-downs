"""Offline tests of the EA reader, orientation, overlap and missing-data handling."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import numpy as np
import rasterio
from heights import Heights, E0, N0, STEP, PAD, RES, PX, BANDS, path_for, check_grid, lower
from voids import inspect
from collect import validate,atomic_json


class SurveyWindows(unittest.TestCase):
    def setUp(self):
        self.tmp=TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name)
        self.reader=Heights(self.root)
        for i in (0,1):
            for j in (0,1):
                x,y=E0+i*STEP,N0+j*STEP
                a=np.arange(PX,dtype=np.float32)
                # An exact slope with northing carrying more weight.
                dem=(i*STEP-PAD+a*RES)[None,:]/128+(j*STEP-PAD+a[::-1]*RES)[:,None]/32
                for kind in BANDS:
                    values=dem.copy() if kind=='dtm' else dem+17.
                    if i==j==0:
                        v=PAD//RES + (3 if kind=='dtm' else 4)
                        values[-v-1,v]=-9999.
                    with rasterio.open(path_for(self.root,kind,x,y),'w',driver='GTiff',
                                width=PX,height=PX,count=1,dtype='float32',compress='deflate',
                                predictor=3,nodata=-9999,crs='EPSG:27700',
                                transform=rasterio.Affine(5,0,x-PAD,0,-5,y+STEP+PAD)) as dst:
                        dst.write(values,1)

    def test_windows(self):
        self.assertEqual(lower(E0-1,N0-1),(E0-STEP,N0-STEP))
        for x,y,w,h in [(-75,-75,12150,12150),(5480,5775,1620,510),
                        (5995,6005,30,25),(12000,12000,80,80)]:
            a,b,valid=self.reader.read(E0+x,N0+y,w,h)
            expected=np.arange(x,x+w,5)[None,:]/128+np.arange(y,y+h,5)[:,None]/32
            np.testing.assert_array_equal(a[valid],expected[valid])
            ok=np.isfinite(b)
            np.testing.assert_array_equal(b[ok],expected[ok]+17.)
            self.assertTrue(np.all(np.isnan(a[~valid])))
        a,b,valid=self.reader.read(E0,N0,25,25)
        self.assertFalse(valid[3,3])
        self.assertTrue(np.isfinite(b[3,3]))
        self.assertTrue(valid[4,4])
        self.assertTrue(np.isnan(b[4,4]))
        # Remove a tile and use a neighbour's 80 m overlap where possible.
        path_for(self.root,'dtm',E0+STEP,N0).unlink()
        a,b,valid=self.reader.read(E0+STEP,N0,75,100)
        self.assertTrue(valid.all())
        np.testing.assert_array_equal(b,a+17.)
        with self.assertRaises(FileNotFoundError):
            self.reader.read(E0+STEP,N0,85,100)
        a,b,valid=Heights(self.root,allow_missing=True).read(E0+STEP,N0,85,100)
        self.assertTrue((~valid).all() and np.isfinite(b).all())
        with self.assertRaises(ValueError):
            self.reader.read(E0+STEP,N0,83,100)
        with rasterio.open(path_for(self.root,'dtm',E0,N0)) as src:
            with self.assertRaises(ValueError):
                check_grid(src,E0+5,N0)

    def test_source_square(self):
        # Drop a whole 5 km source intersection in the NE of the 6 km
        # query. Both neighbours retain the missing strip.
        f=path_for(self.root,'dtm',E0,N0)
        with rasterio.open(f,'r+') as src:
            a=src.read(1)
            x=E0-PAD+np.arange(PX)*RES
            y=N0-PAD+np.arange(PX-1,-1,-1)*RES
            a[(x[None,:]>=465000)&(y[:,None]>=95000)]=src.nodata
            src.write(a,1)
        cells={(E0+STEP*i,N0+STEP*j) for i in (0,1) for j in (0,1)}
        records={}
        for x,y in cells:
            path=path_for(self.root,'dtm',x,y)
            records[x,y]=validate(path,'dtm',x,y)
            atomic_json(path.with_suffix('.json'),records[x,y])
        class Hills:
            def sample(self,x,y):return 100*np.ones_like(x)
        r=inspect(self.root,E0,N0,'dtm',Hills(),cells,{'dtm':records[E0,N0]})
        self.assertGreater(r['neighbour_has'],0)
        self.assertEqual(r['disagreement'],0)
        self.assertIn('complete inland source-square omission in one band',r['reason'])
        self.assertEqual(r['complete_missing_intersections'][0][:2],[465000,95000])

    def test_supplement(self):
        out=self.root/'wales'
        out.mkdir()
        for band,z in zip(BANDS,(120.,136.)):
            with rasterio.open(path_for(self.root,band,E0,N0)) as src:
                profile=src.profile
            with rasterio.open(path_for(out,band,E0,N0),'w',**profile) as f:
                f.write(np.full((PX,PX),z,np.float32),1)
        (out/f'{E0}-{N0}.json').write_text('{}')
        a,b,ok=Heights(self.root,supplements=False).read(E0,N0,25,25)
        c,d,valid=self.reader.read(E0,N0,25,25)
        self.assertTrue(valid.all() and np.isfinite(d).all())
        np.testing.assert_array_equal(a[ok],c[ok])
        paired=ok&np.isfinite(b)
        np.testing.assert_array_equal(b[paired],d[paired])
        self.assertEqual((c[3,3],d[3,3]),(120.,136.))
        self.assertEqual(d[4,4],a[4,4]+16.)

    def test_zero_panel(self):
        # A genuine zero elevation in a real survey remains a valid
        # measurement, including within a narrow custom window.
        a,_,ok=self.reader.read(E0,N0,5,5)
        self.assertTrue(ok[0,0] and a[0,0]==0.)
        with rasterio.open(path_for(self.root,'dtm',E0,N0),'r+') as f:
            f.write(np.zeros((PX,PX),np.float32),1)
        a,b,ok=self.reader.read(E0,N0,5,5)
        self.assertFalse(ok[0,0])
        self.assertTrue(np.isnan(a[0,0]) and np.isfinite(b[0,0]))


if __name__=='__main__':
    unittest.main()
