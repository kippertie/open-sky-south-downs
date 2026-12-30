"""Repeatable flying views of the best covered mooring fields and piers."""
from .soundings import ready
from .validate import WINDOWS
from ..land import height
import math
import numpy as np
from scipy.spatial import cKDTree

def cameras(vessels,piers):
    def pose(key,x,y,h,d,heading,elev,tilt,fov=63):
        a=math.radians(heading)
        px=x-math.sin(a)*d;py=y-math.cos(a)*d
        rise=max(9.,elev+h-height(px,py))
        return f'{key} {px:.1f} {py:.1f} {rise:.1f} {heading} {tilt} {fov} 1672 167 15.3'
    for name,(l,b,r,t) in WINDOWS.items():
        rows=[q for q in vessels if l<q['easting']<r and b<q['northing']<t]
        if not rows:continue
        tag=name.split(' ')[0]
        p=np.asarray([[q['easting'],q['northing']]for q in rows])
        k=cKDTree(p)
        idx=np.argmax(k.query_ball_point(p,95.,return_length=True))
        x,y=p[idx];h=rows[idx]['z']
        yield pose(tag,x,y,h,69.,28,24.,-17)
        if tag in ('Hamble','Conwy','Poole','Cowes','Portsmouth','Windermere'):
            yield pose(tag+'Bay',x,y,h,308.,223,173.,-24,70)
    for key,uid,heading in [('Palace','w3451897',317),('Eastbourne','w172180552',293),
                          ('Swanage','w877685629',240),('Ryde','w143988133',149),
                          ('Bournemouth','w74859161',311),('Hastings','w3579140',323)]:
        rows=[q for q in piers if q['uid']==uid]
        if not rows:continue
        q=rows[0];x,y=q['geometry'].centroid.coords[0];h=q['z']
        yield pose(key,x,y,h,332.,heading,103.,-14,67)

if __name__=='__main__':
    from pathlib import Path
    s='\n'.join(cameras(*ready()))+'\n'
    print(s)
    Path('atlas/boats.txt').write_text(s)

