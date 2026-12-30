"""Representative low-level views, biased towards long or unsupported rows."""
from .frontage import ROOT, TOWNS
from math import sin,cos,atan2,degrees
from pathlib import Path
import argparse,json
def plan(data):
    for n,x,y,diam in TOWNS:
        if n not in data:continue
        homes=data[n]['now']['examples']
        def score(t):
            length=t['length']
            domestic=sum(k in (0,7)for k in t['uses'])
            near=1.-min(1.,((t['e']-x)**2+(t['n']-y)**2)**.5/diam)
            return min(78,length)*.62+31*near+min(4.,t['gap'])*24+min(5,domestic)*3-23*(not domestic)
        if homes:
            t=max(homes,key=score)
            target=t.get('cut',(t['e'],t['n']))
            direction=t['angle']
            c,s=cos(direction),sin(direction)
            sign=1 if c>0 else -1
            offset=76+min(42,t['length']*.52)
            dx=(s*sign+c*.63)*offset;dy=(-c*sign+s*.63)*offset
            h=34 if t['gap']>=1.5 else 44
            yield (n,round(target[0]+dx),round(target[1]+dy),h,round(degrees(atan2(-dx,-dy)))%360,-17 if h==34 else -20,64,1512,212,14.3)
        else:yield (n,x-174,y-84,82,65,-20,70,1512,207,14.3)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--data',type=Path,default=ROOT/'logs/fronts.json')
    p.add_argument('--out',type=Path,default=Path('atlas/fronts.txt'))
    a=p.parse_args()
    lines=list(plan(json.loads(a.data.read_bytes())))
    a.out.write_text(''.join(' '.join(map(str,q))+'\n'for q in lines))
    print(len(lines),'control views')
