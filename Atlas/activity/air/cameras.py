"""Place an inspection camera relative to a reproducible traffic event.

Distances are multiples of span. A positive elevation looks down at the
aircraft. At 10 spans a wing viewed broadside subtends under six degrees.
"""
import csv,json,math,sys
from pathlib import Path

span=dict(atr=27.05,dash=28.42,short=35.8,stretch=35.8,twin=64,swept=64.75,high=11.,low=8.72)

def frames(table,shots):
    with table.open() as f:
        data=list(csv.DictReader(f))
    selected={}
    for title,request in shots.items():
        site,name,mode,n,bearing,pitch,distance,fov=request
        near=[r for r in data if r['site']==site and r['name']==name]
        good=[r for r in near if mode==r['mode']] or near
        if not good:raise ValueError((site,name))
        # Low and varied heights are preferable to cruising above an
        # uninterrupted cloud layer for inspection.
        if mode=='approach':good.sort(key=lambda r:abs(float(r['z'])-435))
        if mode=='departure':good.sort(key=lambda r:abs(float(r['z'])-674))
        entry=good[n%len(good)]
        x,y,z,hx,hy,t=(float(entry[k]) for k in ('x','y','z','hx','hy','sec'))
        alpha=math.atan2(hx,hy)+math.radians(bearing)
        beta=math.radians(pitch)
        s=distance*span[name]
        relative=(s*math.cos(beta)*math.sin(alpha),s*math.cos(beta)*math.cos(alpha),s*math.sin(beta))
        eye=[u+v for u,v in zip([x,y,z],relative)]
        settings=[title,eye[0]+502000,eye[1]+108000,eye[2]-z,(180+math.degrees(alpha))%360,-pitch,
            fov,1440,int(entry['day']),12,'W',t,eye[2]]
        selected[title]=dict(**entry,eye=eye,relative=relative,span=span[name],distance=s,settings=settings)
    return selected

def write(out,selected):
    out.with_suffix('.meta').write_text(json.dumps(selected,indent=1)+'\n')
    with out.with_suffix('.list').open('w') as f:
        for item in selected.values():print(*item['settings'],file=f)

if __name__=='__main__':
    source=Path(sys.argv[1])
    write(source,frames(source.parent/'air'/'sights.csv',json.loads(source.with_suffix('.json').read_text())))
