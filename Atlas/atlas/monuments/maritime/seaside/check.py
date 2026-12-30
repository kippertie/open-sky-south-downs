"""Verify every selected pier, including towns outside the preview."""
from . import PUBLIC,EXCLUDE
from . import extract,pavilion,level
from .. import decks,connect,get_feature
from ...model import *
from ...region import verify
import argparse
def test(only=()):
    sites=extract.read()
    db=connect();d=decks.Evidence()
    m=Model();seen=set();report=[]
    for uid,key in PUBLIC.items():
        if uid in EXCLUDE or (only and key not in only):continue
        r=get_feature(db,uid)
        r.update(z=-.6,tidal=True,afloat=False)
        g=r['geometry']
        grid=decks.build(m,r,d,True)
        a=pavilion.fit(m,r,sites.get(uid,()),r['top'],grid,key)
        print(uid,key,round(r['top'],2),r['datum'],*a.values(),flush=True)
        assert uid not in seen and 0<r['top']<15
        seen.add(uid)
        report.append((key,a))
    d.close();db.close()
    folder=SRC/'study/strand'
    m.save(folder)
    print(verify(folder/'Index.bin'))
    print(len(seen),'piers',{k:sum(r[k]for _,r in report)for k in report[0][1]})
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('piers',nargs='*')
    test(p.parse_args().piers)
