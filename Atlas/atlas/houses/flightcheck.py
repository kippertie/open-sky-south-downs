"""Repeatable matched views of remaining sparse rows on flown routes."""
from .pack import ROOT
from .planview import run
from concurrent.futures import ProcessPoolExecutor
from math import sin,cos,degrees,atan2,hypot
import json,sys
from ..monuments.sample import evaluate

# Derived from the national evidence_rows run after the mixed-use fit.
CASES=[42,11379,350,199,16409,6993,367,222,1320,14476,684,4609,5286,1275,913,8219,17300,12226,201,3,535,1294,765]
def inspect(q):
    ident,x,y,r,l,w=q
    try:run('run'+str(ident),x,y,r,max(55,int(l*.67)),37,'pack')
    except AssertionError:print('no grid',ident,file=sys.stderr)
def main():
    seq=json.loads((ROOT/'logs/linesI.json').read_bytes())['examples']
    rows=[(i,*(seq[i][k]for k in ['x','y','r','span','width']))for i in CASES]
    if 'slabs' in sys.argv:
        with ProcessPoolExecutor(3)as pool:list(pool.map(inspect,rows))
        return
    input=[]
    for i,(index,x,y,r,l,w)in enumerate(rows):
        # Both sides include an oblique view with a low sight line.
        for j,offset in enumerate([.55,3.141593-.59]):
            a=r+offset
            d=max(l*.883,43)if not j else 38
            h=18.5+.15*d if not j else 11.9
            p=(x+sin(a)*d,y-cos(a)*d)
            input.append((f'Run{index}'+('back'if j else ''),p,(x,y),d,h,a,i))
    sample=evaluate([p for _,q,z,*_ in input for p in (q,z)]).reshape(-1,2)
    for (title,(x,y),_,d,h,r,i),(src,dst)in zip(input,sample):
        pitch=degrees(atan2(dst['z']+3.9-max(0.,src['z'])-h,d))
        print(f'{title} {x:.2f} {y:.2f} {h:.2f} {(-degrees(r))%360:.3f} {max(-54.,min(5.,pitch)):.2f} 68 1680 {174+i} {10.78 if i%3 else 14.56}')
if __name__=='__main__':main()
