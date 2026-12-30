#!/usr/bin/env python3
"""Draft timing factors for goods traffic using the independent ATC profiles.

This does not install a timetable. Each original all-vehicle hourly rate is
preserved. Within a representative road-class mix, the daily vehicle-class
marginals are preserved too. Local mixes and renderer substitutions can
respond differently, so verify actual passage classes before considering a
production change.
"""

import argparse
import json
from pathlib import Path

import numpy as np

from counter_clock import TYPES, parse

MODES=('cars','vans','rigid','articulated','buses','motorcycles')


def normalized(x,axis=None):
    return x/x.sum(axis=axis,keepdims=True)


def balance(hourly,daily,initial):
    # Alternately restore daily class totals and hourly all-vehicle
    # totals. The resulting shape is feasible for both constraints.
    z=initial.copy()
    for _ in range(200):
        z*=daily/z.sum(axis=0)
        z*=(hourly/z.sum(axis=1))[:,None]
        if np.max(np.abs(z.sum(axis=0)-daily))<3.e-13:return z
    raise ValueError('Could not balance the two reference distributions')


def candidate(pattern,observations,reference):
    official={k:normalized(v[:,:5].sum(axis=1)) for k,v in reference.items()}
    morning=np.ones(24,bool);morning[7:19]=False
    rows=[]
    for n,samples in enumerate((0,1,2,4)):
        h=normalized(pattern[n,:,0].astype(float))
        v=observations[observations[:,4]==samples,7:].sum(axis=0).astype(float)
        shares=normalized(v)
        before=balance(h,shares,h[:,None]*pattern[n,:,1:]*shares)
        target=normalized(before,axis=0)
        for j,key in ((1,TYPES[2]),(2,TYPES[3]),(3,TYPES[3])):
            # Keep a little of the surveyed local road-class pattern in
            # daylight, but let ATCs inform actual overnight operation.
            influence=np.where(morning,.85,.60)
            target[:,j]=normalized(target[:,j]*(1.-influence)+official[key]*influence)
        after=balance(h,shares,target*shares)
        corrected=after/(h[:,None]*shares)
        if np.any(corrected<=0) or corrected.sum(axis=1).max()>=25.:
            raise ValueError('Candidate factors violate the scheduler schema')
        rowname=('motorway','A-road','B-road','C/unclassified road')[n]
        metrics={}
        for j,name in enumerate(MODES):
            metrics[name]={}
            for matrix,key in ((before,'shipped'),(after,'alternative')):
                metrics[name][key+'Night00to06']=round(100*matrix[:6,j].sum()/shares[j],3)
                metrics[name][key+'Day07to19']=round(100*matrix[7:19,j].sum()/shares[j],3)
        rows.append(dict(name=rowname,allMotorRates=pattern[n,:,0].astype(float).tolist(),
                         factors=corrected.round(7).tolist(),classOrder=MODES,expected=metrics))
    return rows


def main(source,movement,output):
    reference=parse(output/'tra0308.ods','TRA0308')
    with movement.open('rb') as file:
        if file.read(8)!=b'OSFLOW02':raise ValueError('Wrong scheduler format')
        file.seek(48)
        pattern=np.frombuffer(file.read(4*24*7*4),dtype='<f4').reshape(4,24,7)
    counts=np.load(source/'dft.npz')['counts']
    report=candidate(pattern,counts,reference)
    (output/'clock-candidate.json').write_text(json.dumps(report,indent=2)+'\n')
    for row in report:
        for name in ('vans','rigid','articulated'):
            a=row['expected'][name]
            print(row['name'],name,'00–06',a['shippedNight00to06'],'→',a['alternativeNight00to06'],
                  '07–19',a['shippedDay07to19'],'→',a['alternativeDay07to19'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('road_inputs',type=Path)
    p.add_argument('movement',type=Path)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    main(a.road_inputs,a.movement,a.output)
