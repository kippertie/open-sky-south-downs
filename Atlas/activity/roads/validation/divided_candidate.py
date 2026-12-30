#!/usr/bin/env python3
"""Draft an evidence-based local correction for paired one-way carriageways.

This is a read-only counterfactual. It estimates the effect of dividing the
input volume before applying the existing per-lane caps. It does not emit a
replacement timetable because a production implementation needs route-wide
pair detection and a rebake of the affected speeds, weights and peak rates.
"""

import argparse
import csv
import json
from pathlib import Path
import statistics
import struct

import numpy as np

from compare import CAP
from select import counterpart


def independently_paired(gates,reference):
    """One pair per verified, same-reference survey screen."""
    if not reference or len(gates)!=2:return False
    a,b=gates
    # The route georeferencing code independently enforces part ownership,
    # highway class, straight interior gates and absence of ramps.
    return (a['one'] and b['one'] and a['key']!=b['key'] and a['way']!=b['way']
            and a['way'] and b['way'] and reference in a['osm'] and reference in b['osm']
            and counterpart(a,b))


def divisor(one,known_divided,paired):
    return 2. if not one or known_divided or paired else 1.


def tables(path):
    header=struct.Struct('<8s10I')
    with path.open('rb') as stream:
        magic,*numbers=header.unpack(stream.read(header.size))
    if magic!=b'OSFLOW02':raise ValueError('Incorrect timetable version')
    rows,points,gates=numbers[:3],numbers[3:6],numbers[6:9]
    curves=np.memmap(path,dtype='<f4',mode='r',offset=header.size,shape=(4,24,7))
    offset=header.size+curves.nbytes
    line_dtype=np.dtype([('key','<u4'),('first','<u4'),('count','<u2'),('lanes','u1'),('group','u1'),
                          ('flags','<u2'),('stock','u1'),('mph','u1'),('peak','<f4'),('length','<f4'),('seconds','<f4'),('pitch','<f4')])
    lines=[]
    for i in range(3):
        lines.append(np.memmap(path,dtype=line_dtype,mode='r',offset=offset,shape=rows[i]))
        offset+=rows[i]*32+gates[i]*16+points[i]*4
    if offset!=path.stat().st_size:raise ValueError('Timetable section lengths do not match')
    return lines,np.max(curves[:,:,0],axis=1),np.cumsum([0,*gates])


def smooth(x):
    return max(0.,min(1.,x))**2*(3.-2.*max(0.,min(1.,x)))


def estimate(roads,volume,lines,profile,offset,gate,paired):
    part=gate['part']
    row=lines[part][gate['index']]
    if int(row['key'])!=gate['key']:raise ValueError('Route order differs from the screened gates')
    num=int(row['count'])
    at=max(0.,min(num-1.,gate['arc']*num/row['length']-.5))
    a=int(at);b=min(a+1,num-1);t=at-a
    current_div=divisor(bool(gate['one']),bool(gate['flags']&1),False)
    intended_div=divisor(bool(gate['one']),bool(gate['flags']&1),paired)
    j=int(offset[part])+int(row['first'])
    k=np.searchsorted(roads,[j+a,j+b])
    if list(roads[k])!=[j+a,j+b]:raise ValueError('A gate is not a road sample')
    counts=volume[k]
    curve_peak=profile[int(row['group'])]
    max_sustained=float(row['lanes'])*CAP[gate['kind']]*24./curve_peak
    def demand(d):
        left,right=np.minimum(max_sustained,counts/d)
        return float(left+(right-left)*t)
    fractions=np.asarray(((1.,0,0,0),(.54,.46,0,0),(.377,.352,.271,0),(.291,.274,.241,.194)))
    fractions=fractions[gate['lanes']-1]
    open=lambda num:(np.arange(4)<num).dot(fractions)
    lanes=open(gate['laneA'])*(1.-smooth(t))+open(gate['laneB'])*smooth(t)
    actual=gate['peak']*gate['weight']*24./curve_peak*lanes
    return actual,demand(current_div)*lanes,demand(intended_div)*lanes


def main(source,assets,output):
    stations=json.loads((output/'sites.json').read_bytes())['sites']
    compiled=np.load(source/'flow.npz')
    sites=np.load(source/'sites.npy',mmap_mode='r')
    rows=np.flatnonzero(sites['kind']<=8)
    lines,curve_peak,gates=tables(assets)
    data=[]
    for point in stations:
        group=point['gates']
        if point['kind'] not in ('A','B') or all(a['flags']&1 for a in group):continue
        allow=independently_paired(group,point['code'])
        if not allow:continue
        settings=(rows,compiled['volume'],lines,curve_peak,gates)
        results=np.sum([estimate(*settings,a,allow) for a in group],axis=0)
        original,reference,candidate=map(float,results)
        # Validate the calculation against the independently decoded bake.
        # The weight field is quantized to 16 bits.
        if abs(original-reference)>max(2.,original*.002):
            raise ValueError(f'Current-rate mirror differs at {point["site"]}: {original} vs {reference}')
        data.append(dict(site=point['site'],road=point['road'],region=point['region'],counted=point['quality']=='Counted',
                         dft=point['daily'][0],baked=round(original,2),candidate=round(candidate,2),
                         beforeRatio=round(original/point['daily'][0],4),afterRatio=round(candidate/point['daily'][0],4)))
    if not data:raise ValueError('No high confidence affected pair to evaluate')
    with (output/'paired-candidate.csv').open('w') as f:
        writer=csv.DictWriter(f,list(data[0]))
        writer.writeheader();writer.writerows(data)
    for quality,test in (('all',lambda a:True),('counted',lambda a:a['counted'])):
        items=[a for a in data if test(a)]
        if not items:continue
        before=[a['beforeRatio'] for a in items]
        after=[a['afterRatio'] for a in items]
        print(quality,len(items),'sites, median ratio',statistics.median(before),'→',statistics.median(after),
              ', unchanged within one point',sum(abs(x-y)<.01 for x,y in zip(before,after)))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('road_inputs',type=Path)
    p.add_argument('movement',type=Path)
    p.add_argument('output',type=Path)
    args=p.parse_args()
    main(args.road_inputs,args.movement,args.output)
