#!/usr/bin/env python3
"""Verify revised timetable semantics and compare the same passage screens."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib

import numpy as np

HEADER=struct.Struct('<8s10I')
LINE=np.dtype([('key','<u4'),('first','<u4'),('count','<u2'),('lanes','u1'),('group','u1'),
               ('flags','<u2'),('stock','u1'),('mph','u1'),('peak','<f4'),
               ('metres','<f4'),('seconds','<f4'),('spacing','<f4')])
SIGNAL=np.dtype([('weight','<u2'),('lanes','u1'),('flags','u1'),('van','<u2'),('rigid','<u2'),('artic','<u2'),
                 ('bus','<u2'),('bike','<u2'),('interval','<u2')])


def data(path):
    whole=np.memmap(path,dtype='u1',mode='r')
    h=HEADER.unpack_from(whole)
    if h[0]!=b'OSFLOW02' or zlib.crc32(whole[48:])!=h[-1]:raise ValueError('Invalid timetable or CRC')
    clock=np.frombuffer(whole,dtype='<f4',offset=48,count=4*24*7).reshape(4,24,7)
    sectors=[]
    origin=48+clock.nbytes
    for rows,vertices,signals in zip(h[1:4],h[4:7],h[7:10]):
        line=np.frombuffer(whole,dtype=LINE,count=rows,offset=origin)
        origin+=line.nbytes
        signal=np.frombuffer(whole,dtype=SIGNAL,count=signals,offset=origin)
        origin+=signal.nbytes
        time=np.frombuffer(whole,dtype='<f4',count=vertices,offset=origin)
        origin+=time.nbytes
        sectors.append((line,signal,time))
    if origin!=len(whole):raise ValueError('Unexpected section lengths')
    return h,clock,sectors


def verify_assets(first,second,points):
    original,hours,sectors=data(first)
    revised,clock,after=data(second)
    if original[:-1]!=revised[:-1]:raise ValueError('The route and timetable dimensions have changed')
    difference=np.abs(clock-hours).max(axis=(0,1))
    if np.any(difference[[0,2,5,6]]!=0.) or np.any(difference[[1,3,4]]<=0.):
        raise ValueError('Only car, rigid and articulated factors should change')
    result={}
    for i,((lines,signals,time),(l,g,t)) in enumerate(zip(sectors,after)):
        if not np.array_equal(time,t):raise ValueError('Node speed profile changed')
        for name in LINE.names:
            if name not in ('flags','peak') and not np.array_equal(lines[name],l[name]):
                raise ValueError(f'Route field {name} changed')
        for name in SIGNAL.names:
            if name!='weight' and not np.array_equal(signals[name],g[name]):
                raise ValueError(f'Signal field {name} changed')
        factors=np.bitwise_xor(lines['flags'],l['flags'])
        if (np.any(factors&65534) or np.any(factors[lines['group']>=4])
                or np.any(l['peak'][l['group']>=4]!=lines['peak'][lines['group']>=4])
                or np.any(l['peak']>lines['peak']+1.e-4)):
            raise ValueError('Unrelated route flags or peak rates changed')
        changed_signal=signals['weight']!=g['weight']
        considered=l['first']+l['count']
        group=np.searchsorted(considered,np.flatnonzero(changed_signal),side='right')
        if np.any(l['group'][group]>=4):raise ValueError('Non-road gate weight changed')
        result[('South Downs','XC','Atlas')[i]]=dict(peakRatesChanged=int(np.count_nonzero(l['peak']!=lines['peak'])),
                                                   modifiedWeights=int(np.count_nonzero(changed_signal)),
                                                   roadFlags=int(np.count_nonzero(factors)))
    # Check all nominal HGV class totals against the old clock, using
    # the same representative DfT daily shares as the corrected bake.
    x=np.load(points)['counts']
    for i,group in enumerate((0,1,2,4)):
        shares=x[x[:,4]==group,7:].sum(axis=0)
        def mix(curve):
            q=curve[i,:,1:]*shares
            return (q/q.sum(axis=1,keepdims=True))*curve[i,:,0:1]/24.
        a,b=mix(hours),mix(clock)
        if not np.allclose(a.sum(axis=0),b.sum(axis=0),atol=1.e-7):
            raise ValueError('The nominal daily vehicle totals have changed')
        if b[:6,2:4].sum()<=a[:6,2:4].sum() or b[7:19,2:4].sum()>=a[7:19,2:4].sum():
            raise ValueError('The intended HGV move into night hours is absent')
    with second.open('rb') as file:
        checksum=hashlib.file_digest(file,'sha256').hexdigest()
    return dict(baselineCRC=original[-1],revisedCRC=revised[-1],routeChanges=result,revisedSHA256=checksum)


def compare(baseline,revised):
    old={r['site']:r for r in json.loads((baseline/'daily.json').read_bytes())}
    new={r['site']:r for r in json.loads((revised/'daily.json').read_bytes())}
    pairs=[(a,b) for site,a in old.items() if (b:=new.get(site)) and ('Paired A/B carriageways with a single lane' in a['diagnostics']
           or a['match']=='paired not marked divided')]
    checked={r['site'] for r in json.loads((baseline/'sites.json').read_bytes())['sites'] if
             r['kind'] in ('A','B') and len(r['gates'])==2 and any(not g['flags']&1 for g in r['gates']) and
             all(g['way'] and r['code'] and r['code'] in g['osm'] for g in r['gates'])}
    verified=[(a,b) for a,b in pairs if a['site'] in checked and abs(a['expectedBaked']-b['expectedBaked'])>1.]
    assert len(verified)>=7
    a=[v['ratio'] for v,_ in verified];b=[w['ratio'] for _,w in verified]
    if np.median(a)<1.75 or not .90<np.median(b)<1.10:
        raise ValueError('Verified road-pair rates did not converge')
    return dict(changedPairs=[dict(site=a['site'],road=a['road'],dft=a['reference'],
                                   base=a['simulated'],revised=b['simulated'],baseRatio=a['ratio'],revisedRatio=b['ratio'])
                              for a,b in verified],pairedRatio=[round(float(np.median(a)),4),round(float(np.median(b)),4)])


def main(args):
    file='Activity/Movements.bin'
    facts=verify_assets(args.current/file,args.stage/file,args.points)
    facts['sameMarkings']=(args.current/'Activity/Carriageways.bin').read_bytes()==(args.stage/'Activity/Carriageways.bin').read_bytes()
    if not facts['sameMarkings']:raise ValueError('Road markings should not change')
    if args.baseline and args.revised:facts.update(compare(args.baseline,args.revised))
    print(json.dumps(facts,indent=2))
    args.output.write_text(json.dumps(facts,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('current',type=Path)
    p.add_argument('stage',type=Path)
    p.add_argument('points',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--baseline',type=Path)
    p.add_argument('--revised',type=Path)
    main(p.parse_args())
