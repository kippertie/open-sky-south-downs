"""Compile independent harbour and moored vessel supplement."""
import argparse,json,sys,time
from collections import Counter
from . import soundings,decks,craft
from ..model import Model,SRC
from ..region import verify
from .. import sample
OUT=SRC/'monuments/fleet'
from .seaside import PUBLIC,extract,pavilion
def exclusions(out,notes,sites):
    # Some entire promenades are tagged as historic buildings. Keep the
    # measured on-deck structures and omit the obsolete single extrusion.
    remove=set(notes)
    for uid in notes:
        remove.update(v['uid']for v in sites.get(uid,())if v['kind']not in ('walk','rail','road'))
    (out/'exclude.json').write_text(json.dumps(sorted(remove),indent=1))
def bake(again=False,final=False,small=False):
    vessels,piers=soundings.ready(again,final)
    a=Model();stat=Counter();notes={}
    t=time.monotonic()
    if small:
        def inside(r):return 380000<r['easting']<575000 and 60000<r['northing']<114000 or r['uid']in PUBLIC
        vessels=[r for r in vessels if inside(r)];piers=[r for r in piers if inside(r)]
    for v in vessels:stat[craft.build(a,v)]+=1
    print('Hulls',len(vessels),stat,a.tris,round(time.monotonic()-t,1),flush=True)
    obs=decks.Evidence();sites=extract.read()
    for i,r in enumerate(piers):
        public=r['uid']in PUBLIC
        try:
            starts=list(a.tris)
            grid=decks.build(a,r,obs,public)
            stat[r['kind']]+=1
            if r['datum']=='mode':stat['deck_modes']+=1
            if public:
                details=pavilion.fit(a,r,sites.get(r['uid'],[]),r['top'],grid,PUBLIC[r['uid']])
                stat.update(details)
                n=notes[r['uid']]=dict(key=PUBLIC[r['uid']],features=details,x=r['easting'],y=r['northing'],water=r['z'],
                    top=r['top'],basis=r['datum'],samples=int(decks.np.isfinite(grid[2]).sum())if grid is not None else 0)
                print(r['uid'],n,flush=True)
            if i%2000==1999:print('Waterfront',i+1,len(piers),a.tris,round(time.monotonic()-t,1),flush=True)
        except Exception:
            print('unexpected geometry',r['id'],r['uid'],r['geometry_role'],r['geometry'].bounds)
            raise
    obs.close()
    out=OUT if not small else OUT/'pilot'
    a.save(out)
    exclusions(out,notes,sites)
    check=verify(out/'Index.bin')
    print(check)
    (out/'audit.json').write_text(json.dumps(dict(vessels=len(vessels),works=len(piers),
        kinds=stat,public=notes,summary=check,final=final),indent=1,default=float))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--measure',action='store_true')
    p.add_argument('--final',action='store_true');p.add_argument('--small',action='store_true')
    a=p.parse_args();bake(a.measure or a.final,a.final,a.small)

