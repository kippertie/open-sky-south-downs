"""Select held-out buildings for low commercial and civic elevation tests."""
from .decorate import ROOT,plans,header,plans_dtype,fmt
import json,math
import numpy as np
from collections import Counter

def run():
    targets=[('Rural',467600,142510),('Berkshire',442100,164851),('Downs',477180,118750),
             ('Vale',438680,197520),('Edge',384675,205356),('Wight',450982,83298),
             ('Talgarth',315430,232900),('Challock',599210,149780),('Dorset',389000,87164)]
    result=Counter()
    selected={}
    types={16:'Trade',17:'Public',8:'Home'}
    for file in sorted((ROOT/'pack/Houses').glob('*.roof')):
        raw=file.read_bytes()
        a=np.frombuffer(raw,plans_dtype,offset=header.size)
        f=a['f13']
        long=a['f3']>=1575
        thin=a['f4']<410
        ok=(a['f5']==3)&((a['f6']&4)==0)&(a['f6']>0)
        volume=(a['f7']>22)&(a['f7']<48)
        door=ok&~thin&long&volume
        wings=ok&thin&(a['f4']>=165)&(a['f3']>=585)&(a['f7']>=54)
        old=(a['f8']>=.0185*a['f4'])
        for label,mask in [('range',door),('converted',old&door),('wings',wings)]:
            count=np.bincount(f[mask],minlength=18)
            for key,name in types.items():result[label+name]+=int(count[key])
        x,y=map(int,file.stem.split('_'))
        near=[p for p in targets if x-5700<p[1]<x+17700 and y-5700<p[2]<y+17700]
        if not near:continue
        _,sizes,geom=plans(raw,False)
        k,z=fmt.read(file.with_suffix('.tint'),sizes,x,y,raw)
        bare=np.ones(len(a),bool);bare[k]=(z['flags']&32)==0
        for district,e,n in near:
            d=np.linalg.norm(geom[:,:2]-[e,n],axis=1)
            for category,mask in [('Grange',door&old&(f==16)),('Campus',door&(f==17)),
                    ('Long',door&~old&(f==16)),('Wing',wings&(f==8))]:
                name=category+district
                ids=np.flatnonzero(mask&bare&(d<5700))
                if not len(ids):continue
                i=ids[np.argmin(d[ids]-.5*geom[ids,3])]
                if name in selected and selected[name][0]<d[i]:continue
                u,v,t,l,w=geom[i,:5];h=a['f7'][i]*.1
                c,s=math.cos(t),math.sin(t)
                dist=min(82,max(24,l*1.1))+.5*w
                pitch=math.degrees(math.atan2(8.5+h*.66,dist))
                cam=f'{name} {u+s*dist+c*dist*.28:.1f} {v-c*dist+s*dist*.28:.1f} {8.5+h*1.16:.2f} {(-math.degrees(t)-15.64)%360:.2f} {-pitch:.2f} 65 1360 185 13.7'
                selected[name]=(d[i],cam,[int(k)for k in [x,y,i,l*100,w*100]])
    print(json.dumps(result))
    for v in sorted(selected):print(selected[v][1])
if __name__=='__main__':run()
