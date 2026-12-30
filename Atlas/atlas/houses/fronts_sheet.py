"""Height and mapping cut-outs for the survey gaps detected in frontage.py."""
from .frontage import ROOT,cell
from .aerial import compare
import json,os,cv2,numpy as np
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
results=Path(os.environ['W'])/'atlas-check/flags'
def one(job):
    n,e,b=job
    p=results/(n+'_'+str(e)+'_'+str(b)+'.png')
    if not p.exists():compare(e,b,92,56,str(p))
    return p
def display():
    results.mkdir(exist_ok=True)
    data=json.loads((ROOT/'logs/fronts.json').read_bytes())
    jobs=[]
    for n,q in data.items():
        for t in q['now']['examples']:
            if t['gap']>=1.5:jobs.append((n,*t['cut']))
    shots=[]
    with ProcessPoolExecutor(3)as pool:
        for file in pool.map(one,jobs):
            v=cv2.imread(str(file))
            for k in range(3):
                p=(k*276+138,84)
                cv2.circle(v,p,15,(111,153,242),1,cv2.LINE_AA)
            cv2.putText(v,file.stem,(5,16),cv2.FONT_HERSHEY_DUPLEX,.45,(0,0,0),3,cv2.LINE_AA)
            cv2.putText(v,file.stem,(5,16),cv2.FONT_HERSHEY_DUPLEX,.45,(235,238,239),1,cv2.LINE_AA)
            shots.append(v)
    cv2.imwrite(str(results/'cases.png'),np.vstack(shots))
if __name__=='__main__':display()
