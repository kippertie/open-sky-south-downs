"""Quantify changes between matched in-engine views in the local proof bank."""
from pathlib import Path
from .terrain import SRC
import numpy as np,cv2,sys
def compare(a,b):
    f=SRC.parent/'inspect'
    def frame(p):
        q=cv2.imread(str(p))
        assert q is not None,p
        return cv2.cvtColor(q,cv2.COLOR_BGR2GRAY).astype('f4')
    for n in sorted((f/a).glob('*.ppm')):
        p=f/b/n.name
        if not p.is_file():continue
        x,y=frame(n),frame(p)
        d=np.abs(x-y)
        def contrast(a):
            return np.abs(a-cv2.GaussianBlur(a,(7,7),1.21)).mean()
        print(n.stem,round(float(d.mean()),3),round(100*float((d>4).mean()),1),
              round(float(contrast(x)),2), round(float(contrast(y)),2))
if __name__=='__main__':compare(*sys.argv[1:])
