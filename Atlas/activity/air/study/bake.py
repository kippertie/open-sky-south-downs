#!/usr/bin/env python3
"""Bake a conservative, opt-in supplement alongside the existing air traffic database."""
import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from datetime import date
import gzip
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import struct
import sys

from collect import (BAND, DATES, EXCLUDED_FIELDS, FOCUS, Ground, HEAVY, JET, LIGHT, RURAL, SAMPLE,
                     SUNNY_SEASONS, SOURCE, TURBOPROP, runways, season)

spec = importlib.util.spec_from_file_location('original_air_bake', SOURCE/'bake.py')
original = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = original
spec.loader.exec_module(original)

DEPARTURE, RURAL_MODE = 2, 3
HEADER = struct.Struct('<8sIIII')
ROW = struct.Struct('<9f32fII4B')
MODES = ('departures', 'rural')
PRACTICE = set('EGHP EGHO EGHA EGTB EGLM EGTN EGMA EGCL EGBK EGSF EGCF EGCS EGNW EGHU EGBF EGSP EGHR EGKA'.split())
PHASE = ('outbound','inbound')
NSEASONS = 4


@dataclass
class Flow:
    x: float
    y: float
    z: float
    bearing: float
    speed: float
    rise: float
    half: float
    spread: float
    mix: int
    rates: list
    seed: int
    direction_stream: int
    role: int
    mode: int
    end: int=0

    def pack(self):
        return ROW.pack(self.x,self.y,self.z,self.bearing,self.speed,self.rise,self.half,self.spread,self.mix,
                        *(k for season in self.rates for k in season),self.seed,self.direction_stream,
                        self.role,self.mode,self.end,0)


def quantize(value,scale):
    return round(value/scale)*scale


def mass(rows):
    return sum(x[0] for x in rows)


def tally(rows):
    return [sum(group) for group in zip(*rows)]


def fingerprint(data):
    h=2166136261
    for value in data:
        h=((h^value)*16777619)&0xffffffff
    return h


def seed_for(key):
    # Stable namespaced seeds made from public runway geometry keys or
    # coarse statistical bins. No aircraft identity enters this function.
    h=fingerprint(key.encode('ascii'))
    return 0x80000000|(h&0x7fffffff)


def adapt(epochs,daily,seasonal_prior,weight=1.5,quanta=.025,min_mass=0):
    """A shrunken four-by-eight histogram; each source date has equal exposure."""
    total=tally(list(daily.values())) if daily else [0]*8
    base=[v/(3*len(epochs)) for v in total]
    result=[]
    for index,s in enumerate(SUNNY_SEASONS):
        used=[d for d in epochs if season(d)==s]
        observed=tally([daily.get(d,[0]*8) for d in used])
        rates=[]
        for k,(n,b) in enumerate(zip(observed,base)):
            factor=seasonal_prior[index][k] if seasonal_prior else 1.
            mean=(n/3+weight*b*factor)/(len(used)+weight)
            rates.append(max(0.,quantize(mean,quanta)) if total[k]>=min_mass else 0.)
        result.append(rates)
    return result


def traffic_priors(data):
    time={}
    for day,d in data.items():
        hour=[[0]*8 for _ in range(3)]
        for (_,_,role),row in d['regional']:
            group=0 if role in LIGHT else 1 if role==TURBOPROP else 2
            for k in range(8):hour[group][k]+=row[k]
        time[day]=hour
    averages=[]
    for s in SUNNY_SEASONS:
        same=[x for d,x in time.items() if season(d)==s]
        if not same:raise ValueError('Every season needs at least one day')
        averages.append([[sum(x[r][k] for x in same)/len(same)/(BAND/SAMPLE)
                          for k in range(8)] for r in range(3)])
    model=[]
    for r in range(3):
        total=[sum(x[r][k] for x in averages)/4 for k in range(8)]
        model.append([[min(2.55,max(.18,(averages[s][r][k]+.04)/(total[k]+.04)))
                       for k in range(8)] for s in range(4)])
    return averages,model,time


def protected_sites(resources):
    rows=[]
    with (resources/'XC/Aerodromes.tsv').open() as file:
        for line in file:
            parts=line.rstrip('\n').split('\t')
            if len(parts)!=6:continue
            try:
                x,y=float(parts[0]),float(parts[1]); kind=int(parts[5])
            except ValueError:continue
            if kind==1 or parts[3] in PRACTICE:
                rows.append((x,y,6000. if kind==1 else 6400.))
    if len(rows)<12:raise ValueError('Existing club graph missing from calibration inputs')
    return rows


def local_airspace(x,y,sites):
    if -40000.<x<64000. and -12500.<y<39000.:return True
    return any((x-a)**2+(y-b)**2<r*r for a,b,r in sites)


def legacy_rows(path):
    binary=path.read_bytes()
    magic,count,width=struct.unpack_from('<8sII',binary)
    if magic!=b'OSAAIR02' or width!=76 or len(binary)!=16+count*width:raise ValueError('Existing air database mismatch')
    return binary,count,list(struct.iter_unpack('<9f8fI4B',binary[16:]))


def legacy_occupancy(old):
    cells=defaultdict(lambda:[0.]*8)
    for row in old:
        x,y,_,direction,v,_,half,width,_=row[:9]
        role,mode=row[18:20]
        if role not in LIGHT or mode!=0:continue
        dx,dy=math.sin(direction),math.cos(direction)
        portion=2*half/(v*3600.)/(32*5)
        for i in range(32):
            forward=half*(2*(i+.5)/32-1)
            for j in range(5):
                side=width*(2*(j+.5)/5-1)
                a,b=x+forward*dx+side*dy,y+forward*dy-side*dx
                key=math.floor(a/RURAL),math.floor(b/RURAL),role
                for k,v0 in enumerate(row[9:17]):cells[key][k]+=portion*v0
    return cells


def runway_families(catalogue):
    ends={r.key:(*r.start,math.atan2(r.dx,r.dy)) for r in catalogue.values()}
    yield from original.parallel_groups(ends)


def link_existing(runway,original_rows):
    x,y,_=runway.start
    candidates=[]
    for row in original_rows:
        if row[19]!=1 or row[20]>1:continue
        ox,oy,_,heading=row[:4]
        ux,uy=math.sin(heading),math.cos(heading)
        if ux*runway.dx+uy*runway.dy<.995:continue
        distance=math.hypot(x-(ox+ux*10075.),y-(oy+uy*10075.))
        if distance<740.:candidates.append((distance,row[17],row[20]))
    if not candidates:return 0,None
    _,key,end=min(candidates)
    return key,end


def terminal_data(data):
    flows=defaultdict(dict)
    totals=defaultdict(lambda:defaultdict(Counter))
    for day,source in data.items():
        for (label,inbound,role),row in source['terminal']:
            code=label.split('-')[0]
            if code in EXCLUDED_FIELDS:continue
            flows[label,inbound,role][day]=row
            group='light' if role in LIGHT else 'transport'
            totals[code][day][group,inbound]+=int(row[0])
    return flows,totals


def departures(epochs,catalogue,terminal,old,prior,sites):
    output=[]
    approved=defaultdict(lambda:Counter())
    for family in runway_families(catalogue):
        main=family[0]
        airport=catalogue[main[0]].airport
        for role_list,packed_role in (((TURBOPROP,JET,HEAVY),JET),((LIGHT[0],),LIGHT[0]),((LIGHT[1],),LIGHT[1])):
            light=packed_role in LIGHT
            if light and local_airspace(*catalogue[main[0]].start[:2],sites):continue
            directions={}
            for end in main:
                a=catalogue[end]
                days=defaultdict(list)
                for name in (k for pair in family for k in pair):
                    b=catalogue[name]
                    if a.dx*b.dx+a.dy*b.dy<.97:continue
                    for role in role_list:
                        for day,c in terminal.get((name,0,role),{}).items():days[day].append((role,c))
                directions[end]=days
            combined_days=set(d for usage in directions.values() for d in usage)
            if len(combined_days)<3:continue
            accepted=[]
            for name,days in directions.items():
                count=sum(mass([b for _,b in rows]) for rows in days.values())
                # Three independently busy dates plus repeated aircraft-day
                # support keep a single civilian training aircraft from
                # becoming a reproducible simulator stream.
                busy=sum(sum(sum(row[13:21]) for _,row in events)>=3 for events in days.values())
                if light and (count<19 or busy<2 or len(days)<3):continue
                if not light and (count<17 or max((mass([r for _,r in rows])for rows in days.values()),default=0)<4):continue
                accepted.append(name)
            if not accepted:continue
            rows_by_day=defaultdict(list)
            sample_roles=Counter()
            for name in accepted:
                for day,choices in directions[name].items():
                    for role,line in choices:
                        sample_roles[role]+=int(line[0]);rows_by_day[day].append(line)
            n,speed,_,_,grade,*rest=tally([r for rows in rows_by_day.values() for r in rows])
            hours={d:[int(t) for t in tally(rows)[5:13]] for d,rows in rows_by_day.items()}
            basis=adapt(epochs,hours,prior[0 if light else 2],weight=1.2 if light else 1.3,
                        quanta=.025,min_mass=5)
            if max(max(row) for row in basis)<(.25 if light else .5):continue
            v=max(28. if light else 61.,min(65. if light else 151.,quantize(speed/n,1.5)))
            rise=max(.044 if light else .052,min(.145,quantize(grade/n,.0035)))
            half=2540. if light else 6820.
            start=450. if light else 510.
            lateral=210. if light else 460.
            mixes=0 if light else 1000*round(100*sample_roles[HEAVY]/n)+round(100*sample_roles[TURBOPROP]/n)
            serial=seed_for(f'departure|{main[0]}|{packed_role}')
            pairs=[(catalogue[name],*link_existing(catalogue[name],old)) for name in accepted]
            linked=next(((i,key,end) for i,(_,key,end) in enumerate(pairs) if key),None)
            for i,(r,_,_) in enumerate(pairs):
                if linked:
                    selected,key,end=linked
                    direction=end if selected==i else 1-end
                else:
                    key=0
                    direction=i if len(pairs)==2 else 2
                distance=half+start
                x=r.end[0]+r.dx*distance
                y=r.end[1]+r.dy*distance
                z=r.end[2]+(52. if light else 68.)+rise*distance
                output.append(Flow(round(x),round(y),round(z),math.atan2(r.dx,r.dy),v,rise,half,lateral,mixes,
                                   basis,serial,key,packed_role,DEPARTURE,direction))
            approved[airport]['light_directions' if light else 'transport_directions']+=len(accepted)
            approved[airport]['light_gates' if light else 'transport_gates']+=int(n)
    return output,approved


def reliable(daily):
    if len(daily)<3:return False
    rows=list(daily.values())
    return (mass(rows)>=42 and sum(sum(r[15:23]) for r in rows)>=19 and
            sum(max(r[15:23])>=2 for r in rows)>=2)


def merge_groups(groups):
    merged=defaultdict(list)
    for _,by_day in groups:
        for day,value in by_day.items():merged[day].append(value)
    return {d:tally(rows) for d,rows in merged.items()}


def groups(data):
    original=defaultdict(dict)
    for day,source in data.items():
        for k,r in source['rural']:original[tuple(k)][day]=r
    coarse=defaultdict(list)
    for k,data in original.items():
        i,j,role,level,direction=k
        coarse[i,j,role,level,direction//2].append((k,data))
    unresolved=defaultdict(list)
    for k,rows in sorted(coarse.items()):
        strong=[(key,data) for key,data in rows if reliable(data)]
        if strong:
            for key,data in sorted(strong):yield key,data,0
        else:
            both=merge_groups(rows)
            if reliable(both):yield k,both,1
            else:unresolved[k[0]//2,k[1]//2,k[2],k[3],k[4]].extend(rows)
    for k,rows in sorted(unresolved.items()):
        sample=merge_groups(rows)
        if reliable(sample):yield k,sample,2


def rural(epochs,data,old,ground,sites,prior):
    models=[]
    measured=defaultdict(lambda:[[0.]*8 for _ in range(4)])
    old_occupancy=legacy_occupancy(old)
    candidates=[]
    for key,days,tier in groups(data):
        _,_,role,level,direction=key
        n,x,y,alt,speed,u,v,*counts=tally(days.values())
        x,y=quantize(x/n,2000.),quantize(y/n,2000.)
        if local_airspace(x,y,sites):continue
        h=math.radians(quantize(math.degrees(math.atan2(u,v)),4.))
        z=max(230.,ground.altitude(x,y)+quantize(alt/n,80.))
        speed=max(28.,min(79.,quantize(speed/n,2.)))
        half=13500. if tier==2 else 8600.
        width=3700. if tier==2 else 2200.
        cell=(math.floor(x/RURAL),math.floor(y/RURAL),role)
        hours={d:list(r[7:15]) for d,r in days.items()}
        rates=adapt(epochs,hours,prior,weight=1.15,quanta=.0025,min_mass=14)
        support=counts[8:]
        occupancy=[]
        for s,time in enumerate(rates):
            occupancy.append([h*SAMPLE/3600. if support[k]+support[(k-1)%8]+support[(k+1)%8]>=12 else 0.
                              for k,h in enumerate(time)])
            for k in range(8):measured[cell][s][k]+=occupancy[s][k]
        candidates.append((key,tier,cell,occupancy,x,y,z,h,speed,half,width))
    for key,tier,cell,occupancy,x,y,z,h,v,half,width in candidates:
        rates=[]
        for s in range(4):
            values=[]
            for k in range(8):
                total=measured[cell][s][k]
                uncovered=max(0.,total-old_occupancy[cell][k]-.012)
                # This is an optional supplement. Reserve some observed
                # space around the working gliders and trust quiet cells.
                ratio=.74*uncovered/max(.0001,total)
                values.append(max(0.,quantize(occupancy[s][k]*ratio*3600*v/(2*half),.0125)))
            rates.append(values)
        if max(max(row) for row in rates)<.055:continue
        serial=seed_for('rural|'+'|'.join(str(a) for a in (*key,tier)))
        models.append(Flow(x,y,z,h,v,0.,half,width,0,rates,serial,0,cell[2],RURAL_MODE))
    return models,measured


def calibrate(data,local):
    metrics={}
    for name in FOCUS:
        tile={}
        for s,seas in enumerate(SUNNY_SEASONS):
            days=[d for d in data if season(d)==seas]
            daily=[]
            for day in days:
                c=sum(sum(local[day].get((name,r),[0]*24)[11:13]) for r in (JET,HEAVY))
                light=sum(sum(local[day].get((name,r),[0]*24)[19:21]) for r in LIGHT)
                daily.append(dict(day=str(day),lowJet=round(c*SAMPLE/(2*BAND),4),
                                  light180to2450AGL=round(light*SAMPLE/(2*BAND),4)))
            tile[seas]=dict(lightMean=round(sum(d['light180to2450AGL'] for d in daily)/len(days),4),
                            lowJetMean=round(sum(d['lowJet'] for d in daily)/len(days),4),dates=daily)
        metrics[name]=tile
    return metrics


def write_report(output,data,times,means,airport_total,approved,previous,reference,dep,rural_flows,rural_map,binary):
    codes=set(airport_total)|set(previous)|set(reference)
    count=len(data)
    report_apt={}
    for code in sorted(codes):
        if code in EXCLUDED_FIELDS:
            report_apt[code]=dict(previouslyModeled=code in previous,supplementExcluded=True)
            continue
        visit=airport_total.get(code,{})
        groups={}
        for group in ('transport','light'):
            samples=[sum(v[group,0] for v in visit.values()),sum(v[group,1] for v in visit.values())]
            by_season={}
            for s in SUNNY_SEASONS:
                days=[d for d in data if season(d)==s]
                totals=[sum(visit.get(d,Counter())[group,m] for d in days) for m in range(2)]
                # Suppress sparse airport-by-season directional counts.
                by_season[s]=[round(n/len(days),2) if n>=8 else None for n in totals]
            groups[group]=dict(departuresPerDay=round(samples[0]/count,2) if samples[0]>=10 else None,
                               approachesPerDay=round(samples[1]/count,2) if samples[1]>=10 else None,
                               bySeasonPerDay=by_season)
        report_apt[code]=dict(previouslyModeled=code in previous,sampled=groups,
                              study=dict(approved.get(code,{})),dft2025=reference.get(code))
    source_date={str(date):d['archive'] for date,d in data.items()}
    totals=Counter()
    for details in data.values():totals.update(details['totals'])
    output_metrics=dict(sourceDates=source_date,compressedBytes=sum(p[1] for a in source_date.values() for p in a),
                        totals=totals,dftIsBenchmarkOnly=True,airports=report_apt,
                        regions24km=len({(int(f.x//RURAL),int(f.y//RURAL)) for f in rural_flows}),
                        trafficBySeason={s:{r:[round(x,3) for x in means[k][i]] for i,r in enumerate(('commonLight','turboprops','jets'))}
                                         for k,s in enumerate(SUNNY_SEASONS)},
                        trafficRoleByDate={str(d):v for d,v in times.items()},clockBandsUTC=['00–03','03–06','06–09','09–12','12–15','15–18','18–21','21–24'],
                        flights=dict(departureDirections=len(dep),departureStreams=len({d.seed for d in dep}),
                                     ruralFlows=len(rural_flows),binaryBytes=len(binary),sha256=hashlib.sha256(binary).hexdigest()))
    focus=calibrate(data,locals_by_date(data))
    (output/'focus.json').write_text(json.dumps(dict(radiusKm=20,periodUTC='09:00–15:00',locations=focus),indent=2,sort_keys=True)+'\n')
    (output/'coverage.json').write_text(json.dumps(output_metrics,indent=2,sort_keys=True)+'\n')
    # The dashboard is modeled rural flight-group support, with no paths
    # or candidate centre coordinates. Geographic cells below 0.02 are
    # excluded after privacy filtering and season smoothing.
    packed=defaultdict(lambda:[0.]*4)
    for f in rural_flows:
        k=math.floor(f.x/RURAL),math.floor(f.y/RURAL)
        for s,r in enumerate(f.rates):packed[k][s]+=(r[3]+r[4])*f.half/(f.speed*3600.)
    map_rows=[]
    for i,j in sorted({(i,j) for i,j,_ in rural_map}.union(packed)):
        observed=[sum(sum(rural_map.get((i,j,r),[[0.,0.,0.,0.,0.,0.,0.,0.]]*4)[s][3:5])*.5 for r in LIGHT) for s in range(4)]
        modeled=packed.get((i,j),[0.]*4)
        if max(observed)<.02 and max(modeled)<.02:continue
        map_rows.append([502+i*24,108+j*24,*[round(v*100) for v in observed],*[round(v*100) for v in modeled]])
    (output/'map.json').write_text(json.dumps(dict(stepKm=24,units='airborne aircraft x100 in supported 09–15 UTC low-light GA cohorts',
                                                 columns=['BNG E km','BNG N km',*[f'observed {s}' for s in SUNNY_SEASONS],
                                                          *[f'supplement {s}' for s in SUNNY_SEASONS]],cells=map_rows),separators=(',',':'))+'\n')
    return output_metrics


def locals_by_date(data):
    return {d:{tuple(key):values for key,values in p['local']} for d,p in data.items()}


def main(args):
    data={}
    for d in sorted(DATES):
        with gzip.open(args.study/f'{d}.json.gz','rt') as file:sample=json.load(file)
        if sample['day']!=str(d) or sample['version']!=2:raise ValueError('Unexpected study sample')
        data[d]=sample
    catalogue,_,previous=runways(args.baseline_inputs)
    baseline_binary,count,old=legacy_rows(args.original)
    sites=protected_sites(args.resources)
    ground=Ground(args.resources/'Britain/Ground.bin')
    means,prior,times=traffic_priors(data)
    terminal,tallies=terminal_data(data)
    try:
        dep,approved=departures(data,catalogue,terminal,old,prior,sites)
        light,chart=rural(tuple(data),data,old,ground,sites,prior[0])
    finally:ground.close()
    records=dep+light
    if len(dep)<26 or len(light)<20 or len(records)>24000-count:
        raise ValueError(f'Too few useful repeat-supported records: terminal {len(dep)}, rural {len(light)}')
    if len({r.seed for r in light})!=len(light) or {r.seed for r in light}&{r.seed for r in dep}:
        raise ValueError('Synthetic key collision')
    blob=HEADER.pack(b'OSASTD01',len(records),ROW.size,count,fingerprint(baseline_binary))+b''.join(f.pack() for f in records)
    reference=json.loads((args.study/'dft-reference.json').read_bytes())['reference']
    summary=write_report(args.study,data,times,means,tallies,approved,previous,reference,dep,light,chart,blob)
    tmp=args.output.with_suffix('.partial.bin')
    tmp.write_bytes(blob);tmp.replace(args.output)
    print(json.dumps({k:summary[k] for k in ('compressedBytes','totals','regions24km','trafficBySeason','flights')},indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('study',type=Path)
    p.add_argument('baseline_inputs',type=Path)
    p.add_argument('resources',type=Path)
    p.add_argument('original',type=Path)
    p.add_argument('output',type=Path)
    main(p.parse_args())
