"""Reconcile measured openings with an independent building outline.

This is a finishing step after the broad row and alley screens. The input
comes from spotcheck. Keep a roofed link unless the height cross-section,
two independently mapped building edges and a clear channel throughout
the block depth all agree. Trim only the ends of the two facing units,
retaining centres in the same page, original order and the far gables.
Run decoration, street access, coverage and view checks again afterwards.
"""
from .masses import LEFT,RIGHT,ATTACHED,LINKED,ANNEX,seed
from .rowscan import ROOT,header,layout
from .through import Samples,assess
from .outline import survey
from .pack import DEST,write
import json,hashlib,argparse,shapely as sh,numpy as np
from collections import defaultdict

def gap(q,buildings):
    c=np.array([q['x'],q['y']])
    u=np.array([np.cos(q['angle']),np.sin(q['angle'])]);v=np.array([-u[1],u[0]])
    w=.31*q['w']
    # Test the two flanks and a continuous central channel on a second
    # survey. A single generalised rectangle cannot qualify.
    def point(a,b):return c+u*a+v*b
    for b in [-w,0,w]:
        left=sh.LineString([point(-6.7,b),point(-.50,b)])
        right=sh.LineString([point(.50,b),point(6.7,b)])
        a=buildings.query(left,predicate='intersects')
        z=buildings.query(right,predicate='intersects')
        if not len(a)or not len(z)or np.intersect1d(a,z).size:return False
    slot=sh.Polygon([point(a,b)for a,b in ((-.7,-w),(.7,-w),(.7,w),(-.7,w))])
    return len(buildings.query(slot,predicate='intersects'))==0

def correct(file,cases,samples):
    data=bytearray(file.read_bytes())
    magic,x,y,*pages=header.unpack_from(data)
    assert magic==b'OSHOME01'and sum(pages)+header.size==len(data)
    q=np.frombuffer(data,layout,offset=header.size)
    ids=np.repeat(np.arange(400),np.array(pages)//20)
    start=np.column_stack([x+600*(ids%20),y+600*(ids//20)])
    p=start+.01*np.column_stack([q['f0'],q['f1']])
    original=sh.STRtree(survey(x,y))
    records=[];claimed=set()
    for item in cases:
        if not item.get('both')or not item.get('measured') or item['gap']<2.21:continue
        if item['w']<4.36 or not gap(item,original):continue
        observed=assess(item,samples.chip(item['x'],item['y']))
        if not observed.get('measured') or observed['gap']!=item['gap']:continue
        a=item['angle'];u=np.array([np.cos(a),np.sin(a)])
        c=np.array([item['x'],item['y']])
        targets={}
        for idx in np.flatnonzero(np.sum((p-c)**2,axis=1)<16**2):
            h=q[idx];flags=int(h['f6'])
            if h['f5']not in (0,7)or flags&ANNEX or not flags&ATTACHED:continue
            length=.01*h['f3']
            rot=.0001*h['f2'];d=np.array([np.cos(rot),np.sin(rot)])
            if abs(d@u)<.99:continue
            dist=(p[idx]-c)@u
            side=int(np.sign(dist));direction=-1 if dist*(d@u)>0 else 1
            end=RIGHT if direction>0 else LEFT
            tip=p[idx]+direction*.5*length*d
            if side==0 or not(flags&end)or abs((tip-c)@u)>.25 or np.linalg.norm(tip-c)>1.15:continue
            if side in targets:raise ValueError('Ambiguous gable')
            border=observed['a'] if side<0 else observed['b']
            cut=min(length-3.14,.40*length,abs(border)-.07-side*((tip-c)@u))
            if cut<.15 or idx in claimed:continue
            remaining=round(100*(length-cut))
            centre=p[idx]-direction*.5*(length-.01*remaining)*d
            local=np.rint((centre-start[idx])*100.).astype(int)
            if np.min(local)<2300 or np.max(local)>57700:continue
            if int(h['f11'])&7==6 and not(flags&((LEFT|RIGHT)^end)):continue
            targets[side]=(idx,local,remaining,flags&~end,d*direction)
        if len(targets)!=2:continue
        assert ids[targets[-1][0]]==ids[targets[1][0]]
        def tip(t):
            idx,local,remaining,_,d=t
            return start[idx]+.01*local+.005*remaining*d
        opening=(tip(targets[1])-tip(targets[-1]))@u
        if opening<1.10:continue
        for idx,local,remaining,flags,out in targets.values():
            h=q[idx]
            far=p[idx]-.005*h['f3']*out
            assert np.linalg.norm(far-(start[idx]+.01*local-.005*remaining*out))<.008
            h['f0'],h['f1']=local
            h['f3']=remaining
            if not flags&(LEFT|RIGHT):
                flags&=~(ATTACHED|LINKED)
                h['f12']=seed(*(start[idx]+.01*local))or 1
            h['f6']=flags
            claimed.add(idx)
        records.append(dict(opening=round(float(opening),3),measured=item['gap'],
                page=int(ids[targets[-1][0]]),records=sorted(int(v[0])for v in targets.values())))
    return bytes(data),records

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--apply',action='store_true')
    a=p.parse_args()
    assert ROOT.name=='update'
    groups=defaultdict(list)
    for entry in json.loads((ROOT/'logs/current-joins.json').read_bytes())['examples']:
        groups[entry['tile']].append(entry)
    cache=ROOT/'cache/metrics/confirmed'
    if a.apply:cache.mkdir(exist_ok=True,parents=True)
    changes={}
    with Samples()as samples:
        for tile,cases in groups.items():
            if not tile.replace('_','').replace('-','').isnumeric():raise ValueError(tile)
            file=DEST/(tile+'.roof')
            old=file.read_bytes()
            blob,records=correct(file,cases,samples)
            print(file.stem,records,flush=True)
            if not records:continue
            assert old!=blob and len(old)==len(blob)
            changes[tile]=dict(before=hashlib.sha256(old).hexdigest(),after=hashlib.sha256(blob).hexdigest(),patches=records)
            if a.apply:
                dest=cache/file.name
                if dest.exists()and dest.read_bytes()!=old:raise ValueError('Previous source retained')
                if not dest.exists():write(dest,old)
                write(file,blob)
                write(cache/(tile+'.json'),json.dumps(changes[tile]).encode())
    print(len(changes),'districts with independently confirmed gaps')
if __name__=='__main__':main()
