"""Rasterise a layer directly from the OS shapefile ZIP with GDAL's C API.

The GDAL runtime bundled with pyogrio suffices. No GDAL development kit
or platform-specific command-line utilities are needed.
"""
import ctypes as ct
import ctypes.util
import os
from pathlib import Path

import numpy as np
import pyogrio
from pyproj import CRS


def library():
    if os.environ.get("GDAL_LIBRARY_PATH"):
        return os.environ["GDAL_LIBRARY_PATH"]
    home = Path(pyogrio.__file__).resolve().parent
    for folder in (home/'.dylibs', home.parent/'pyogrio.libs', home):
        for glob in ('libgdal*.dylib','libgdal*.so*','gdal*.dll'):
            available = sorted(folder.glob(glob))
            if available:
                return str(available[0])
    path = ctypes.util.find_library('gdal')
    if path:
        return path
    raise RuntimeError('Set GDAL_LIBRARY_PATH to the GDAL shared library')

lib=ct.CDLL(library())
P,I,D,S=ct.c_void_p,ct.c_int,ct.c_double,ct.c_char_p
def bind(name,restype,*args):
    f=getattr(lib,name)
    f.argtypes=args
    f.restype=restype
    return f

bind('GDALAllRegister',None)()
open_vector=bind('GDALOpenEx',P,S,I,P,P,P)
close=bind('GDALClose',None,P)
layer=bind('GDALDatasetGetLayer',P,P,I)
driver=bind('GDALGetDriverByName',P,S)
create=bind('GDALCreate',P,P,S,I,I,I,I,P)
set_transform=bind('GDALSetGeoTransform',I,P,P)
set_projection=bind('GDALSetProjection',I,P,S)
raster_band=bind('GDALGetRasterBand',P,P,I)
raster_io=bind('GDALRasterIO',I,P,I,I,I,I,I,P,I,I,I,I,I)
burn=bind('GDALRasterizeLayers',I,P,I,P,I,P,P,P,P,P,P,P)
last_error=bind('CPLGetLastErrorMsg',S)
feature_count=bind('OGR_L_GetFeatureCount',ct.c_int64,P,I)
projection=CRS.from_epsg(27700).to_wkt('WKT1_GDAL').encode()
mem=driver(b'MEM')
if not mem:
    raise RuntimeError('GDAL MEM driver missing')


def check(n):
    if n:
        raise RuntimeError(last_error().decode(errors='replace'))


class Grid:
    def __init__(self,x,y,step):
        n = 100000//step
        if step*n!=100000:
            raise ValueError('Step must divide the 100 km OS sheet')
        self.n=n
        self.dataset=create(mem,b'',n,n,1,1,None)
        if not self.dataset:
            raise MemoryError('GDAL grid allocation failed')
        check(set_projection(self.dataset,projection))
        check(set_transform(self.dataset,(D*6)(x,step,0,y,0,step)))

    def reset(self):
        if self.dataset:
            close(self.dataset)
            self.dataset=None

    def __enter__(self):
        return self

    def __exit__(self,*_):
        self.reset()

    def add(self,path,code=1,touch=False):
        source=open_vector(path.encode(),4,None,None,None)
        if not source:
            raise RuntimeError(f'Cannot open {path}: {last_error()!r}')
        try:
            features=layer(source,0)
            if not features:
                raise ValueError(f'No layer in {path}')
            number=feature_count(features,1)
            mode=(S*2)(b'ALL_TOUCHED=TRUE',None) if touch else None
            if number:
                check(burn(self.dataset,1,(I*1)(1),1,(P*1)(features),None,None,(D*1)(code),mode,None,None))
            return int(number)
        finally:
            close(source)

    def array(self):
        n=self.n
        data=np.empty((n,n),dtype=np.uint8)
        band=raster_band(self.dataset,1)
        check(raster_io(band,0,0,0,n,n,data.ctypes.data,n,n,1,0,0))
        return data
