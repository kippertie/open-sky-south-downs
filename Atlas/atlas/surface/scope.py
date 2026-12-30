"""Select 3 km detail panels. Only the final coverage goes into the app."""
from ..terrain import SRC,full,name
import numpy as np,cv2
from collections import Counter
def score():
    q=np.load(SRC/'priority/interest.npz')
    # Densely used flight corridors, accessible sight lines, all the
    # specified ridges and a generous radius around each soaring site.
    rank=np.maximum(q['low'],.78*q['high']+.13*np.minimum(1,q['traffic']*.135))
    rank=np.maximum(rank,.96-.027*np.maximum(0.,q['near']-4.4))
    rank=np.maximum(rank,.972-.063*np.maximum(0.,q['edge']-2.6))
    rank[q['belt']>0]=1.
    rank=np.maximum(cv2.GaussianBlur(rank,(7,7),1.14),rank)
    return rank
def weights(x,y,rank):
    i=(x-64000)//600;j=(y+4200)//600
    pieces=rank[j:j+20,i:i+20].reshape(4,5,4,5).transpose(0,2,1,3).reshape(16,25)
    return (.35*pieces.mean(1)+.65*pieces.max(1)).round(4)
def plan(cutoff,second):
    rank=score();out={}
    for x,y in full:
        z=weights(x,y,rank)
        out[(x,y)]=np.where(z>=cutoff,1,np.where(z>=second,2,3)).tolist()
    return out
if __name__=='__main__':
    a=score()
    z=np.hstack([weights(x,y,a)for x,y in full])
    for v in (.45,.5,.55,.58,.6,.62,.64,.66,.68,.7,.74,.78,.84,.88,.92):
        print(v,(z>=v).sum()*9,'km2 incl sea')
