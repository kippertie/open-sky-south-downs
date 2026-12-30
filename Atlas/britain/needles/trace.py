"""Inspect the source footprints and tower position used as modelling guides.

Requires opmplc_essh_sz.zip and GB.zip. No images are used.
"""
import argparse
from pathlib import Path
from zipfile import ZipFile
import sys

import pyogrio.raw
from pyproj import Transformer
import shapely as sh

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'sky'/'Tools'))
from XCProjection import PIPELINE


def inspect(sheet,geonames):
    bounds=(428800,84600,429505,85050)
    box=sh.box(*bounds)
    with ZipFile(sheet) as z:
        name=next(n for n in z.namelist() if n.endswith('SZ_TidalWater.shp'))
    path=f'/vsizip/{sheet.resolve()}/{name}'
    meta,_,wkb,_=pyogrio.raw.read(path,bbox=bounds,columns=[])
    if meta['crs']!='EPSG:27700':raise ValueError('Check source CRS')
    dry=box.difference(sh.union_all(sh.from_wkb(wkb)))
    polygons=sorted(sh.get_parts(dry),key=lambda s:s.bounds[0])
    if len(polygons)!=4:raise ValueError('Check new edition of shoreline')
    print('Offsets in metres from E428900 N84800, west to east')
    for g in polygons:
        line=g.simplify(2).exterior
        print('Bounds',tuple(round(v) for v in g.bounds),'m, high water polygon (simplified)')
        print([(round(x-428900),round(y-84800)) for x,y in line.coords])
    with ZipFile(geonames) as z:
        tower=next(r for r in z.read('GB.txt').decode().splitlines() if r.startswith('6619967\t')).split('\t')
    t=Transformer.from_pipeline(PIPELINE)
    x,y=t.transform(float(tower[5]),float(tower[4]),direction='INVERSE')
    print(tower[1],round(x),round(y))
    if abs(x-428949)>2 or abs(y-84809)>2:raise ValueError('Review lighthouse location')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('sz',type=Path)
    p.add_argument('gb',type=Path)
    args=p.parse_args()
    inspect(args.sz,args.gb)
