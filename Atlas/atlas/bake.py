"""Bounded, restartable 12 km national block production and independent binary checks."""
import os,sys,time,argparse,json,struct,hashlib,shutil,subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from terrain import HOME,SRC,OUT,areas,stamp,name
sys.path.insert(0,str(HOME/'bake'))
from produce import bake
def run(x,y,data,out,seasonal):
    if shutil.disk_usage(out).free<90*10**9:raise IOError('working reserve')
    return bake(x,y,data,out,national=True,seasonal=seasonal)
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--only',nargs='+');p.add_argument('--trial',type=Path);p.add_argument('--jobs',type=int,default=4);p.add_argument('--force',action='store_true')
    p.add_argument('--single',nargs=2,type=int);p.add_argument('--minutes',type=int,default=0)
    args=p.parse_args()
    out=args.trial/'trial' if args.trial else OUT;data=args.trial if args.trial else SRC
    seasonal=data/'satellite'
    if args.single:return run(*args.single,data,out,seasonal)
    logs=data/'bake';logs.mkdir(parents=True,exist_ok=True)
    end=time.monotonic()+args.minutes*60
    region=sorted(areas,key=lambda t:(t[1],t[0]))
    if args.only:region=[t for t in region if name(*t)in args.only]
    priority={tuple(map(int,z.split('_')))for z in ['388000_79800','424000_79800','448000_67800','508000_73800']}
    region.sort(key=lambda t:t not in priority)
    done=set();errors=set()
    def build(t):
        key=name(*t)
        with (logs/(key+'.log')).open('w')as f:
            cmd=[sys.executable,'-u',__file__,'--single',*map(str,t)]
            if args.trial:cmd+=['--trial',str(args.trial)]
            r=subprocess.run(cmd,stdout=f,stderr=subprocess.STDOUT)
        if r.returncode:
            stamp(key,'failed',r.returncode);errors.add(t)
        else:
            rec=json.load(open(data/'metrics'/(key+'.json')))
            stamp(key,rec['pages'],'pages',rec['roofs'],'roofs',rec['cropFields'],'fields',rec['seconds'],'s')
            done.add(t)
    while True:
        queue=[]
        for t in region:
            if t in done or t in errors:continue
            key=name(*t)
            if not args.force and (out/(key+'.pages')).is_file() and (data/'metrics'/(key+'.json')).is_file():done.add(t);continue
            if not (out/(key+'.dtm')).is_file() or not (seasonal/'blocks'/(key+'.tif')).is_file():continue
            queue.append(t)
        stamp('ready',len(done),'open',len(queue),'total',len(region))
        with ThreadPoolExecutor(args.jobs)as pool:list(pool.map(build,queue))
        if len(done)+len(errors)==len(region)or time.monotonic()>=end:break
        time.sleep(45)
    stamp('processed',len(done),'errors',sorted(errors))
    if errors:raise SystemExit(1)
if __name__=='__main__':main()
