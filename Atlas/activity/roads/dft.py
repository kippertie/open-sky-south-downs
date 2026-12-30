"""Use 2025 DfT volumes and observed 07–19 local-hour distributions.
Contains public sector information licensed under the Open Government Licence
v3.0. Department for Transport road traffic statistics, 2025.
https://roadtraffic.dft.gov.uk/downloads
"""
import io,csv,zipfile,json,sys,collections
from pathlib import Path
import numpy as np
from routes import C
from survey import road_code
def rows(k):
    with zipfile.ZipFile(C/('dft_traffic_counts_'+k+'.zip')) as z:
        with z.open(z.namelist()[0]) as f:
            it=csv.reader(io.TextIOWrapper(f,encoding='utf-8-sig'))
            columns=next(it)
            year=columns.index('year')
            for row in it:
                if row[year]=='2025':yield row
def vehicles(r):
    # All, car, van, rigid, articulated, bus, motorcycle.
    v=[int(a or '0') for a in r[-12:]]
    return [v[-1],v[1],v[3],sum(v[4:7]),sum(v[7:10]),v[2],v[0]]
def process():
    d={}
    keys=collections.Counter()
    group={'TM':0,'PM':0,'TA':1,'PA':1,'MB':2,'MC':3,'MU':4}
    for p in rows('aadf'):
        site=int(p[0]);cat=p[9]
        keys[cat]+=1
        ref=road_code(p[8])
        vals=vehicles(p)
        if not vals[0] or not p[13] or not p[14]:continue
        d[site]=[site,int(p[13]),int(p[14]),ref,group.get(cat,4),int(p[19]=='Counted'),*vals]
    print('Count categories',keys,'valid links and samples',len(d),flush=True)
    raw=collections.defaultdict(lambda:np.zeros((12,7),'i8'))
    for p in rows('raw_counts'):
        i=int(p[0]);h=int(p[4])
        if i not in d or h<7 or h>=19:continue
        raw[i,p[3]][h-7]+=vehicles(p)
    hours=np.zeros((5,12,7))
    census=np.zeros((5,7));n=np.zeros(5,int);series=collections.Counter()
    for (i,day),totals in raw.items():
        count=d[i]
        group=count[4]
        if totals[:,0].sum()<=0 or np.count_nonzero(totals[:,0])<4:continue
        ratio=totals[:,0].sum()/count[6]
        if not .2<ratio<1.6:continue
        hours[group]+=totals
        census[group]+=count[6:];n[group]+=1
        series[day[5:7]]+=1
    hourly=hours/np.maximum(1,census[:,None,:])
    print('Measured days',n,series,flush=True)
    a=np.array(list(d.values()),dtype='i4')
    for g in range(5):
        val=a[a[:,4]==g]
        if not len(val):continue
        print('Class',g,len(val),'counted',int(val[:,5].sum()),'volume',np.round(np.percentile(val[:,6],[5,25,50,75,95])).astype(int),'vehicles %',np.round(val[:,6:].sum(axis=0)*100/val[:,6].sum(),2),'day %',np.round(100*hourly[g,:,0],2),flush=True)
    print('Counted',a[:,5].sum(),'estimated',len(a)-a[:,5].sum(),'raw day profiles',n.sum(),flush=True)
    np.savez(C/'dft.npz',counts=a,hours=hourly,census=census,days=n,volume=hours)
    (C/'dft.json').write_text(json.dumps(dict(stations=len(a),surveyed=int(a[:,5].sum()),days=int(n.sum()))))
if __name__=='__main__':process()
