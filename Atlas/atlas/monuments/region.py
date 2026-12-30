"""Measure, build and verify British landmark pages by region.

A private build log links every candidate to its survey class and LOD cost.
Only the material geometry, object masks and contact shapes ship. Each
staging run has its own output tree. Repeating a run defaults to a fresh
build to avoid retaining tiles compiled with incomplete survey pairs.
"""
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from .civic import *
from . import castle as corfe
import struct,resource,mmap,itertools,contextlib
def verify(path):
    with path.open('rb') as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as d:
        magic,pages,forms,verts,k=struct.unpack_from('<8s4I',d)
        assert magic==b'OSPLCE01' and k==14 and verts%3==0
        assert len(d)==24+row.size*pages+forms*form.size+verts*k
        order=-1;start=offset=0
        counts=[0]*3
        for j in range(pages):
            key,s,a,b,c,z,n=row.unpack_from(d,24+row.size*j)
            assert s==start and z==offset and order<key<1080*1700 and n<=100000
            assert a%3==b%3==c%3==0
            offset+=n;start+=a+b+c;order=key
            counts=[i+k for i,k in zip(counts,(a,b,c))]
        assert (start,offset)==(verts,forms)
        assert counts[0]<25000000
        for j in range(0,forms,65536):
            w=np.frombuffer(d,dtype=[('p','<f4',(8,)),('m','<u4')],count=min(65536,forms-j),offset=24+row.size*pages+j*form.size)
            assert np.isfinite(w['p']).all() and w['m'].min()>0 and w['m'].max()<=127
            assert (w['p'][:,6]<w['p'][:,7]).all()
            assert w['p'][:,4:6].min()>0 and w['p'][:,4:6].max()<600
            del w
        for i in range(0,verts,900000):
            v=np.frombuffer(d,dtype=[('xy','<i2',(2,)),('z','<u2'),('uv','<i2',(2,)),('rgb','u1',(3,)),('tile','u1')],count=min(900000,verts-i),offset=24+row.size*pages+forms*form.size+i*k)
            assert np.all((v['tile']<=127)|(v['tile']==129)) and v['z'].min()>16
            assert (np.max(abs(v['xy'].astype('i4')))<32767)
            del v
        return dict(pages=pages,forms=forms,triangles=[i//3 for i in counts],bytes=len(d))

def groups(n=4):
    return sorted({(64000+(x-64000)//(12000*n)*(12000*n),-4200+(y+4200)//(12000*n)*(12000*n)) for x,y in full})
@lru_cache(1)
def district():return District()

def compute(job):
    box,folder,omit,reuse=job
    file=folder/'Index.bin';record=folder/'audit.json'
    if reuse and record.is_file() and file.is_file():
        audit=json.loads(record.read_text())
        if audit['stats']==verify(file):return file,audit['counts'],audit['stats']
    m=Model();d=district();items=[]
    counts=add_area(m,d,box,False,omit,items)
    if box[0]<=396000<box[2] and box[1]<=82170<box[3]:
        corfe.castle(m,d.db,corfe.Profile());counts['Corfe Castle']=1
    with contextlib.redirect_stdout(None):m.save(folder)
    stats=verify(file)
    record.write_text(json.dumps(dict(box=box,stats=stats,counts=counts,items=items),separators=(',',':')))
    print(time.strftime('%H:%M:%S'),folder.name,len(items),'sites',stats['triangles'],round(stats['bytes']/1e6,2),'MB',flush=True)
    return file,counts,stats

def combine(paths,dest):
    soft,limit=resource.getrlimit(resource.RLIMIT_NOFILE)
    if soft<3*len(paths)+96:
        resource.setrlimit(resource.RLIMIT_NOFILE,(min(limit,3*len(paths)+96) if limit!=resource.RLIM_INFINITY else 3*len(paths)+96,limit))
    merge(paths,dest)
    return verify(dest/'Index.bin')

def run():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--trial',action='store_true')
    parser.add_argument('--only',nargs='+',metavar='E_N')
    parser.add_argument('--reuse',action='store_true')
    parser.add_argument('--screen',type=Path);parser.add_argument('--jobs',type=int,default=3)
    parser.add_argument('--addition',nargs='+',type=Path,default=[])
    parser.add_argument('--exclude',type=Path)
    parser.add_argument('--verify',action='store_true')
    parser.add_argument('--all',action='store_true')
    parser.add_argument('--name',default=None)
    args=parser.parse_args()
    root=SRC/'monuments'/(args.name or ('test' if args.trial else 'national'))
    root.mkdir(exist_ok=True,parents=True)
    if not args.trial and args.only:parser.error('Only trials may use a partial district list')
    place=ROOT/('stage' if args.trial else 'pack')/'Monuments'
    if args.verify:
        print(verify(place/'Index.bin'));return
    if args.trial and args.all:place=root/'survey'
    origin=groups()
    omit=set(json.loads(args.exclude.read_text())) if args.exclude else set()
    for folder in args.addition:
        if folder.is_file():folder=folder.parent
        mask=folder/'exclude.json'
        if not mask.is_file():continue
        names=json.loads(mask.read_text())
        if not isinstance(names,list)or not all(isinstance(u,str)for u in names):
            raise ValueError(mask)
        omit.update(names)
    if args.only:
        def sw(e,n):return 64000+((e-64000)//48000)*48000,-4200+((n+4200)//48000)*48000
        selected={sw(*map(int,s.split('_')))for s in args.only}
        if selected-set(origin):raise ValueError(selected-set(origin))
        origin=[p for p in origin if p in selected]
    if args.trial and not (args.only or args.all):parser.error('use --only or --all')
    jobs=[((x,y,x+48000,y+48000),root/f'{x}_{y}',omit,args.reuse) for x,y in origin]
    t=time.monotonic()
    cnt=collections.Counter();paths=[];totals=collections.Counter()
    with ProcessPoolExecutor(max_workers=args.jobs)as pool:
        for path,c,info in pool.map(compute,jobs):
            cnt.update(c);paths.append(path)
            totals.update({k:v for k,v in info.items()if k!='triangles'})
            if args.screen:
                p=args.screen.with_suffix('.tmp')
                p.write_text(json.dumps(dict(done=len(paths),goal=len(jobs),sites=sum(v for k,v in cnt.items() if k.startswith('@')),size=totals['bytes'])))
                p.replace(args.screen)
    print('Contributors',cnt,flush=True)
    files=paths+[p/'Index.bin' if p.is_dir() else p for p in args.addition]
    stats=combine(files,place)
    (root/'summary.json').write_text(json.dumps(dict(stats=stats,counts=cnt,seconds=time.monotonic()-t,parts=[p.parent.name for p in files]),indent=1))
    print(stats,round(time.monotonic()-t,1),'s')
if __name__=='__main__':run()
