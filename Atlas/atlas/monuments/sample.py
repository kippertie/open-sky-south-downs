"""Bulk read-only registration against local terrain and shoreline masks."""
from pathlib import Path
import os,subprocess,tempfile
import numpy as np
from .model import ROOT
HOME=Path(__file__).resolve().parents[2]
def probe():
    src=Path(__file__).with_name('samples.cpp')
    obj=HOME/'sky/build/verify/Land.cpp.o'
    tool=ROOT/'tmp/samples'
    recent=max(p.stat().st_mtime_ns for p in [obj,src,*(HOME/'sky/src').glob('*.hpp')])
    if not tool.exists()or tool.stat().st_mtime_ns<recent:
        tmp=tool.with_suffix('.'+str(os.getpid()))
        subprocess.run(['clang++','-std=c++17','-O3','-DSOUTH_DOWNS_PILOT','-DOPEN_SKY_ATLAS_PREVIEW',
              '-I'+str(HOME/'sky/src'),src,obj,'-lcompression','-lz','-o',tmp],check=True)
        tmp.replace(tool)
    return tool
def evaluate(coords,folder=None,*,plot=False):
    base=HOME.parent/'atlas-check'
    env=os.environ.copy()
    folder=Path(folder or env.get('ATLAS_RESOURCES',base/'Survey.app/Contents/Resources'))
    env['OPEN_SKY_SUBSET']=env.get('OPEN_SKY_SUBSET',str(base/'subset.bin'))
    points=np.asarray(coords,'<f8')
    assert points.ndim==2 and points.shape[1]==2 and np.isfinite(points).all()
    with tempfile.TemporaryDirectory(dir=ROOT/'tmp')as path:
        src=Path(path)/'requests';dest=Path(path)/'hits'
        points.tofile(src)
        extra=Path(path)/'plots'
        subprocess.run([probe(),folder,src,dest]+([extra]if plot else []),env=env,check=True)
        if plot:
            land=np.fromfile(extra,dtype=[('roof','u1'),('surface','u1'),('kind','u1'),('pad','u1')])
            assert len(land)==len(points)
        q=np.fromfile(dest,np.dtype([('z','<f4'),('coarse','<f4'),('pitch','<f4'),('bits','<u4')]))
    assert len(q)==len(points)and np.isfinite(q['z']).all()and np.isfinite(q['coarse']).all()
    return (q,land)if plot else q
def shore(r):return ((r['bits']&255).astype('f4')-128.)*.25
def route(r):return (r['bits']>>8)&255
def water(r):return (r['bits']>>29)&3
def deck(r):return (r['bits']>>31)!=0
if __name__=='__main__':
    r=evaluate([[471400,138878],[508201,116925],[450300,96100],[300000,30000]])
    print(r,shore(r),route(r),water(r),deck(r))

