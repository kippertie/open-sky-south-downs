"""Inspect the actual binary roof plans and the envelopes they replace."""
from .pack import ROOT,DEST,name,record,header
import numpy as np,cv2,shapely as sh,struct,os
from .masses import Bay
from .outline import survey
from bake.maps import axes
from bake.roofplans import plans
def view(x,y,dst=DEST):
    raw=(dst/(name(x,y)+'.roof')).read_bytes()
    pos=header.size
    sig,a,b,*sizes=header.unpack_from(raw)
    assert sig==b'OSHOME01' and a==x and b==y
    for i,size in enumerate(sizes):
        for m in record.iter_unpack(memoryview(raw)[pos:pos+size]):
            u,v,ang,l,w,use,flag,plate,rise,wall,top,shape,fam,kind=m
            yield Bay(x+i%20*600+u*.01,y+i//20*600+v*.01,ang*.0001,l*.01,w*.01,use,flag,fam,(kind,0,0,0,shape,wall,top),plate,rise)
        pos+=size
    assert pos==len(raw)
def original(x,y):
    g=survey(x,y)
    seq=plans(g,x,y,axes)
    for i,b in seq.items():
        for u,v,ang,l,w,use in struct.iter_unpack('<HHhHHB',b):
            yield Bay(x+i%20*600+u*.01,y+i//20*600+v*.01,ang*.0001,l*.01,w*.01,use,0,0,(0,)*7)
def compare():
    import sys
    x=388000;y=79800
    for label,seq in [('old',original(x,y)),('new',view(x,y,ROOT/'stage/Houses'))]:
        crop=[p for p in seq if 395895<=p.x<396275 and 81780<=p.y<82130]
        print(label,len(crop),'over 24 m domestic',sum(p.use in (0,7)and p.l>=24 and p.w<14 for p in crop),'over 24 m any',sum(p.l>=24 for p in crop))
        if label=='new':
            for t in crop:
                if t.l<21:continue
                print(*map(round,(t.x,t.y,t.l,t.w,t.angle*57.296)),t.use,t.flags,t.meta[0],t.h,t.rise)
if __name__=='__main__':compare()
