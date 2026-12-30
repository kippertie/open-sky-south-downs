"""Restartable, bounded batch. Only complete blocks enter the release index."""
from concurrent.futures import ProcessPoolExecutor,as_completed
from .pack import *
from ..terrain import full,stamp,path,intersects,rect,original
import sys,traceback,resource,shutil,hashlib
import rasterio as rio
def checksum():
    key=hashlib.sha256()
    for file in ('pack','masses','relief','compounds','reconcile','outline','ridgelines','courtyards','passages','read_roofs','purpose','portal','notches','estates','employment/__init__'):
        key.update((Path(__file__).parent/(file+'.py')).read_bytes())
    from .employment import DB
    with DB.open('rb')as index:key.update(hashlib.file_digest(index,'sha256').digest())
    return key.hexdigest()[:16]
def statpath(t,dst):
    return cache/'stats'/dst.parent.name/(name(*t)+'.json')
def valid(t,dst,sig):
    p=dst/(name(*t)+'.roof');log=statpath(t,dst)
    if not p.is_file()or not log.is_file():return False
    try:
        s=json.loads(log.read_bytes())
        return s.get('recipe')==sig and s.get('bytes')==p.stat().st_size
    except Exception:return False
def build(task):
    t,dst,sig=task
    with rio.Env(GDAL_CACHEMAX=128<<20):
        if shutil.disk_usage(dst).free<85e9:raise IOError('working storage limit')
        z=one(*t,dst,True)
        z["recipe"]=sig
        p=statpath(t,dst);write(p,json.dumps(z,default=int).encode())
    return (t,int(z.get('total',0)),int(resource.getrusage(resource.RUSAGE_SELF).ru_maxrss/1e6))
def verify(root,trial=False):
    files=sorted(root.glob('*.roof'))
    if not trial:assert {tuple(map(int,p.stem.split('_')))for p in files}==full
    total=0;largest=0
    layout=np.dtype([('x','u2'),('y','u2'),('a','i2'),('l','u2'),('w','u2'),('use','u1'),('fit','u1'),
                     ('height','u1'),('rise','u1'),('wall','u1'),('roof','u1'),('form','u1'),('family','u2'),('kind','u1')])
    assert layout.itemsize==20
    for p in files:
        with p.open('rb')as f:tag,x,y,*sizes=header.unpack(f.read(header.size))
        q=np.fromfile(p,layout,offset=header.size)
        assert name(x,y)==p.stem and tag==b'OSHOME01' and sum(sizes)==q.nbytes and all(n%20==0 for n in sizes) and max(sizes)<=400000,p
        largest=max(largest,max(sizes)//20)
        if not len(q):continue
        for field,lo,hi in [('x',0,59999),('y',0,59999),('a',-31416,31416),('l',170,20900),('w',170,9800),
                             ('use',0,8),('wall',0,6),('roof',0,6),('form',0,253)]:
            assert q[field].min()>=lo and q[field].max()<=hi,(p,field)
        assert (q['fit']&1).all() and np.all((q['form']&7)<=6),p
        gable=(q['form']&7)==6
        assert np.all(np.isin(q['use'][gable],(0,7)))and np.all((q['fit'][gable]&10)==10)and np.all(q['rise'][gable]>0),p
        spans=q['form']>>6
        assert not np.any((spans>0)&(~np.isin(q['use'],[1,2,8])&(q['kind']!=15))),p
        assert not np.any((spans>1)&((q['rise']==0)|((q['fit']&8)==0))),p
        total+=len(q)
    stamp('validated',len(files),'blocks',total,'roofs','max',largest)
    index(root)
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--only',nargs='+');p.add_argument('--jobs',type=int,default=4);p.add_argument('--verify',action='store_true')
    p.add_argument('--test',action='store_true');p.add_argument('--force',action='store_true')
    p.add_argument('--select',type=Path)
    p.add_argument('--trial',action='store_true',help='Rebuild only the current preview')
    args=p.parse_args()
    if args.trial and args.test:p.error('choose one output folder')
    dst=ROOT/'stage/Houses' if args.trial else ROOT/'stress/Houses' if args.test else DEST
    dst.mkdir(exist_ok=True,parents=True)
    sig=checksum()
    if args.verify:return verify(dst,args.test or args.trial)
    targets=sorted(full,key=lambda t:(t[1],t[0]))
    if args.trial and not (args.only or args.select):targets=[t for t in targets if (dst/(name(*t)+'.roof')).exists()]
    if args.only:targets=[t for t in targets if name(*t)in args.only]
    if args.select:
        sub=set(args.select.read_text().split())
        targets=[t for t in targets if name(*t) in sub]
    if not args.test and not args.trial:
        missing=[t for t in targets if t in areas|original and not path(*t).is_file()]
        if missing:raise RuntimeError(('terrain outstanding',len(missing),missing[:5]))
    todo=[t for t in targets if args.force or not valid(t,dst,sig)]
    def load(t):
        p=cache/'points'/(name(*t)+'.npy')
        return p.stat().st_size if p.exists()else 0
    # Stagger expensive city blocks. Periodic process recycling returns
    # GEOS and GDAL allocations after the largest conurbations.
    todo.sort(key=load,reverse=True)
    m=(len(todo)+args.jobs-1)//args.jobs
    todo=sorted(enumerate(todo),key=lambda it:(it[0]%m,it[0]//m))
    stamp('queue',len(todo),'of',len(targets),'workers',args.jobs,'recipe',sig)
    failed=[];start=time.monotonic();total=peak=0
    for start_index in range(0,len(todo),18*args.jobs):
        with ProcessPoolExecutor(args.jobs)as pool:
            tasks={pool.submit(build,(t,dst,sig)):t for _,t in todo[start_index:start_index+18*args.jobs]}
            for i,f in enumerate(as_completed(tasks),start_index+1):
                try:
                    key,n,rss=f.result();total+=n;peak=max(peak,rss)
                except Exception as e:
                    traceback.print_exc();failed.append(tasks[f])
                if i%8==0 or i==len(todo):stamp('done',i,'/',len(todo),'roofs',total,'seconds',round(time.monotonic()-start),'largest worker MB',peak,'failed',len(failed))
    if failed:raise RuntimeError(failed)
    if len(targets)==len(full)or args.test or args.trial:verify(dst,args.test or args.trial)
if __name__=='__main__':main()
