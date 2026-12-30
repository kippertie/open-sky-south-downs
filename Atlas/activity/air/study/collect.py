#!/usr/bin/env python3
"""Stream one checksum-published day into anonymous runway and rural aggregates."""
import argparse
from collections import Counter, defaultdict
import csv
from dataclasses import dataclass
from datetime import date, datetime, time, timezone
import fcntl
import gzip
import io
import json
import math
import mmap
from pathlib import Path
import re
import struct
import sys
import tarfile
from bisect import bisect_right

SOURCE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SOURCE))
import sample as baseline

DATES = tuple(map(date.fromisoformat, ('2026-01-21', '2026-01-24', '2025-07-16',
                                     '2025-07-19', '2025-10-12', '2026-05-13')))
BUDGET = 24_980_000_000  # reserve 20 MB for metadata and external calibration tables
SAMPLE = 45
BAND = 10800
REGIONAL = 48000
RURAL = 24000
TILE = 16000
N_BEARINGS = 12
THRESHOLDS = (180, 540, 1120, 1850, 2450)
LIGHT = (baseline.LIGHT_HIGH, baseline.LIGHT_LOW)
TURBOPROP, JET, HEAVY = baseline.TURBOPROP, baseline.JET, baseline.HEAVY
SUNNY_SEASONS = ('winter', 'spring', 'summer', 'autumn')
LIGHT_TYPES = {
    baseline.LIGHT_HIGH: set('C120 C140 C150 C152 C162 C170 C172 C175 C177 C180 C182 C185 C206 C207 C210 '
                             'J3 J5 PA11 PA12 PA14 PA18 PA20 PA22 C42 C42A C42B C42C EURO A22 A24 R90F'.split()),
    baseline.LIGHT_LOW: set('PA24 PA28 P28A P28B P28R P28T PA30 PA32 P32R PA34 PA38 PA44 '
                            'DA20 DA40 DA42 SR20 SR22 S20R S22T DR20 DR22 DR25 DR30 DR40 '
                            'M20P M20T BE23 BE24 BE33 BE35 BE36 RV3 RV4 RV6 RV7 RV8 RV9 RV10 RV12 RV14 '
                            'G115 G120 SLG2 SLG4 C240 COL4 AA5 AA1 T67 SF25 RF4 RF5 B121'.split()),
}
EXTRA_PUBLIC = set('EGAC EGAA EGAB EGAC EGAD EGEC EGED EGEF EGEH EGEK EGEL EGEO EGEP EGER EGES EGET '
                   'EGHC EGHF EGHH EGHI EGHJ EGHL EGHO EGHR EGJA EGJB EGJJ EGKA EGKB EGKK EGLC EGFE EGLK '
                   'EGMC EGNK EGNH EGNL EGNR EGNS EGNT EGNU EGNX EGOM EGPA EGPC EGPD EGPE EGPH EGPJ '
                   'EGPK EGPL EGPM EGPN EGPO EGPR EGPU EGPW EGRK EGSC EGSH EGSS EGST EGTC EGTE EGTF '
                   'EGTH EGTK EGTO EGTR EGTB EGBE EGBJ EGBK EGBM EGBN EGBP EGBS EGBT EGBW EGDY'.split())
# Restrict the additional light-field candidates to general aviation and
# civilian passenger operations. Military-only or sensitive facilities
# appearing in the public airfield catalogue do not seed new activity.
EXTRA_PUBLIC -= {'EGAB','EGAD','EGED','EGEF','EGEH','EGEK','EGEL','EGER','EGES','EGOM','EGRK','EGDY'}
EXCLUDED_FIELDS = {'EGWU'}  # Existing scenario geography only. No new RAF Northolt airport aggregate.
FOCUS = {
    'South Downs': (50.900,-.385), 'Lasham': (51.186,-1.033), 'London': (51.500,-.070),
    'Eryri': (53.069,-4.075), 'Cairngorms': (57.098,-3.638), 'Dartmoor': (50.593,-3.969),
    'Mid Wales': (52.43,-3.44), 'Norfolk': (52.70,.78), 'Yorkshire Wolds': (53.94,-.65),
    'Lake District': (54.45,-3.00), 'Peak District': (53.34,-1.78), 'Somerset': (51.20,-2.877),
    'Glasgow': (55.873,-4.432), 'Manchester': (53.357,-2.274), 'Edinburgh': (55.950,-3.372),
}


def season(day):
    return SUNNY_SEASONS[(day.month%12)//3]


def reserve(folder, day, size):
    """Reserve the full payload before curl, even when a transfer fails."""
    with (folder/'download-ledger.json').open('a+') as file:
        fcntl.flock(file,fcntl.LOCK_EX)
        file.seek(0)
        rows = json.loads(file.read() or '[]')
        if size+sum(a['reservedBytes'] for a in rows)>BUDGET:
            raise ValueError('Planned downloads exceed the 25 GB study limit')
        rows.append(dict(date=str(day), reservedBytes=size, startedUTC=datetime.now(timezone.utc).isoformat()))
        encoded = json.dumps(rows, indent=2)+'\n'
        file.seek(0)
        file.truncate()
        file.write(encoded)
        file.flush()


class Ground:
    def __init__(self,path):
        self.file = path.open('rb')
        self.grid = mmap.mmap(self.file.fileno(),0,access=mmap.ACCESS_READ)
        if len(self.grid)!=560_000_000:
            raise ValueError('Unexpected already-installed OS height raster')

    def altitude(self,x,y):
        i,j=math.floor((x+502000)/50),math.floor((y+108000)/50)
        if not (0<=i<14000 and 0<=j<20000):return 0.
        return .1*struct.unpack_from('<h',self.grid,2*(j*14000+i))[0]

    def close(self):
        self.grid.close()
        self.file.close()


@dataclass(frozen=True)
class Runway:
    airport: str
    label: str
    start: tuple
    end: tuple
    dx: float
    dy: float
    length: float
    transport: bool

    @property
    def key(self):
        return self.airport+'-'+self.label


def runways(source):
    previous=set(json.loads((source/'coverage.json').read_bytes())['arrivalGates'])
    with (source/'airports.csv').open() as file:
        airports={a['ident']:a for a in csv.DictReader(file)
                  if a['iso_country'] in ('GB','IM','JE','GG') and a['ident'] not in EXCLUDED_FIELDS and
                  (a['ident'] in previous|EXTRA_PUBLIC or
                   (a['type'] in ('large_airport','medium_airport') and a['scheduled_service']=='yes'))}
    lanes={}
    with (source/'runways.csv').open() as file:
        for row in csv.DictReader(file):
            airport=airports.get(row['airport_ident'])
            if not airport or row['closed']=='1' or float(row['length_ft'] or 0.)<1650:continue
            try:
                ends=[]
                for k in ('le','he'):
                    x,y=baseline.metres(float(row[k+'_longitude_deg']),float(row[k+'_latitude_deg']))
                    z=.3048*float(row[k+'_elevation_ft'] or airport['elevation_ft'] or 0.)
                    ends.append((x,y,z))
            except ValueError:
                continue
            for i,k in enumerate(('le','he')):
                start,end=ends[i],ends[1-i]
                if not (baseline.WEST<=start[0]<=baseline.EAST and baseline.SOUTH<=start[1]<=baseline.NORTH):continue
                dx,dy=end[0]-start[0],end[1]-start[1]
                length=math.hypot(dx,dy)
                if length<460 or not row[k+'_ident']:continue
                airline=(float(row['length_ft'])>=3950 and
                         (airport['ident'] in previous or airport['scheduled_service']=='yes'))
                r=Runway(airport['ident'],row[k+'_ident'],start,end,dx/length,dy/length,length,airline)
                lanes[r.key]=r
    index=defaultdict(list)
    for r in lanes.values():
        radius=18000 if r.transport else 9000
        ix0=math.floor((min(r.start[0],r.end[0])-radius)/TILE)
        ix1=math.floor((max(r.start[0],r.end[0])+radius)/TILE)
        iy0=math.floor((min(r.start[1],r.end[1])-radius)/TILE)
        iy1=math.floor((max(r.start[1],r.end[1])+radius)/TILE)
        for j in range(iy0,iy1+1):
            for i in range(ix0,ix1+1):index[i,j].append(r)
    if previous-EXCLUDED_FIELDS-{r.airport for r in lanes.values()}:
        raise ValueError('Missing a runway from the current Atlas layer')
    return lanes,index,previous


def role_of(trace):
    # readsb bits are military, interesting, privacy address and limited
    # display. Require explicit common civil fixed-wing types for light GA.
    if int(trace.get('dbFlags',0) or 0)&15:return None
    aircraft=trace.get('t') or ''
    for role,types in LIGHT_TYPES.items():
        if aircraft in types:return role
    role=baseline.type_group(trace)
    if role not in (TURBOPROP,JET,HEAVY):return None
    category=next((p[8].get('category') for p in trace['trace'][:35]
                   if len(p)>8 and isinstance(p[8],dict) and p[8].get('category')),None)
    if category in ('A6','A7','B1','B2','B4','B6'):return None
    return role


@dataclass(frozen=True)
class Point:
    t: float
    x: float
    y: float
    z: float
    v: float
    direction: float
    rise: float


def points(trace,day,role):
    origin=trace['timestamp']-day
    previous_time=-100.
    light=role in LIGHT
    for row in trace['trace']:
        rel,lat,lon,feet,knots,angle,flags,climb=row[:8]
        now=origin+rel
        if not (0.<=now<86400. and 48.4<=lat<=61.1 and -10.5<=lon<=3.7):continue
        if feet in (None,'ground') or angle is None or knots is None or flags&1:continue
        if not (0<feet<49000 and 35<=knots<=(210 if light else 670)):continue
        if len(row)>9 and row[9] not in ('adsb_icao','adsb_icao_nt','adsb_other','mlat',None):continue
        # Terminal screening keeps at most one position every eight
        # seconds, and occupancy will subsequently sample by 45 s bucket.
        if now-previous_time<8.:continue
        x,y=baseline.metres(lon,lat)
        if not (baseline.WEST<=x<baseline.EAST and baseline.SOUTH<=y<baseline.NORTH):continue
        previous_time=now
        geometric=row[10] if len(row)>10 else None
        # An approximately 48 m geoid allowance turns WGS84 geometric
        # altitude into a broad British MSL estimate. Pressure altitude
        # remains the fallback and the low-height bins are conservative.
        altitude=geometric*.3048-48. if isinstance(geometric,(int,float)) else feet*.3048
        direction=math.radians(angle-(lon+2)*math.sin(math.radians(lat)))
        yield Point(now,x,y,altitude,knots*.514444444,direction,max(-30.,min(30.,(climb or 0)*.00508)))


@dataclass
class Hit:
    time: float
    along: float
    alt: float
    speed: float
    cross: float
    rank: float


def hit(point,runway,role,inbound):
    light=role in LIGHT
    if not light and not runway.transport:return None
    a,b=math.sin(point.direction),math.cos(point.direction)
    dot=a*runway.dx+b*runway.dy
    if dot<( .894 if light else .911):return None
    ox,oy,oz=runway.start if inbound else runway.end
    xe,yn=point.x-ox,point.y-oy
    along=xe*runway.dx+yn*runway.dy
    if inbound:along=-along
    cross=xe*runway.dy-yn*runway.dx
    alt=point.z-oz
    if inbound:
        if not ((950 if light else 1650)<along<(9000 if light else 17700)):return None
        if not (-24<point.rise<(.2 if light else -.65) and 18<alt<1550):return None
        shape=abs(alt-(along*.051+14.))
        if abs(cross)>(205 if light else 273)+along*.020 or shape>130+along*.006:return None
        cost=abs(cross)+.44*shape+.035*abs(along-(4200 if light else 6900))
    else:
        if not (-730<along<(9400 if light else 17700)):return None
        if not ((.22 if light else .55)<point.rise<26. and 19<alt<(1250 if light else 2900)):return None
        d=max(0.,along)
        if abs(cross)>(155 if light else 210)+d*.041:return None
        if not (max(12.,d*(.023 if light else .028)-80)<alt<d*(.19 if light else .24)+270):return None
        shape=abs(alt-(60.+d*(.076 if light else .102)))
        cost=abs(cross)+.25*shape+.028*abs(along-(3050 if light else 4200))
    return Hit(point.t,along,alt,point.v,cross,cost+150.*(1.-dot))


@dataclass
class Visit:
    first: Hit
    recent: Hit
    chosen: Hit
    support: int=1

    def add(self,h):
        self.recent=h
        self.support+=1
        if h.rank<self.chosen.rank:self.chosen=h

    def supported(self,light,inbound):
        a,b=self.first,self.recent
        duration=b.time-a.time
        spread=(a.along-b.along) if inbound else (b.along-a.along)
        rise=(a.alt-b.alt) if inbound else (b.alt-a.alt)
        if self.support<2 or not (8.<=duration<=240. and spread>(330 if light else 660)):return False
        if rise<(12 if light else 34):return False
        if inbound:return b.along<(4600 if light else 8500)
        return a.along<(2300 if light else 5200) and a.alt<(380 if light else 870)


def finish_visits(visits,role,terminal):
    # Two overlapping runway gates can detect one flight. Cluster all
    # compatible candidates at an airport within one traversal window,
    # then select one threshold from the strongest geometric support.
    by_airport=defaultdict(list)
    for (runway,inbound),listening in visits.items():
        for v in listening:
            if v.supported(role in LIGHT,inbound):by_airport[runway.split('-')[0],inbound].append((runway,v))
    for (_,inbound),options in by_airport.items():
        groups=[]
        for runway,v in sorted(options,key=lambda b:b[1].chosen.time):
            if groups and v.first.time-groups[-1][0]<170:
                groups[-1][0]=max(v.recent.time,groups[-1][0])
                groups[-1][1].append((runway,v))
            else:groups.append([v.recent.time,[(runway,v)]])
        seen=set()
        for _,evidence in groups:
            runway,v=min(evidence,key=lambda c:c[1].chosen.rank+120./c[1].support)
            h=v.chosen
            band=int(h.time//BAND)
            counter=terminal.setdefault((runway,int(inbound),role),[0.,0.,0.,0.,0.] + [0]*8 + [0]*8)
            counter[0]+=1
            counter[1]+=h.speed
            counter[2]+=v.first.alt
            counter[3]+=v.recent.alt
            counter[4]+=(v.recent.alt-v.first.alt)/max(1.,v.recent.along-v.first.along) if not inbound else 0.
            counter[5+band]+=1
            seen.add((runway,band))
        for runway,band in seen:
            terminal[runway,int(inbound),role][13+band]+=1


def aggregate(trace, role, midnight, index, ground, maps, terminal, charts, focus, totals):
    last=-1
    visits={}
    seen=set()
    light=role in LIGHT
    for p in points(trace,midnight,role):
        sector=(math.floor(p.x/TILE),math.floor(p.y/TILE))
        terminal_candidates=index.get(sector,()) if p.z<(1810 if light else 3400) else ()
        touched=False
        for runway in terminal_candidates:
            for inbound in (False,True) if abs(p.rise)<.70 else (p.rise<0.,):
                h=hit(p,runway,role,inbound)
                if h is None:continue
                candidates=visits.setdefault((runway.key,inbound),[])
                if not candidates or (h.time-candidates[-1].recent.time)>68.:
                    candidates.append(Visit(h,h,h))
                else:candidates[-1].add(h)
                if not inbound:touched|=h.along<9200.
        tick=int(p.t//SAMPLE)
        if tick==last:continue
        last=tick
        band=int(p.t//BAND)
        i,j=math.floor(p.x/REGIONAL),math.floor(p.y/REGIONAL)
        charts[i,j,role][band]+=1
        totals['samples']+=1
        totals['role'+str(role)]+=1
        agl=p.z-ground.altitude(p.x,p.y) if light else -1.
        for name,(x,y) in focus.items():
            if (p.x-x)**2+(p.y-y)**2>20000**2:continue
            f=charts[name,role]
            f[band]+=1
            if p.z<2200.:f[8+band]+=1
            if light and THRESHOLDS[0]<=agl<THRESHOLDS[-1]:f[16+band]+=1
        if not light or touched or not THRESHOLDS[0]<=agl<THRESHOLDS[-1]:continue
        j,k=math.floor(p.x/RURAL),math.floor(p.y/RURAL)
        level=bisect_right(THRESHOLDS,agl)-1
        direction=round((p.direction%(2*math.pi))*N_BEARINGS/(2*math.pi))%N_BEARINGS
        key=(j,k,role,level,direction)
        packet=maps.setdefault(key,[0.,0.,0.,0.,0.,0.,0.] + [0]*8 + [0]*8)
        packet[0]+=1
        packet[1]+=p.x
        packet[2]+=p.y
        packet[3]+=agl
        packet[4]+=p.v
        packet[5]+=math.sin(p.direction)
        packet[6]+=math.cos(p.direction)
        packet[7+band]+=1
        seen.add((key,band))
    for key,band in seen:maps[key][15+band]+=1
    if last>=0:totals['regionalTraces']+=1
    if visits:finish_visits(visits,role,terminal)


def coarsen(packet):
    # Discard precision before a checkpoint reaches disk, including
    # partially supported daily cohorts. The model requires repeated
    # support on distinct aircraft and days after pooling these rows.
    for _,row in packet['rural']:
        mass=row[0]
        for k,step in enumerate((2000.,2000.,80.,2.),1):
            row[k]=round(row[k]/(mass*step))*mass*step
        bearing=math.radians(5*round(math.degrees(math.atan2(row[5],row[6]))/5))
        magnitude=round(8*math.hypot(row[5],row[6])/mass)*mass/8
        row[5],row[6]=magnitude*math.sin(bearing),magnitude*math.cos(bearing)
    packet['terminal']=[(key,row) for key,row in packet['terminal'] if key[0].split('-')[0] not in EXCLUDED_FIELDS]
    for _,row in packet['terminal']:
        mass=row[0]
        for k,step in enumerate((2.,40.,40.,.005),1):
            row[k]=round(row[k]/(mass*step))*mass*step
    packet['version']=2
    return packet


def save(packet,destination):
    partial=destination.with_suffix('.partial')
    with gzip.open(partial,'wt',compresslevel=5) as file:json.dump(coarsen(packet),file,separators=(',',':'))
    partial.replace(destination)


def run(day,output,baseline_inputs,resources):
    destination=output/f'{day}.json.gz'
    if destination.exists():raise ValueError('Date was already checked and aggregated')
    _,index,_=runways(baseline_inputs)
    start=datetime.combine(day,time(),tzinfo=timezone.utc).timestamp()
    charts=defaultdict(lambda:[0]*24)
    maps={}
    terminal={}
    totals=Counter()
    focus={name:baseline.metres(lon,lat) for name,(lat,lon) in FOCUS.items()}
    parts=baseline.published(day)
    total=sum(p[1] for p in parts)
    reserve(output,day,total)
    print(f'{day} streaming {total/1e9:.3f} GB with no raw archive writes',flush=True)
    ground=Ground(resources/'Britain/Ground.bin')
    try:
        with io.BufferedReader(baseline.Archive(parts),buffer_size=1024*1024) as stream:
            with tarfile.open(fileobj=stream,mode='r|',bufsize=1024*1024) as tar:
                for item in tar:
                    if not item.isfile() or not re.search(r'/traces/.+\.json(?:\.gz)?$','/'+item.name):continue
                    totals['files']+=1
                    if totals['files']%20000==0:
                        print(f'{day} {totals["files"]:,} files, {totals["samples"]:,} classified airborne samples',flush=True)
                    if item.size>12_000_000:raise ValueError('Unexpectedly large compressed trace')
                    raw=tar.extractfile(item).read()
                    raw=gzip.decompress(raw) if raw.startswith(b'\x1f\x8b') else raw
                    if not baseline.REGIONAL_POINT.search(raw):continue
                    record=json.loads(raw)
                    role=role_of(record)
                    if role is None:continue
                    aggregate(record,role,start,index,ground,maps,terminal,charts,focus,totals)
            while stream.read(1024*1024):pass
    finally:
        ground.close()
    if totals['files']<10000 or totals['samples']<50000 or len(terminal)<20:
        raise ValueError('Day did not have enough coverage for the study')
    global_chart=sorted((k,v) for k,v in charts.items() if isinstance(k[0],int))
    local_chart=sorted((k,v) for k,v in charts.items() if isinstance(k[0],str))
    output_data=dict(day=str(day),season=season(day),weekend=day.weekday()>=5,archive=parts,
                     totals=totals,rural=sorted(maps.items()),terminal=sorted(terminal.items()),
                     regional=global_chart,local=local_chart)
    save(output_data,destination)
    print(day,dict(totals),len(terminal),len(maps),flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('day',type=date.fromisoformat)
    p.add_argument('output',type=Path)
    p.add_argument('baseline_inputs',type=Path)
    p.add_argument('resources',type=Path)
    run(*vars(p.parse_args()).values())
