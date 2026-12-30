"""Cross-check survey levels, seas and major structures at seaside piers."""
from . import PIERS,PUBLIC,EXCLUDE
from .. import soundings,decks
from ...model import *
from collections import Counter
import cv2
def keymap():
    return {uid:k for uid,k in PUBLIC.items()if uid not in EXCLUDE}
def modes(z,step=.25,limit=4):
    v=np.round(z/step).astype('i4')
    return ' '.join(str(k*step)+'x'+str(n)for k,n in Counter(v.tolist()).most_common(limit))
def main():
    public=keymap()
    boats,piers=soundings.ready()
    obs=decks.Evidence()
    print('Water',len(piers))
    for which,zone in [('Cowes',(450106,94900)),('Portsmouth',(462116,99200)),('Lymington',(433450,94610)),('Swanage',(404000,79000))]:
        picks=[r for r in piers if abs(r['easting']-zone[0])<400 and abs(r['northing']-zone[1])<380]
        print(which,'piers',len(picks),'z',modes(np.array([r['z']for r in picks])))
        print('type',Counter((r['kind'],r['water_kind'],r['tidal'],r['afloat'])for r in picks).most_common(7))
        for r in sorted(picks,key=lambda r:r['geometry'].area,reverse=True)[:3]:
            g=r['geometry'];swath=obs.surface(g)if g.area>350 else None
            h,basis=decks.level(r,swath)
            print(r['uid'],r['kind'],r['afloat'],r['water_kind'],round(g.area),round(r['z'],2),round(h,2),basis)
    seen=set()
    for r in piers:
        uid=r['uid']
        if uid not in public:continue
        seen.add(uid)
        g=r['geometry'];swath=obs.surface(g)
        h,basis=decks.level(r,swath)
        a='-'
        if swath is not None:
            x,y,H=swath
            z=H[np.isfinite(H)]
            if len(z):a=modes(z)+' top '+str(round(float(np.quantile(z,.98)),1))
        print(public[uid],uid,r['geometry_role'],round(g.area),r['afloat'],r['water_kind'],round(r['z'],2),round(h,2),basis,a)
    print('Not ready',sorted(set(public)-seen))
    obs.close()
if __name__=='__main__':main()
