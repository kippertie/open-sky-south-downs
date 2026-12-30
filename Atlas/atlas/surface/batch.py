"""Bounded, restartable scenery rendering with an installed size stop."""
from pathlib import Path
import argparse,hashlib,json,os,resource,shutil,time,traceback
from concurrent.futures import ProcessPoolExecutor,as_completed
from .render import render,STAGE,PACK,SRC,stamp
from .format import entry,index
from .sources import imfile
from .scope import plan
from .registration import sources as cropsheets
from ..terrain import full,write,name,panes
import rasterio as rio
def recipe():
    h=hashlib.sha256();root=Path(__file__).resolve().parent
    for p in sorted(root.iterdir())+[root.parent/'turf'/(i+'.py')for i in ('__init__','ground','widths')]:
        if p.suffix in ('.py','.cpp','.hpp') and not p.name.startswith('test_'):h.update(p.read_bytes())
    for p in (root.parent/'fields.py',root.parents[1]/'bake/maps.py'):
        h.update(p.read_bytes())
    for p in ('Ridge.hpp','AtlasFabric.hpp','AtlasPalette.hpp','AtlasReed.hpp','AtlasSurvey.hpp','AtlasSolar.hpp'):
        h.update((root.parents[1]/'sky/src'/p).read_bytes())
    for p in ('observed.py','decorate.py'):
        h.update((root.parent/'houses'/p).read_bytes())
    return h.hexdigest()[:16]
def housing(root,x,y,recipe,seen):
    # A re-fit can leave the number of plans unchanged. Bind a panel to
    # the actual geometry and finish of every contributing neighbour.
    h=hashlib.sha256(recipe.encode())
    files=[root/'Houses'/(name(a,b)+'.roof')for a,b in sorted(panes(x,y))]
    files.extend(root/'Environs'/(name(a,b)+'.site') for a,b in sorted(panes(x,y)))
    # Include all pages providing wheel centres, including their aprons.
    files.extend(cropsheets(x,y))
    if x<527000 and x+13000>502000 and y<118000 and y+13000>108000:
        files.append(root/'Houses'/'Downs.bin')
    for q in files:
        for path in ((q,q.with_suffix('.tint')) if q.suffix=='.roof' or q.name=='Downs.bin' else (q,)):
            if path not in seen:
                seen[path]=hashlib.sha256(path.read_bytes()).digest() if path.is_file() else b'-'
            h.update(path.name.encode());h.update(seen[path])
    return h.hexdigest()[:24]
def work(item):
    root,x,y,seq,key,trial,score=item
    dst=root/'Surface'
    if shutil.disk_usage(root).free<80e9:raise IOError('working storage limit')
    with rio.Env(GDAL_CACHEMAX=125<<20):
        info=render(x,y,dst,seq,trial,quality=score)
    info.update(key=key,steps=seq,quality=score,peak=round(resource.getrusage(resource.RUSAGE_SELF).ru_maxrss*.000001))
    write(SRC/'surface'/root.name/(name(x,y)+'.json'),json.dumps(info).encode())
    return info
def test(p):
    return entry(p,True)
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--jobs',default=4,type=int)
    p.add_argument('--trial',action='store_true')
    p.add_argument('--force',action='store_true')
    p.add_argument('--verify',action='store_true')
    p.add_argument('--cutoff',default=.59,type=float)
    p.add_argument('--second',default=.45,type=float)
    p.add_argument('--maximum',default=104.,type=float)
    p.add_argument('--quality',default=92,type=int)
    p.add_argument('--only',nargs='+')
    p.add_argument('--screen',type=Path)
    a=p.parse_args();root=STAGE if a.trial else PACK;dst=root/'Surface'
    dst.mkdir(parents=True,exist_ok=True)
    folder=SRC/'surface'/root.name;folder.mkdir(parents=True,exist_ok=True)
    whole=not a.trial and not a.only
    if a.verify:
        with ProcessPoolExecutor(a.jobs) as pool:
            for i,t in enumerate(pool.map(test,sorted(dst.glob('*.pan'))),1):
                if i%100==0:stamp('decoded',i)
        stamp(index(dst,whole));return
    from .profiles import fingerprint
    tier=plan(a.cutoff,a.second);base=recipe()
    sig=hashlib.sha256((base+fingerprint(root)).encode()).hexdigest()[:16]
    todo=[];skip=0;seen={}
    # Bring the most flown areas and ridge views online first. Render a
    # distributed early sample in parallel to catch source or size issues
    # before processing a whole region of the country in geographic order.
    from .scope import score,weights
    rank=score()
    def order(k):
        x,y=k
        weight=weights(x,y,rank)
        a,b=(x-64000)//12000,(y+4200)//12000
        check=(37*a+23*b)%19==0
        front=0 if weight.max()>=.985 or check else 1
        return (front,0 if check else 1,sum(tier[k]),-float(weight.mean()),b,a)
    targets=sorted(full,key=order)
    if a.only:
        targets=[tuple(map(int,v.split('_')))for v in a.only]
    for x,y in targets:
        key=name(x,y);steps=[1]*16 if a.trial else tier[x,y]
        log=folder/(key+'.json')
        version=housing(root,x,y,sig,seen)
        if not a.force and log.is_file():
            rec=json.loads(log.read_text())
            if rec['key']==version and rec['steps']==steps and rec['quality']==a.quality:
                file=dst/(key+'.pan')
                if file.exists()and rec['bytes']+96==file.stat().st_size:
                    skip+=1;continue
        if not imfile(x,y,a.trial):raise FileNotFoundError((key,'satellite not ready'))
        if not a.trial and not (root/'Houses'/(key+'.roof')).is_file():raise FileNotFoundError((key,'houses required'))
        todo.append((root,x,y,steps,version,a.trial,a.quality))
    stamp('surface',len(todo),'of',len(targets),'recipe',sig)
    t=time.monotonic();size=sum(f.stat().st_size for f in dst.glob('*.pan'))
    done=peak=0;bad=[]
    for i in range(0,len(todo),a.jobs*16):
        with ProcessPoolExecutor(a.jobs)as pool:
            tasks={pool.submit(work,u):u for u in todo[i:i+a.jobs*16]}
            for f in as_completed(tasks):
                try:
                    v=f.result();peak=max(peak,v['peak']);done+=1
                except Exception:
                    traceback.print_exc();bad.append(tasks[f][1:3]);continue
                if a.trial:stamp(v)
                if not (done%8)or done==len(todo):
                    size=sum(f.stat().st_size for f in dst.glob('*.pan'))
                    seconds=round(time.monotonic()-t)
                    if a.screen:
                        write(a.screen,json.dumps(dict(done=done+skip,blocks=len(targets),bytes=size,seconds=seconds,
                                                       active=v['x'],north=v['y'],errors=len(bad))).encode())
                    stamp('surface done',done+skip,'/',len(targets),round(size/1e9,3),'GB',seconds,'seconds',peak,'MB',len(bad),'failed')
                    if size>a.maximum*1e9:
                        for pending in tasks:pending.cancel()
                        raise RuntimeError('review size limit before proceeding')
    if bad:raise RuntimeError(bad)
    stamp(index(dst,whole))
if __name__=='__main__':main()
