"""Reproducible event cameras. Output rows for ActivityViews."""
import json
import sys
from math import sin,cos,atan2,degrees,radians
venues = {v['town']: v for v in json.load(open(sys.argv[1]))['venues']}
def show(name,venue,yaw,dist,above,focus=1.1,lens=52,age=8.25,x=0,y=0):
    v = venues[venue]
    h=v['heading_rad']
    right=cos(h),-sin(h)
    forward=sin(h),cos(h)
    w,l=v['width'],v['length']
    if v['kind'] in {'lakeland','highland'}:
        x+=.105*w
        y-=.007*l
    elif v['tug']:
        x+=.058*w
        y+=.062*l
    e,n = 502000+v['x']+x*right[0]+y*forward[0],108000+v['y']+x*right[1]+y*forward[1]
    epoch=(v['utc'][0]-12)*3600+age
    if venue=='Bampton':epoch+=240
    else:
        # Find the same point on the schedule near early afternoon
        epoch+=max(0,int((3600-epoch)/286))*286 if not v['tug'] else max(0,int((3600-epoch)/3498))*3498
    print(name,round(e-sin(radians(yaw))*dist,3),round(n-cos(radians(yaw))*dist,3),above,yaw,round(-degrees(atan2(above,dist)),5),lens,1440,v['day'],12,'J',round(epoch,4),round(v['height']+focus+above,3))
show('Morris','Bampton',-101,9,2,1.05,47)
show('Bampton','Bampton',-130,42,28,1.2,50)
show('Games','Braemar',-18,95,28,1.1,59,1319)
show('Caber','Luss',41,14,3.4,2.77,48,10)
show('Toss','Luss',46,15,4,2.75,56,17.16,y=2)
show('Arena','Luss',42,101,47,1.25,54)
show('Wrestling','Grasmere',12,6.1,1.5,.92,34,4,.44,-4.21)
show('Grasmere','Grasmere',-31,90,37,1,56)
show('Pulley','Amport',5,19,4.6,.95,53)
show('Fete','Tilford',-111,73,32,.90,57)
show('Rope','Tilford',-86,13.7,2.62,.96,57)
show('Pipers','Ballater',19,11.2,3.25,1,61,23,14.45,22.65)
show('Dancers','Pitlochry',-55,12.8,3.02,1.2,53,15,0,-23.)
show('Cardiff','St Fagans',-86,38,24,1,59)
show('Village','Chiddingfold',153,50,22,1,60)
show('Highland','Aboyne',-123,68,35,1.3,57,67)
show('Backhold','Grasmere',80,6.1,1.42,.90,41,4,.44,-4.21)
show('MorrisGreen','Bampton',-37,6.4,2.4,1.,64,8)
show('MorrisLane','Bampton',53,6.1,2.4,1.,61,1)
show('Folk','Bampton',-31,26,17,1.,54,7)
show('Grips','Tilford',-91,6.1,1.7,1.,46,8.25,x=.18,y=3.8)
show('Stalls','St Fagans',12,32,18,1,53)
