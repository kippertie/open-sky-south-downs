"""Refine the OS generalised boxes with the measured 1 m elevation outlines.
X/Y local metres, frontage, depth, rotation from east in degrees, roof peak.
The negative local y edge is the entrance, plus role and appearance index.
"""
from pathlib import Path
import numpy as np,sys
root,target=map(Path,sys.argv[1:3])
fits=np.loadtxt(root/'Hangars.tsv')
# Kind numbers: operations 0, truss shed 1, club 2, arched hangar 3,
# deep maintenance bays 4, light hangars and private trailer sheds 5.
out=[]
for i,(x,y,l,b,t,h) in enumerate(fits,1):
    if i in (12,29,35):continue
    kind=1 if i in (1,4,9,10,11,13,14,22,32,44) else 2 if i in (15,16) else 5 if i in (18,19,40,41,42) else 0
    a=t*180/np.pi
    if np.cos(t)<0:a+=180
    if i in (4,6):a+=180
    if i in (20,21):h=3.15 # roofs hidden under leaf cover
    if i in (40,41,42):l,b=b,l;a-=90
    if i==44:l,b=b,l;a-=90
    if i==4:h=12
    out.append((x,y,l,b,a,h,kind,i))
out.extend([
 # The main T-shaped glider hangar and the narrower projecting bay.
 (-34437,35806.5,73,36.8,4.23,8.1,3,12),
 (-34437,35773,14.3,29,4.23,6.85,1,47),
 # South maintenance footprint. Keep the indentations where the aircraft park.
 (-34806,35230,44.8,52.5,198.2,14.2,4,29),
 (-34763,35223,43.2,91.3,198.2,16.2,4,48),
 (-34702,35177,52.6,55.7,18.2,16.25,4,49),
 (-34736,35267,28.8,21,18.2,8.24,1,50),
 (-34707,35278,20,36,18.2,6.78,1,35),
 (-34672,35286,26,36.6,24.2,6.66,1,51),
 # Parham's long western shed and buildings by the foot of the field.
 (5012,6861,100.7,15.2,130.6,4.29,3,52),
 (5382,6710,16.24,26.92,166.2,4.23,2,53),
 (5395.4,6699,15.2,14.7,166.2,4.04,1,54),
 (5359,6708,11.2,8.48,168.,3.1,0,55),
 # Ringmer looking down the grass field.
 (46297.6,6367.1,53.8,21.4,27.4,4.75,3,56),
 (46238.9,6349.1,29.3,13.6,29.5,3.7,2,57)
])
rows=sorted(out,key=lambda a:a[-1])
np.savetxt(target/'ClubHouses.tsv',rows,fmt='%.2f %.2f %.2f %.2f %.3f %.2f %d %d')
print(len(rows),'measured or fitted buildings')
