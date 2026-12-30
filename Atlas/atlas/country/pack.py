"""Pack national detail as independent per-block directories beside the
surface tiles. Each page can be used by the renderer and physics without
first inflating a whole county. Input survey blocks use a shared apron.
"""
from .context import *
from ..terrain import path,original,panes,returns
from lowlevel.wild.evidence import lower
from concurrent.futures import ProcessPoolExecutor,as_completed
import time,traceback,shutil,resource,argparse,hashlib,os
import rasterio as rio
ROOT=SRC.parent
DST=ROOT/'pack/Environs'
HEADER=struct.Struct('<8sii')
INDEX=struct.Struct('<8sII')
ROW=struct.Struct('<IIII')
def binary(x,y,env):
    head=bytearray(HEADER.pack(b'OSNEAR01',x,y));body=bytearray()
    assert len(env)==400
    for level,roads,foot,wild in env:
        assert (level!=0)==bool(wild) and len(foot)%14==0 and len(foot)//14<=1024
        if roads:
            n,p=struct.unpack_from('<II',roads)
            assert n<=16384 and p<=8192 and len(roads)==8+n*24+p*12
        head+=ROW.pack(level,len(roads),len(foot),len(wild))
        body+=roads;body+=foot;body+=wild
    return bytes(head+body)
def initialise(with_lines):
    global engine
    engine=Countryside(np.fromfile(SRC/'priority/environs.bin','u1').reshape(rows,cols),with_lines)
def details(t,dst,sig):
    t0=time.monotonic();x,y=t
    if shutil.disk_usage(dst).free<85e9:raise IOError('working disk reserve')
    with rio.Env(GDAL_CACHEMAX=128<<20):
        env,stats=engine.build(x,y)
        blob=binary(x,y,env)
    fn=name(x,y)
    write(dst/(fn+'.site'),blob)
    rec=dict(stats);rec.update(recipe=sig,bytes=len(blob),seconds=round(time.monotonic()-t0,2),pages=sum(v[0]>0 for v in env))
    write(RURAL/'stats'/dst.parent.name/(fn+'.json'),json.dumps(rec,default=float).encode())
    return t,rec,resource.getrusage(resource.RUSAGE_SELF).ru_maxrss/1e6
def recipe(lines):
    h=hashlib.sha256()
    for p in [Path(__file__),Path(__file__).with_name('context.py'),HOME/'lowlevel/streets.py',HOME/'lowlevel/footways/bake.py',
              HOME/'lowlevel/wild/build.py',HOME/'lowlevel/wild/evidence.py',SRC/'priority/environs.bin']:
        h.update(p.read_bytes())
    h.update(str(int(lines)).encode())
    return h.hexdigest()[:18]
def ready(t,dst,sig):
    key=name(*t)
    p=RURAL/'stats'/dst.parent.name/(key+'.json')
    try:
        rec=json.loads(p.read_bytes())
        return rec.get('recipe')==sig and (dst/(key+'.site')).stat().st_size==rec['bytes']
    except (FileNotFoundError,ValueError):return False
def inspect(p,fullcheck=False):
    tag,x,y=HEADER.unpack_from(p)
    assert tag==b'OSNEAR01'
    total=0;off=16+400*16
    for i in range(400):
        tier,a,b,c=ROW.unpack_from(p,16+i*16)
        if tier==0:
            assert a==b==c==0
            continue
        assert tier<=3 and b%14==0 and b<=14*1024 and c>=4 and off+a+b+c<=len(p)
        total+=1
        if a:
            n,m=struct.unpack_from('<II',p,off)
            assert a==8+n*24+m*12 and n<=16384 and m<=8192
        off+=a+b
        sig,size=struct.unpack_from('<2sH',p,off)
        assert sig==b'W2' and size<=c-4 and (c-size-4)%4==0 and (c-size-4)//4<=60000
        if fullcheck:
            assert len(zlib.decompress(p[off+4:off+4+size]))==124*124*2
        off+=c
    assert off==len(p)
    return x,y,total
def index(dst,strict,fullcheck=False):
    result=[];numbers=Counter()
    for p in sorted(dst.glob('*.site')):
        x,y,n=inspect(p.read_bytes(),fullcheck)
        assert p.stem==name(x,y)and (x,y)in full
        result.append((x,y,n))
        rec=json.loads((RURAL/'stats'/dst.parent.name/(p.stem+'.json')).read_bytes())
        numbers.update({k:v for k,v in rec.items()if k!='recipe'})
    total=sum(o[2]for o in result)
    if strict:
        assert len(result)==len(full) and total==786600
    write(dst/'Index.bin',INDEX.pack(b'OSNEAR01',len(result),total)+b''.join(struct.pack('<ii',x,y)for x,y,n in result))
    stamp('checked',len(result),'blocks',total,'pages',dict(numbers))
    write(RURAL/('result-'+dst.parent.name+'.json'),json.dumps(numbers,indent=2).encode())
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--trial',action='store_true');p.add_argument('--base',action='store_true')
    p.add_argument('--only',nargs='+');p.add_argument('--select',type=Path);p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--index',action='store_true');p.add_argument('--verify',action='store_true');p.add_argument('--force',action='store_true')
    a=p.parse_args()
    dst=ROOT/'stage/Environs' if a.trial else DST
    dst.mkdir(exist_ok=True,parents=True);(RURAL/'stats'/dst.parent.name).mkdir(exist_ok=True,parents=True)
    if a.index or a.verify:return index(dst,not a.trial,a.verify)
    if a.base and not a.trial:raise ValueError('No rights-of-way supplement in this test')
    sig=recipe(not a.base)
    jobs=sorted(full,key=lambda t:(t[1],t[0]))
    if a.only:jobs=[t for t in jobs if name(*t)in a.only]
    if a.select:
        filt=set(a.select.read_text().split());jobs=[t for t in jobs if name(*t)in filt]
    if not a.trial:
        missed=[t for t in jobs if any(not path(*z).exists() for z in set(panes(*t))&(original|areas))]
        if missed:raise ValueError(('missing terrain aprons',len(missed),missed[:4]))
    todo=[t for t in jobs if a.force or not ready(t,dst,sig)]
    stamp('work',len(todo),'of',len(jobs),'workers',a.jobs,'recipe',sig)
    failures=[];now=time.monotonic();size=0;peak=0
    if a.jobs==1:
        initialise(not a.base)
        for t in todo:
            t,rec,rss=details(t,dst,sig)
            stamp(*t,rec['pages'],'pages',rec['bytes'],'bytes',rec['seconds'],'s',round(rss),'MB')
    else:
        window=120*a.jobs
        for start in range(0,len(todo),window):
            with ProcessPoolExecutor(a.jobs,initializer=initialise,initargs=(not a.base,))as pool:
                fs={pool.submit(details,t,dst,sig):t for t in todo[start:start+window]}
                for k,f in enumerate(as_completed(fs),start+1):
                    try:
                        t,rec,rss=f.result()
                        peak=max(peak,rss);size+=rec['bytes']
                    except Exception:
                        traceback.print_exc();failures.append(fs[f])
                    if k%25==0 or k==len(todo):stamp(k,'/',len(todo),round(size/1e6,1),'MB',round(time.monotonic()-now),'s',round(peak),'MB/worker max',len(failures),'failed')
    if failures:raise RuntimeError(failures)
    if a.trial or len(jobs)==len(full):index(dst,not a.trial)
if __name__=='__main__':main()
