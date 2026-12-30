"""Reshoot registered viewpoints before/after a hut or chalet pass."""
from .survey import *
from math import degrees,atan2

def views(items):
    spots=[('Hove',527456,104492),('HoveLagoon',527038,104541),
           ('HovePier',529152,104264),('Mudeford',411677,91214),
           ('Avon',411924,91236),('Southbourne',408140,90500),
           ('Broad',403465,83345),('Selsey',492429,98579),
           ('Bognor',495221,99471),('HillHead',455303,101500),
           ('Frinton',624042,220005),('Walton',625754,221366),
           ('Torbay',289643,57408),('Lyme',333684,91565),('Gower',260630,187400)]
    cams=[]
    for i,(label,x,y)in enumerate(spots):
        q=min(items,key=lambda v:(v.x-x)**2+(v.y-y)**2)
        for near,run,ang,agl in [(False,77.,.77,24.),(True,20.,.62,5.6)]:
            r=q.r+(-1 if i%2 else 1)*ang
            p=q.x+sin(r)*run,q.y-cos(r)*run
            cams.append((label+('Near'if near else ''),p,r,run,agl,q,i))
    data=evaluate([p for _,p,*_ in cams])
    for (name,(x,y),a,d,h,q,i),r in zip(cams,data):
        pitch=degrees(atan2(q.deck+1.4-(max(0.,r['z'])+h),d))
        print(f'{name} {x:.2f} {y:.2f} {h:.2f} {(-degrees(a))%360:.2f} {max(-45.,min(7.,pitch)):.2f} 65 1680 {177+i} {14.38 if i%3 else 10.83}')
if __name__=='__main__':views([Hut(**r)for r in json.loads((SRC/'roofs/holiday/fronts.json').read_bytes())])
