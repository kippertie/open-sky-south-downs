"""Resume after interruption. Rebuild if any of the selected source layers changed."""
import json,subprocess,time,sys,os,hashlib,shutil,concurrent.futures as cf,argparse
from pathlib import Path
from datetime import datetime
here=Path(__file__).resolve().parents[1]
pack=here/'pack'; root=pack/'XC'; logs=here/'stats';logs.mkdir(exist_ok=True)
src=Path(os.environ.get('XC_INPUTS',str(Path(__file__).resolve().parents[1]/'cache')))
def stamp(*paths):
    return hashlib.sha256(str([(p.parent.name,p.name,p.stat().st_size,p.stat().st_mtime_ns) for p in paths]).encode()).hexdigest()
def candidate(k):
    sat=src/'satellite'/'blocks'/(k+'.tif')
    dtm=root/(k+'.dtm')
    if not dtm.is_file() or not sat.is_file() or not (root/"Water.png").is_file():return
    layers=[p for p in sorted((here/'layers').glob('*/'+k+'.z')) if not p.parent.name.endswith('.new')]
    if not layers:return
    coast=root/'Water.png'
    layers.append(coast)
    return stamp(sat,dtm,*layers,*sorted((here/'bake').glob('*.py')))
def report(*v):print(datetime.now().isoformat(timespec='seconds'),*v,flush=True)
def build(job):
    k,version=job
    if shutil.disk_usage(pack).free<24*1024**3:raise IOError('Low internal space')
    with (logs/(k+'.log')).open('w') as f:
        r=subprocess.run([sys.executable,'-u',str(here/'bake/produce.py'),*k.split('_')],stdout=f,stderr=subprocess.STDOUT)
    if r.returncode:
        report(k,'failed',r.returncode);return False
    (logs/(k+'.version')).write_text(version)
    report(k,'baked',json.loads((pack/(k+'.json')).read_text())['pages'],'pages');return True
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--watch',type=int,default=0);p.add_argument('--jobs',type=int,default=3);args=p.parse_args()
    failed={}
    while True:
        pairs=json.loads((here/'region.json').read_text())
        queue=[];done=0
        for e,n in pairs:
            k=f'{e}_{n}';v=candidate(k)
            if v is None:continue
            state=logs/(k+'.version')
            if state.is_file() and state.read_text()==v and (pack/(k+'.json')).is_file() and all((root/(k+s)).is_file() for s in ('.pages','.jpg','.may.jpg','.air')):done+=1
            elif failed.get((k,v),0)<time.time():queue.append((k,v))
        if queue:
            report('completed',done,'queued',len(queue),'pending',len(pairs)-done-len(queue))
            with cf.ThreadPoolExecutor(args.jobs) as pool:
                for job,ok in zip(queue,pool.map(build,queue)):
                    if not ok:failed[job]=time.time()+600
            continue
        if done==len(pairs) or not args.watch:
            report('complete',done,'of',len(pairs));break
        time.sleep(args.watch)
