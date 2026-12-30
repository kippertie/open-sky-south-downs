"""Local metric fixtures for bends, crossings, boundaries and survey input.
No network, external datasets or flight logs needed. Run with python3 -B.
"""
from collections import Counter, defaultdict
import json
from pathlib import Path
import tempfile
import unittest
import numpy as np
import shapely as sh
from bake import BASE, ExtraWays, bundle, gap_barriers, segments


class BakeTest(unittest.TestCase):
    def setUp(self):
        self.grid = np.zeros((580,660),np.uint8)
        self.grid[:2,:2] = 3
        self.block = tuple(BASE)

    def lines(self,*lines):
        ways = np.array([sh.LineString(BASE + np.array(line)) for line in lines],object)
        tags = np.array([(21,0,0,0,0,j+1) for j in range(len(lines))],np.int64)
        return segments(ways,tags,self.block,self.grid)

    def test_through_bend(self):
        # Two parts meeting at right angles should share a 45 degree mitre,
        # regardless of whether OSM draws the second part in reverse.
        a = [(10,10),(110,10)]
        b = [(110,10),(110,110)]
        self.assertEqual(self.lines(a,b)[3]['mitre'].tolist(),[[126,96],[96,126]])
        self.assertEqual(self.lines(a,b[::-1])[3]['mitre'].tolist(),[[126,96],[126,-96]])

    def test_junctions(self):
        # An endpoint on another path interior is a fork, not a tapered tip.
        turn = self.lines([(10,10),(100,10)],[(50,10),(50,60)])[3]
        self.assertEqual(turn['mitre'].tolist(),[[126,126],[120,126]])
        turn = self.lines([(10,10),(50,10)],[(50,10),(100,10)],[(50,10),(50,60)])[3]
        self.assertEqual(np.count_nonzero(turn['mitre']==120),1)
        self.assertEqual(np.count_nonzero(turn['mitre']==126),3)

    def test_corner(self):
        # A diagonal crossing a page corner exactly emits no zero-length stub.
        ids,length,_,records = self.lines([(555,555),(627,627)])
        self.assertEqual(ids.tolist(),[0,661])
        self.assertAlmostEqual(length.sum(),72*np.sqrt(2.))
        self.assertEqual(records['coords'].tolist(),[[55500,55500,60000,60000],[0,0,2700,2700]])
        self.assertEqual(records['mitre'].tolist(),[[126,0],[0,126]])

    def survey(self,geometry):
        props = dict(kind=22,style=3,width=1.6,faint=True)
        feature = dict(type='Feature',geometry=sh.geometry.mapping(geometry),properties=props)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/'extra.geojson'
            path.write_text(json.dumps(dict(type='FeatureCollection',features=[feature])))
            return ExtraWays([path])

    def test_extra(self):
        line = sh.LineString(BASE + np.array([[80,20],[80,120]]))
        fence = sh.LineString(BASE + np.array([[20,47],[130,47]]))
        extra = self.survey(sh.MultiLineString([line]))
        tags,ways,clear = extra.append(self.block,np.empty((0,6),np.int64),np.empty(0,object),
                                       np.array([fence]),np.empty((0,3)))
        self.assertEqual(clear.shape,(1,3))
        self.assertGreater(gap_barriers(np.array([fence]),clear)[0].distance(line),1.)
        result = segments(ways,tags,self.block,self.grid,log_extra=True)
        self.assertEqual(result[3][0]['style'][:3].tolist(),[22,195,16])
        contents,stats = defaultdict(bytearray),Counter()
        bundle(result,contents,self.grid,stats)
        self.assertEqual(len(contents[0]),14)
        self.assertAlmostEqual(stats['additional_tier_3_m'],100.)

    def test_reject_lonlat(self):
        with self.assertRaises(ValueError):
            self.survey(sh.LineString([(-.95,51.1),(-.95,51.7)]))


if __name__=='__main__':
    unittest.main()
