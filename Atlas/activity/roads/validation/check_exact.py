#!/usr/bin/env python3
"""Check deterministic rate sampling against a completed subset of exact probes."""

import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path

import numpy as np


def totals(path):
    out=defaultdict(lambda:[0,0,0.])
    with path.open() as file:
        for row in csv.DictReader(file):
            if row.get('visible') is None:continue
            k=int(row['site']),int(row['ordinal']),row['purpose']
            out[k][0]+=1
            out[k][1]+=int(row['visible'])
            out[k][2]+=float(row.get('samplingVariance') or 0)
    return out


def check(folder,exact_file):
    exact=totals(exact_file)
    sampled=totals(folder/'sampled.csv')
    wanted=Counter()
    for site in json.loads((folder/'sites.json').read_bytes())['sites']:
        wanted[site['site']]=24*sum(1 if g['one'] else 2 for g in site['gates'])
    group=[]
    error=[]
    # The exact run may intentionally cover only a reproducible prefix.
    for key,(rows,total,_) in exact.items():
        if key not in sampled or wanted[key[0]]!=rows or sampled[key][0]!=rows:continue
        model=sampled[key][1]
        variance=sampled[key][2]
        group.append(dict(site=key[0],ordinal=key[1],purpose=key[2],exact=total,sampled=model,
                          approxSampling95=round(1.96*variance**.5,4)))
        if total:error.append(abs(model/total-1)*100)
    if len(group)<20:raise ValueError('Insufficient complete exact windows for the check')
    result=dict(siteDayCases=len(group),sites=len({r['site'] for r in group}),medianAbsoluteErrorPct=round(float(np.median(error)),4),
                p90AbsoluteErrorPct=round(float(np.percentile(error,90)),4),
                exact=sum(r['exact'] for r in group),sampled=sum(r['sampled'] for r in group),
                credibleIntervals=sum(abs(r['sampled']-r['exact'])<=r['approxSampling95'] for r in group))
    (folder/'exact-check.json').write_text(json.dumps(dict(summary=result,cases=group),indent=2)+'\n')
    print(result)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    p.add_argument('exact_csv',type=Path)
    a=p.parse_args()
    check(a.output,a.exact_csv)
