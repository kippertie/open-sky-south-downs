"""Match field shapes to one supported crop class; avoid visible CROME cells."""
import numpy as np, cv2
from .crops.parcels import classify
def refine(farms,tags):
    label,trust=classify(farms.geometries)
    kind=tags>>5
    use=((kind>=2)&(kind<=5))&(trust>=58)
    crop=np.zeros(len(label),dtype='u1')
    crop[use]=label[use]
    # Preserve specific, mapped orchards, mown strips, meadows and yards.
    # A grain or cut-grain tag controls tramlines in the same bearing as
    # the uncut geometry. Keep a late-harvest mix on measured cereals.
    arable=(crop>=1)&(crop<=10)
    kind[arable&(kind!=4)]=3
    kind[(crop==4)|(crop==7)]=3
    kind[(crop==5)|(crop==6)|(crop==9)|(crop==13)]=4
    kind[(crop==11)|(crop==12)|(crop==14)]=2
    kind[(crop==12)&((tags%5)==0)]=5
    kind[crop==8]=7
    kind[(crop==15)&(trust>105)]=6
    tags[:]=kind*32+(tags&31)
    return crop
def tint(photo,colors,code):
    # Small, shared colour corrections only. Field texture, moisture and
    # harvesting remain observations rather than categorical flat fills.
    if not colors.any():return
    lut=np.array([[0,0,0],[5,2,-3],[4,1,-2],[4,4,-1],[-4,3,-2],
        [-1,-1,0],[1,2,0],[-3,2,1],[-6,-3,-4],[1,2,-1],[1,1,-1],
        [-3,2,0],[-3,3,-1],[5,-1,-2],[2,-2,2],[-5,-3,-4],[0,0,0],[0,0,0]],'f4')
    shade=lut[colors];shade[code==0]=0
    photo+=cv2.resize(shade,(photo.shape[1],photo.shape[0]),interpolation=cv2.INTER_AREA)
