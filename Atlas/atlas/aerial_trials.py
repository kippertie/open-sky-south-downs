"""Controlled visual comparison of priority and blanket aerial layers."""
from .surface.render import render
from .surface.format import entry,PACK,HEADER
from .terrain import SRC,HOME,name
from .surface.scope import plan
from .preview_surface import stage
import json,os,math
import rasterio as rio
areas=[('Fen',448000,319800,12),('East',628000,307800,10),
       ('Western',184000,823800,10),('Forest',244000,895800,4),
       ('Central',316000,667800,1),('Town',388000,391800,5),
       ('Aberdeen',364000,811800,7),('Reservoir',508000,175800,6)]
def main():
    path=SRC/'study'/'aerial-samples/blanket'
    path.mkdir(parents=True,exist_ok=True)
    paired=plan(.36,.27)
    positions=[]
    for tag,x,y,i in areas:
        assert paired[x,y][i]!=1
        conf=name(x,y)+'.pan'
        with (PACK/'Surface'/conf).open('rb')as f:
            _,e,n,*sizes=HEADER.unpack(f.read(HEADER.size))
            assert (x,y)==(e,n) and sizes[i+4]==0
        u=x+(i%4)*3000+1500;v=y+(i//4)*3000+1500
        for label,h,az,pitch,d in [('Wide',1340,34,-43,1550),('Base',747,155,-31,1080),('Turn',405,268,-24,900)]:
            a=math.radians(az)
            positions.append(f'{tag}{label} {u-d*math.sin(a):.1f} {v-d*math.cos(a):.1f} {h} {az} {pitch} 70 1592 202 13.54')
    (HOME/'atlas/aerial_trials.txt').write_text('\n'.join(positions)+'\n')
    for tag,x,y,i in areas:
        conf=name(x,y)+'.pan'
        if not(path/conf).is_file():
            with rio.Env(GDAL_CACHEMAX=125<<20):
                print(tag,render(x,y,path,[1]*16),flush=True)
        assert entry(path/conf,True)[2]&(1<<(4+i))
    stage('blanket','blanket')
if __name__=='__main__':main()
