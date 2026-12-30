"""Re-test completed roof joins on targeted 80 m survey windows."""
from .rowscan import ROOT,screen,Counter,write,stamp,np,json,argparse,Path,ProcessPoolExecutor
from .through import Samples,assess
from functools import lru_cache
from collections import defaultdict

@lru_cache(maxsize=1)
def source():
    return Samples()

def check(case):
    chip=source().chip(case['x'],case['y'])
    p,h=chip
    if (h[35:45,35:45]>0).mean()<.94:return ('missing',None)
    result=assess(case,chip)
    if result.get('measured'):return 'review',dict(**case,**result)
    return 'checked',None

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--prior',type=Path)
    p.add_argument('--after',action='store_true')
    p.add_argument('--jobs',type=int,default=3)
    opt=p.parse_args()
    old=defaultdict(list)
    if opt.prior:
        for ex in json.loads(opt.prior.read_bytes())['examples']:
            if ex['touching']:old[ex['tile']].append([ex['x'],ex['y']])
    files=sorted((ROOT/'pack/Houses').glob('*.roof'))
    assert len(files)==1968
    picked=[]
    with ProcessPoolExecutor(opt.jobs)as pool:
        for c,records in pool.map(screen,[(p,dict(positions=old[p.stem]))for p in files]):
            picked.extend(records)
    stamp('Targeted',len(picked),'contacts including',sum(r['previous']for r in picked),'matches from prior review')
    report=Counter()
    flagged=[]
    with ProcessPoolExecutor(opt.jobs)as pool:
        for j,(entry,(status,case)) in enumerate(zip(picked,pool.map(check,picked,chunksize=24)),1):
            report[entry['d']+'/'+status]+=1
            if entry['previous']:report['prior/'+status]+=1
            if j%1000==0:stamp(j,'of',len(picked),'survey windows')
            if case:flagged.append(case)
    stamp('Results',dict(report),'need review',len(flagged))
    dest=ROOT/'logs'/('checked-joins.json' if opt.after else 'current-joins.json')
    dest.parent.mkdir(exist_ok=True)
    write(dest,json.dumps(dict(counts=report,examples=flagged)).encode())

if __name__=='__main__':main()
