"""A duplicated centreline cannot darken the footpath. A field crossing
must not turn into a headland. Check partial coverage and page joins."""
import numpy as np
from .walks import imprint
from .render import bank_distance

def check():
    road=np.zeros((101,101),'u1')
    survey=np.ones_like(road)
    lane=road.copy();lane[50]=1
    assert bank_distance(survey,road,lane,1)[50,50]==42
    lane[50]=8
    assert bank_distance(survey,road,lane,1)[50,50]==0
    for m in (1,2,3):
        a=[[.4,63.7,129.6,142.8,21,128,14,0],
           [129.6,142.8,247,103,21,128,14,2],
           [56,13,159,51,23,0,32,209],
           [51,28,114,145,14,0,12,37],
           [127,23,135,143,22,2,12,187]]
        w=imprint(240//m,m,a)
        assert np.array_equal(imprint(240//m,m,a+a[::-1]),w)
        assert np.array_equal(imprint(240//m,m,a[::-1]),w)
        a=np.array(a)
        a[:,[0,2]]-=90
        b=imprint(240//m,m,a)
        assert np.array_equal(b[:,:150//m],w[:,90//m:])
        assert {0,4,7,9,11}==set(np.unique(w&15))
        total=[]
        for size in (8,14,24,36):
            a=imprint(240//m,m,[[0,60.6,240,60.6,21,0,size,13]])
            phase=imprint(240//m,m,[[0,60.6,240,60.6,21,64,size,13]])
            strength=lambda v: ((v>>4)&255).sum()*m*m/255/240
            assert strength(phase)<strength(a)
            total.append(round(float(strength(a)),2))
        assert min(total)>0 and sorted(set(total))==total
        print(m,'m. Widths after filtering',total)
if __name__=='__main__':check()
