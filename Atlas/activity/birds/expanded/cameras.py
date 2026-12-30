"""Cameras relative to actual timed birds. Follow.cpp supplies only simulated tracks."""
import sys,csv,json,math
from pathlib import Path
from typing import NamedTuple

class Shot(NamedTuple):
    take:str
    frame:int=360
    angle:float=-87
    distance:float=3.2
    height:float=.51
    lens:float=.179
    advance:float=.0
    raise_aim:float=.0
    pixels:int=1440

def view(key,pose,s):
    f=pose['east'],pose['north'],pose['height']
    r=pose['span']
    h=math.atan2(pose['ve'],pose['vn'])
    ang=h+math.radians(s.angle)
    a=r*s.advance
    aim=(f[0]+math.sin(h)*a,f[1]+math.cos(h)*a,f[2]+s.raise_aim*r)
    dist=max(2.3,s.distance*r)
    x=aim[0]+dist*math.sin(ang)
    y=aim[1]+dist*math.cos(ang)
    z=aim[2]+s.height*r
    yaw=math.degrees(math.atan2(aim[0]-x,aim[1]-y))
    pitch=-math.degrees(math.atan2(z-aim[2],dist))
    fov=2*math.degrees(math.atan(s.lens*r*s.distance/dist))
    return f"{key} {x+502000:.4f} {y+108000:.4f} 25 {yaw:.5f} {pitch:.5f} {fov:.5f} {s.pixels} {pose['ordinal']:.0f} 12 B {pose['t']:.10f} {z:.5f}"

def read(src):
    with Path(src).open()as f:
        return {(row['take'],int(row['frame'])):{k:float(v)for k,v in row.items()if k!='take'} for row in csv.DictReader(f)}

if __name__=='__main__':
    tracks=read(sys.argv[1])
    for key,value in json.loads(Path(sys.argv[2]).read_bytes()).items():
        p=Shot(*value)
        print(view(key,tracks[p.take,p.frame],p))
