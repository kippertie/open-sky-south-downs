"""Fixed comparison flights for entrances and upper floors.
These are selected from the domestic and business plans in the pack.
Re-use the resulting camera file for A/B views at the same sun angles.
"""
import numpy as np
import math
from scipy.spatial import cKDTree
from .decorate import ROOT,plans,header,plans_dtype,fmt

def candidates(e,n):
    x=64000+12000*int((e-64000)//12000);y=-4200+12000*int((n+4200)//12000)
    file=ROOT/'pack/Houses'/f'{x}_{y}.roof'
    raw=file.read_bytes()
    _,sizes,a=plans(raw,False)
    values=np.frombuffer(raw,plans_dtype,offset=header.size)
    b=values['f13']
    k,z=fmt.read(file.with_suffix('.tint'),sizes,x,y,raw)
    bare=np.ones(len(a),bool)
    bare[k]=(z['flags']&32)==0
    ok=bare&((values['f6']&4)==0)&(a[:,3]/a[:,4]<5.7)&(a[:,4]>4.3)
    centre=a[:,:2]
    heights=np.where(values['f7']>0,values['f7']*.1+values['f8']*.1,6.3)
    tree=cKDTree(centre);size=a[:,3:5]
    d=np.linalg.norm(centre-[e,n],axis=1)
    groups=dict(
        Office=ok&(a[:,5]==3)&(b==16)&(heights>10)&(a[:,3]>24),
        Civic=ok&(a[:,5]==3)&(b==17)&(heights>6.4)&(a[:,3]>23)&(heights<17),
        Flats=ok&(a[:,5]==3)&(b==8)&(heights>11)&(a[:,3]>21),
        Row=ok&(a[:,5]==0)&((values['f6']&192)==192)&(a[:,3]>4.)&(a[:,3]<9.)&(heights>5.2),
        Pair=ok&(a[:,5]==0)&np.isin(values['f6']&192,[64,128])&(a[:,3]>6.)&(a[:,3]<11.)&(heights>5.6))
    for kind,mask in groups.items():
        ids=np.flatnonzero(mask&(d<2700))
        if not len(ids):continue
        pos=ids[np.argsort(d[ids])[:50]]
        def options():
            for i in pos:
                u,v,theta,length,width=a[i,:5];h=heights[i]
                c,s=math.cos(theta),math.sin(theta)
                r=np.array([c,s]);p=np.array([-s,c])
                # A slight rake across the face makes returns legible.
                dist=np.clip(.995*length,19,73)
                altitude=h*.83+dist*.246
                near=tree.query_ball_point(centre[i],dist*1.5+width*.5+21)
                for side in (1,-1):
                    delta=r*.34*dist+(dist+.5*width)*p*side
                    look=centre[i]+p*.5*width*side
                    eye=centre[i]+delta
                    risk=0
                    for j in near:
                        if j==i:continue
                        a0=centre[j]-look;vec=eye-look
                        t=np.clip(np.dot(a0,vec)/(vec@vec),0,1)
                        obstruction=heights[j]-((1.-t)*h*.34+t*altitude)
                        if obstruction< -1.:continue
                        dd=np.linalg.norm(a0-t*vec)-np.linalg.norm(size[j])*.49
                        risk+=np.clip(1.-dd/5,0,1.4)*max(.2,obstruction+.5)
                    opt=d[i]*.00042+min(23.,risk)+abs(length-(42. if dist>23 else 6.))*.006
                    angle=math.degrees(math.atan2(-delta[0],-delta[1]))%360
                    pitch=math.degrees(math.atan2(.49*h-altitude,np.linalg.norm(delta)))
                    yield (opt,i,eye,altitude,angle,pitch)
        opt,i,eye,alt,angle,pitch=min(options(),key=lambda q:q[0])
        if opt>3.6:continue
        yield kind,eye,alt,angle,pitch,a[i],int(b[i]),opt

def main():
    rows=[];counts={}
    for key,e,n in [('Alton',471675,139330),('Basingstoke',463770,152160),('Winchester',448120,129540),
                    ('Newbury',447170,167340),('Abingdon',449730,197560),('Stroud',385000,205250),
                    ('Maidstone',576000,155200),('Rhyl',300900,381300)]:
        for kind,eye,alt,angle,pitch,q,source,opt in candidates(e,n):
            if counts.get(kind,0)>=5:continue
            counts[kind]=counts.get(kind,0)+1
            title=kind+key
            print(title,source,'at',*np.round(q[:2],1),'size',*np.round(q[3:5],1),round(float(opt),2))
            rows.append(f'{title} {eye[0]:.2f} {eye[1]:.2f} {alt:.2f} {angle:.2f} {pitch:.2f} 64 1496 201 {13.6 if angle>175 else 11.2}')
    file=__import__('pathlib').Path('atlas/elevations.txt')
    file.write_text(('\n'.join(rows))+'\n')
    print(counts)
if __name__=='__main__':main()
