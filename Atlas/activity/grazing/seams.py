"""Count cross-block neighbours that the independent 6 km checks cannot see."""
import sys,json
from pathlib import Path
from scipy.spatial import cKDTree
from validate import File,families,space
import numpy as np
def check(path):
    f=File(path); w=f.w
    counts=np.diff(f.offset)
    pages=np.flatnonzero(counts)
    edge=pages[((pages%10==0)|(pages%10==9)|((pages//w)%10==0)|((pages//w)%10==9))]
    groups=[]; border=600000;tested=0
    for batch in np.array_split(edge,32):
        lo=f.offset[batch].astype(int);hi=f.offset[batch+1].astype(int)
        series=np.repeat(batch,hi-lo)
        idx=np.arange(len(series))+np.repeat(lo-np.r_[0,(hi-lo).cumsum()[:-1]],hi-lo)
        x=series%w*60000+f.points['x'][idx]
        y=series//w*60000+f.points['y'][idx]
        room=np.minimum(np.abs((x+300000)%600000-300000),np.abs((y+300000)%600000-300000))
        border=min(border,int(room.min(initial=600000)));tested+=len(room)
        q=room<=1700
        groups.append(np.column_stack((x[q],y[q],families[f.points['coat'][idx[q]]&31])))
    agents=np.concatenate(groups)
    points=agents[:,:2]
    i,j=cKDTree(points).query_pairs(1700,output_type='ndarray').T
    choose=np.any(points[i]//600000!=points[j]//600000,axis=1)
    i,j=i[choose],j[choose]
    d=np.linalg.norm(points[i]-points[j],axis=1)
    matrix=np.zeros((6,6),int)
    np.add.at(matrix,(agents[i,2],agents[j,2]),1)
    assert np.all(d>=space[agents[i,2]]+space[agents[j,2]])
    r={'examined':tested,'min_edge_cm':border,'within_17m':len(points),'closest_cm_within_17m':int(np.floor(d.min(initial=1701))),
       'nearby':len(i),'other_family':int(np.sum(matrix)-np.trace(matrix)),'counts':matrix.tolist()}
    print(r);path.with_suffix('.seams.json').write_text(json.dumps(r,indent=1)+'\n')
if __name__=='__main__':check(Path(sys.argv[1]))
