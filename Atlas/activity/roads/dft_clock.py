"""Use DfT automatic-counter timing to extend the HGV calendar through the night."""

from datetime import date, timedelta
from collections import Counter
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np

REFERENCE=Path(__file__).with_name('heavy-vehicle-clock-2025.json')
TRA0308='https://assets.publishing.service.gov.uk/media/6a0b7ea0fcae986635db9142/tra0308-traffic-distribution-by-time-of-day-and-selected-vehicle-type.ods'


def extract(path,output):
    from validation.counter_clock import parse
    table=parse(path,'TRA0308')['Heavy Goods Vehicles']
    days=Counter((date(2025,1,1)+timedelta(days=d)).weekday() for d in range(365))
    weekday=table[:,:5]@np.asarray([days[d] for d in range(5)])
    output.write_text(json.dumps(dict(year=2025,table='TRA0308',source=TRA0308,
        licence='https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/',
        inputSha256=hashlib.sha256(path.read_bytes()).hexdigest(),hours=(weekday/weekday.sum()).round(10).tolist()),
        indent=2)+'\n')


def rescale(initial,rows,columns):
    """Preserve hourly traffic and the nominal daily amounts of the three classes."""
    a=initial.copy()
    for _ in range(150):
        a*=columns/a.sum(axis=0)
        a*=rows[:,None]/a.sum(axis=1)[:,None]
        if np.max(np.abs(a.sum(axis=0)-columns))<3.e-13:return a
    raise ValueError('Could not preserve the daily HGV and car mix')


def heavy_hours(original,sample,reference=REFERENCE):
    """Correct rigid and articulated timing while total flows stay exact.

    This changes the hourly odds of cars and HGVs. The other vehicles
    retain their existing timing factors. Road-specific 07–19 observations
    still influence the HGV profile. TRA0308 supplies the overnight shape.
    """
    data=json.loads(reference.read_bytes())
    official=np.asarray(data['hours'],dtype='f8')
    if data['year']!=2025 or data['table']!='TRA0308' or official.shape!=(24,) or np.any(official<=0.):
        raise ValueError('Missing the 2025 DfT automatic-counter profile')
    official/=official.sum()
    corrected=original.astype('f8',copy=True)
    level=np.full(24,.86)
    level[7:19]=.62
    adjusted=(0,2,3)  # Cars, rigid HGVs and articulated HGVs.
    for n,cls in enumerate((0,1,2,4)):
        daily=sample[sample[:,4]==cls,7:].sum(axis=0).astype('f8')
        shares=daily/daily.sum()
        flow=original[n,:,0].astype('f8')/24.
        weight=original[n,:,1:].astype('f8')*shares
        total_odds=weight.sum(axis=1)
        before=flow[:,None]*weight/total_odds[:,None]
        group=before[:,adjusted]
        columns=group.sum(axis=0)
        ceiling=group.sum(axis=1)
        target=np.zeros_like(group)
        for j in (1,2):
            relax=(1.-level)*group[:,j]/columns[j]+level*official
            target[:,j]=relax/relax.sum()*columns[j]
        # Cars share the affected allocation. Leave large enough positive
        # support even in the quietest hours before balancing the totals.
        target[:,0]=np.maximum(.085*ceiling,ceiling-target[:,1:].sum(axis=1))
        fitted=rescale(target,ceiling,columns)
        for j,kind in enumerate(adjusted):
            corrected[n,:,kind+1]=fitted[:,j]*total_odds/(flow*shares[kind])
    if np.any(corrected<=0.) or np.any(corrected[...,1:].sum(axis=2)>=25.):
        raise ValueError('The revised clock exceeds the timetable limits')
    return corrected.astype('<f4')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('ods',type=Path)
    p.add_argument('output',type=Path)
    args=p.parse_args()
    extract(args.ods,args.output)
