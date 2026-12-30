#!/usr/bin/env python3
"""Summarize the independent passage probes against DfT point and hour data."""

import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import statistics as stat

import numpy as np

VEHICLES=('cars','vans','rigid','artic','buses','motorcycles','undetermined')
GROUPS=(('car','estate','suv','police'),('van',),('rigid',),('artic',),('bus','coach','double'),
        ('motorcycle',),('delivery','pickup','ambulance','fire'))
CAP=[0,2080,1900,1670,1480,1320,1130,820,410]
NS=('N','E','S','W')
COLUMNS=['site','road','region','quality','bucket','match','reference','simulated','ratio','expectedBaked','laneLoss','cap','ownership','sample']


def percentile(features,q):
    return round(float(np.percentile(features,q)),4) if features else None


def r(v,digits=3):
    return round(float(v),digits)


def compass(dx,dy):
    if abs(dx)>abs(dy)*1.2:return 'E' if dx>0 else 'W'
    if abs(dy)>abs(dx)*1.2:return 'N' if dy>0 else 'S'
    return None


def index_actual(source,sites):
    observed={}
    for site in sites.values():
        for g in site['gates']:
            observed[(site['site'],g['part'],g['index'])]=g
    actual=defaultdict(lambda:dict(total=np.zeros(24),expected=np.zeros(24),opacity=np.zeros(24),variance=0.,
                                  category=np.zeros((24,7)),predicted=0.,source='',
                                  direction=defaultdict(lambda:np.zeros(24))))
    with source.open() as file:
        for row in csv.DictReader(file):
            site,day,hour=int(row['site']),int(row['ordinal']),int(row['hour'])
            p,route,rev=int(row['part']),int(row['route']),int(row['reverse'])
            g=observed[(site,p,route)]
            out=actual[site,day,row['purpose']]
            out['source']=row['purpose']
            visible=int(row['visible'])
            out['total'][hour]+=visible
            out['expected'][hour]+=float(row['bakedExpected'])
            out['opacity'][hour]+=float(row['fadeSum'])
            out['variance']+=float(row.get('samplingVariance',0.))
            if hour==0:out['predicted']+=float(row['unclippedDailyDirection'])
            for i,group in enumerate(GROUPS):out['category'][hour,i]+=sum(int(row[k]) for k in group)
            d=compass(g['dx']*(-1 if rev else 1),g['dy']*(-1 if rev else 1))
            out['direction'][d][hour]+=visible
    return actual


def score(a):
    real=[x['ratio'] for x in a]
    e=[100.*abs(x-1.) for x in real]
    scheduler=[x['runtimeRatio'] for x in a if x['runtimeRatio'] is not None]
    loss=[x['laneLoss'] for x in a if x['laneLoss'] is not None]
    return dict(n=len(a),referenceMedian=percentile([x['reference'] for x in a],50),
                simulatedMedian=percentile([x['simulated'] for x in a],50),ratio=percentile(real,50),
                ratioP10=percentile(real,10),ratioP90=percentile(real,90),
                medianAbsPct=percentile(e,50),p90AbsPct=percentile(e,90),
                runtimeVersusBaked=percentile(scheduler,50),laneLossPct=percentile(loss,50),
                simulatedBelowHalf=sum(x<.5 for x in real),simulatedAboveHalf=sum(x>1.5 for x in real))


def point_compare(sites,actual,raw):
    quality=defaultdict(list)
    for day in raw:
        quality[day['site']].append(day)
    out=[]
    for site,o in sites.items():
        points=[a for (i,d,k),a in actual.items() if i==site and k=='profile']
        if not points:continue
        strict=True
        if o['match'].startswith('Sole'):
            direction=compass(o['gates'][0]['dx'],o['gates'][0]['dy'])
            strict=direction is not None and any([row['code'] for row in a['directions']]==[direction] for a in quality[site])
        ref=o['daily'][0]
        average=lambda key:stat.mean(a[key].sum() for a in points)
        observed,expected,weighted=average('total'),average('expected'),average('opacity')
        pred=stat.mean(a['predicted'] for a in points)
        uncertainty=1.96*np.sqrt(sum(a['variance'] for a in points))/len(points)
        saturated=any(g['peak']>=g['lanes']*CAP[g['kind']]-.10 and g['weight']>=.996 for g in o['gates'])
        classification='matched'
        if len(o['gates'])==2 and any(not g['flags']&1 for g in o['gates']):
            classification='paired not marked divided'
        if not strict:classification='one-way direction unverified'
        ownership='-'.join(map(str,sorted({g['part'] for g in o['gates']})))
        out.append(dict(site=site,road=o['road'],region=o['region'],council=o['council'],quality=o['quality'],
                        bucket=o['bucket'],kind=o['kind'],match=classification,reference=ref,simulated=r(observed),
                        ratio=r(observed/ref,5),runtimeRatio=r(observed/expected,5) if expected else None,
                        expectedBaked=r(expected),fadeWeighted=r(weighted),beforeLaneRule=r(pred),
                        sampling95Vehicles=r(uncertainty),
                        laneLoss=r(100*(1-expected/pred)) if pred else None,cap=saturated,ownership=ownership,
                        sample='main' if o['representative'] else 'diagnostic',strict=strict,
                        gateCount=len(o['gates']),diagnostics=o.get('diagnostics',[])))
    return out


def profile_compare(sites,actual,raw,strict):
    take=[]
    for row in raw:
        site=row['site']
        if not strict[site] or (site,row['ordinal'],'observed') not in actual:continue
        s=sites[site]
        measurements=actual[site,row['ordinal'],'observed']
        ref=np.asarray(row['counts'])
        full=measurements['total'][7:19]
        real=ref[:,0]
        if not real.sum() or not full.sum():continue
        obs=real/real.sum()
        sim=full/full.sum()
        mixRef=np.r_[ref[:,1:].sum(0),0]/real.sum()
        mixSim=measurements['category'][7:19].sum(0)/full.sum()
        directions=row['directions']
        credit=None
        if len(directions)==2 and all(a['code'] in NS for a in directions) and len(measurements['direction'])==2:
            left,right=[a['code'] for a in directions]
            if left in measurements['direction'] and right in measurements['direction']:
                modelLeft=measurements['direction'][left][7:19].sum()/full.sum()
                knownLeft=sum(a[0] for a in directions[0]['counts'])/real.sum()
                credit=dict(direction=left,measured=r(knownLeft,5),model=r(modelLeft,5),errPoints=r(100*abs(knownLeft-modelLeft)))
        take.append(dict(site=site,date=row['date'],quality=s['quality'],bucket=s['bucket'],sourceClock=row['estimatedInputToPooledClock'],
                         publishedDayVehicles=int(real.sum()),modeledDayVehicles=int(full.sum()),
                         volumeRatio=r(full.sum()/real.sum(),5),shapeTV=r(.5*np.abs(obs-sim).sum()*100),
                         peaks=[int(np.argmax(a)+7) for a in (obs,sim)],
                         observed=[int(z) for z in real],simulated=[int(z) for z in full],
                         weekdayMix=[r(v,6) for v in mixRef],modelMix=[r(v,6) for v in mixSim],direction=credit))
    return take


def grouped(a,key):
    ans=defaultdict(list)
    for row in a:ans[row[key]].append(row)
    return {k:score(v) for k,v in sorted(ans.items())}


def clock_summary(hours):
    count=len(hours)
    shape=[a['shapeTV'] for a in hours]
    ratio=[a['volumeRatio'] for a in hours]
    clock=[]
    mix=[]
    for row in hours:
        clock.append([np.asarray(v)/sum(v) for v in (row['observed'],row['simulated'])])
        mix.append([row['weekdayMix'],row['modelMix']])
    split=[a['direction']['errPoints'] for a in hours if a['direction']]
    return dict(n=count,sites=len({a['site'] for a in hours}),medianVolumeRatio=percentile(ratio,50),
                medianShapeTVDifferencePoints=percentile(shape,50),
                peakWithinOneHour=sum(abs(a['peaks'][0]-a['peaks'][1])<=1 for a in hours),
                meanProfilePercent=np.round(np.mean(clock,axis=0)*100,2).tolist() if clock else None,
                medianVehicleSharesPercent=np.round(np.median(mix,axis=0)*100,2).tolist() if mix else None,
                testedDirectionalCases=len(split),medianDirectionErrorPoints=percentile(split,50))


def main(output,simulation):
    source=json.loads((output/'sites.json').read_bytes())
    sites={x['site']:x for x in source['sites']}
    actual=index_actual(output/simulation,sites)
    reference=json.loads((output/'observed.json').read_bytes())
    raw=reference['observed']
    rows=point_compare(sites,actual,raw)
    strict={a['site']:a['strict'] for a in rows}
    hourly=profile_compare(sites,actual,raw,strict)
    main=[a for a in rows if a['strict'] and a['sample']=='main']
    allmatched=[a for a in rows if a['strict']]
    evidence={k:score([a for a in rows if a['strict'] and k in a['diagnostics']])
              for k in sorted({k for a in rows for k in a['diagnostics']})}
    summary=dict(selected=len(sites),geometry=source['geometry'],representative=score(main),matched=score(allmatched),
                 dailyByBucket=grouped(main,'bucket'),dailyByMethod=grouped(main,'quality'),dailyByWorld=grouped(allmatched,'ownership'),
                 capped=score([a for a in allmatched if a['cap']]),uncapped=score([a for a in allmatched if not a['cap']]),
                 suspectedPaired=score([a for a in allmatched if a['match']=='paired not marked divided']),
                 diagnostics=evidence,
                 measuredHourly=clock_summary(hourly),
                 measuredHourlyByBucket={b:clock_summary([a for a in hourly if a['bucket']==b]) for b in sorted({a['bucket'] for a in hourly})},
                 profileInputFiltered=clock_summary([a for a in hourly if not a['sourceClock']]),
                 unmatchedOneWay=[a['site'] for a in rows if not a['strict']],
                 vehicleGuide=list(VEHICLES))
    (output/'summary.json').write_text(json.dumps(summary,indent=2,sort_keys=True)+'\n')
    (output/'daily.json').write_text(json.dumps(rows,separators=(',',':'))+'\n')
    (output/'hourly.json').write_text(json.dumps(hourly,separators=(',',':'))+'\n')
    with (output/'daily.csv').open('w') as file:
        table=csv.DictWriter(file,COLUMNS,extrasaction='ignore')
        table.writeheader();table.writerows(rows)
    print(json.dumps({k:summary[k] for k in ('representative','capped','uncapped','suspectedPaired','measuredHourly','profileInputFiltered')},
                     indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    p.add_argument('--simulation',default='sampled.csv')
    a=p.parse_args()
    main(a.output,a.simulation)
