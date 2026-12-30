"""Assign distinctive vessels to compatible cleared reaches in an existing OSWATER1 bake."""

from __future__ import annotations

import argparse
from collections import Counter
from dataclasses import dataclass, replace
import hashlib
import json
import math
from pathlib import Path
import struct
from types import SimpleNamespace

import numpy as np
import shapely as sh

from bake import GRID_COLS, GRID_ROWS, HIT, RECORD, RESOURCES, render_profile, run_probe
from routes import (CLOSED, COASTER, CRUISER, DINGHY, FERRY, MARINE, NARROWBOAT, ORIGIN, REVERSE, STEP,
    YACHT, LocalWet, Route, Sea, cached_structures, groups, rectangles, select_features, unit)
from survey import CHECK, ROOT

HEADER = struct.Struct('<8sIII')
EXT_HEADER = struct.Struct('<8sIIQ')
ASSIGNMENT = struct.Struct('<IHHfff')
EXT_MAGIC = b'OSFLEET1'
RECHECKED = 0x8000
PROTECTED = {235134106, 2039577124}  # Cowes vehicle ferries used for existing open-water shots
PADDLING_LOCS = ('queen mary', 'loch inch', 'loch insh', 'loch morlich', 'carsington', 'ardingly',
                 'castle semple', 'alton water', 'wimbleball', 'windermere', 'coniston', 'derwentwater',
                 'llyn tegid', 'wroxham', 'bardowie', 'bala lake')
OPEN_SAILING = ('queen mary', 'rutland water', 'grafham water', 'draycote', 'loch insh', 'coniston',
                'wimbleball', 'carsington', 'llyn tegid', 'loch lomond', 'loch ness')
FISHING_BASES = ((294000, 56300), (285100, 53000), (188100, 32700), (204200, 75800),
                 (182600, 730600), (157500, 806500), (493500, 511500), (623600, 309900),
                 (399600, 102200), (245700, 54600))
WORKING_PORTS = ((440000, 113900), (451500, 98400), (523000, 417500), (433800, 564500),
                 (561000, 182500), (187700, 204100), (172200, 390300), (624800, 234900),
                 (333500, 680000), (326000, 177800))


@dataclass
class Candidate:
    route: Route
    model: dict
    length: float
    beam: float
    speed: float
    rationale: str
    recheck: bool


def fingerprint(data):
    out = 14695981039346656037
    for byte in data:
        out = ((out ^ byte) * 1099511628211) & 0xffffffffffffffff
    return out


def read_routes(path, cameras):
    raw = path.read_bytes()
    magic, count, nodes, linked = HEADER.unpack_from(raw)
    start = HEADER.size + 4 * (GRID_COLS * GRID_ROWS + 1 + linked)
    end = start + RECORD.size * count
    if magic != b'OSWATER1' or len(raw) != end + 24 * nodes:
        raise ValueError('Invalid source route format or record count')
    by_id = {r['id']: r for r in cameras}
    points = np.frombuffer(raw, dtype='<f4', offset=end).reshape(-1, 6)
    for first,size,key,kind,flags,speed,length,beam,phase,idle in RECORD.iter_unpack(raw[start:end]):
        part = points[first:first+size]
        description = by_id.get(key, {})
        yield Route(description.get('label', ''),description.get('source', ''),kind,flags,key,
                    speed,length,beam,phase,idle,part[:,:2].astype(float)+ORIGIN,
                    part[:,4:6].astype(float),part[:,2].astype(float))


def archive_stamp(path):
    raw = path.read_bytes()
    _, count, _, linked = HEADER.unpack_from(raw)
    start = HEADER.size + 4 * (GRID_COLS * GRID_ROWS + 1 + linked)
    return count, fingerprint(raw[start:start+RECORD.size*count])


def marker(route, e, n, radius):
    return float(np.min(np.sum((route.xy-[e,n])**2,axis=1))) < radius*radius


def neighborhood(route, places, radius):
    return any(marker(route, e, n, radius) for e,n in places)


def in_box(route, x0,y0,x1,y1):
    median = route.xy[len(route.xy)//2]
    return x0<=median[0]<=x1 and y0<=median[1]<=y1


def protected(proof,rig):
    result = set(PROTECTED)
    if proof.is_file():
        result.update(row['route']['id'] for row in json.loads(proof.read_text()))
    if rig.is_file():
        result.update(int(row.split()[0]) for row in rig.read_text().splitlines() if row.strip())
    return result


def select(route):
    label = route.label.casefold()
    path = route.evidence.split(': ',1)[0]
    k = route.kind
    chance = unit(route.key ^ 0x692bac53)
    if k==NARROWBOAT:
        if chance < .20:
            return 'canal-carrier', 'historic working profile on a verified canal pound'
        if chance < .39:
            return 'canal-dayboat', 'small leisure day boat on a verified canal pound'
    if k==CRUISER:
        cam = label in ('cam','river cam')
        oxford = 'thames' in label and in_box(route,446100,201100,454000,212600)
        rowing_water = oxford or (cam and in_box(route,546000,259200,555500,266800)) or (
            'thames' in label and in_box(route,471000,171200,479600,181100))
        broads = in_box(route,616000,288000,656000,330300) and path=='river'
        if cam and in_box(route,544600,257600,548390,261610):
            return 'traditional-punt','cleared Cambridge reach inside the Conservators of the Cam navigation'
        if rowing_water and chance<.63:
            return 'single-scull','river rowing reach near a known rowing centre'
        if rowing_water and chance<.82:
            return 'rowing-skiff','sheltered boating reach near a known rowing centre'
        if broads and chance<.69:
            return 'broads-cruiser','shallow-profile leisure cruiser on a named Broadland river'
        if path=='river' and ('thames' in label or 'medway' in label or cam):
            if chance<.21:return 'slipper-launch','traditional low river launch'
            if chance<.44:return 'river-trip','small passenger launch on a navigable river reach'
            if chance<.52:return 'open-canoe','paddle craft on a verified navigable river reach'
        if path=='river' and chance<.105:
            return 'slipper-launch','low open launch on a navigable river reach'
        if path=='river' and chance<.155:
            return 'touring-kayak','small paddle craft on a verified navigable river reach'
    if k in (DINGHY,YACHT):
        if k==DINGHY and any(x in label for x in ('wroxham broad','hickling broad','barton broad')):
            return 'broads-gaff','Broads gaff yacht on named open Broads sailing water'
        if k==DINGHY and 'loch morlich' in label:
            return 'open-canoe','canoes and paddlesports on Loch Morlich'
        if k==DINGHY and 'loch insh' in label:
            return 'touring-kayak','paddlesports on Loch Insh'
        if k==DINGHY and 'queen mary' in label:
            return 'beach-cat','established Queen Mary catamaran and sailing venue'
        if k==DINGHY and any(x in label for x in PADDLING_LOCS) and chance<.23:
            return 'rowing-skiff','permitted light boating water'
        if k==DINGHY and any(x in label for x in PADDLING_LOCS) and chance<.46:
            return 'touring-kayak','permitted paddle water'
        if k==DINGHY and chance<.52:
            return 'gaff-dinghy','traditional sailing dinghy on a cleared sailing circuit'
        if k==DINGHY and chance<.74 and any(x in label for x in OPEN_SAILING):
            return 'beach-cat','open dinghy sailing water with a wider swept footprint test'
        if k==YACHT and path=='coastal facilities' and label in ('plymouth sound','christchurch bay'):
            return 'sailing-cat','short cruising catamaran on a sheltered coastal sailing circuit'
        if k==YACHT and chance<.46:
            return 'gaff-cutter','traditional cruising cutter on a broad sailing circuit'
    if k==COASTER:
        if path=='coastal facilities':
            if label=='falmouth bay':return 'rescue-lifeboat','offshore training near Falmouth lifeboat station'
            if label=='poole bay':return 'pilot-rib','harbour service launch near the Poole approach'
            if label=='milford haven':return 'creel-boat','local inshore shellfish fleet near Milford Fish Docks'
            if neighborhood(route,FISHING_BASES,8600.):return 'creel-boat','coastal circuit close to a fishing harbour'
        if path=='fairway':
            if route.key==3253918421 and marker(route,190000,203800,5000.):
                return 'stern-trawler','working marked fairway near Milford Fish Docks'
            if label in ('the swale','medway') and chance<.42:
                return 'sailing-barge','traditional spritsail barge in the Medway and Swale'
            if neighborhood(route,FISHING_BASES,9400.):
                if chance<.48:return 'stern-trawler','small stern trawler on a fishing port approach'
                if chance<.84:return 'creel-boat','potting vessel on a fishing port approach'
            if neighborhood(route,WORKING_PORTS,9000.):
                if chance<.38:return 'harbour-tug','commercial tug on a marked port fairway'
                if chance<.66:return 'harbour-barge','local deck barge on a marked port fairway'
                if chance<.89:return 'pilot-rib','service RIB on a marked port fairway'
        if path=='ferry' and any(x in label for x in ('pleasure','salcombe','dartmouth','paignton','tenby','waterbus',
                                                       'pooley','st agnes','st martin','inchmahome','inveruglas')):
            return 'excursion-ferry','small mapped pedestrian ferry or sightseeing service'
    if k==FERRY and path=='ferry':
        if 'gourock' in label and 'passenger only' in label:
            return 'fast-cat-ferry','mapped passenger service with twin-hull precedent'
        if any(x in label for x in ('enterprise boats','pleasure','cruise','keswick launch','loch katrine','balloch',
                                    'glinridding','glenridding','cawsand','totnes to dartmouth','national trust',
                                    'oxford to abingdon','fowey - mevagissey','tarbet - luss','isle of may')):
            return 'excursion-ferry','mapped pedestrian or sightseeing service'
    return None


def envelope(model,length,beam):
    if model=='traditional-punt':return length+.99,max(beam,1.12*beam+.94)
    if model=='rowing-skiff':return length,.974*beam+2.67
    if model=='single-scull':return length,5.48
    if model=='touring-kayak':return length,max(beam,2.52)
    if model=='open-canoe':return length,max(beam,2.20)
    return length,beam


def bank_margin(r):
    return .46 if r.kind<=CRUISER else 3.9 if r.flags&MARINE else 1.25


def propose(r, model, reason):
    name = model['key']
    if not (model['route_mask']&(1<<r.kind)):
        raise ValueError(f'{name} is incompatible with {r.kind}')
    scale=.90+.17*unit(r.key ^ 0xa1d25ab7)
    # Irregular roles have different standard dimensions. We preserve their
    # full lateral silhouettes and only shorten them within plausible ranges.
    length = min(model['length']*scale,r.length*.96)
    beam = min(model['beam']*scale,r.beam*.96)
    large = {'broads-gaff':(9.48,2.62),'sailing-cat':(10.68,5.11),'sailing-barge':(14.3,3.9),
             'beach-cat':(4.87,2.18),'single-scull':(7.91,.39),'touring-kayak':(4.54,.63),
             'open-canoe':(4.92,.91),'fast-cat-ferry':(22.67,6.94)}
    if name in large:length,beam=large[name]
    if name=='excursion-ferry':
        length=min(model['length']*scale,r.length*.95)
        beam=min(r.beam*.94,length*.278)
    if name=='traditional-punt':length,beam=6.11,1.24
    if name=='river-trip':length,beam=min(9.4,r.length*.91),min(2.67,r.beam*.93)
    if name in ('stern-trawler','rescue-lifeboat','harbour-tug','harbour-barge'):
        floor = {'stern-trawler':(10.1,3.16),'rescue-lifeboat':(11.1,3.52),
                 'harbour-tug':(10.2,3.51),'harbour-barge':(11.0,3.60)}[name]
        length=max(length,floor[0]);beam=max(beam,floor[1])
    limits={'traditional-punt':1.05,'rowing-skiff':1.77,'single-scull':3.21,'touring-kayak':1.73,
            'open-canoe':1.35,'broads-gaff':2.75,'creel-boat':4.78,'stern-trawler':4.21,
            'harbour-tug':4.37,'harbour-barge':2.16,'river-trip':2.03}
    speed=min(r.speed,limits.get(name,r.speed))
    if name in ('pilot-rib','fast-cat-ferry') and r.kind>=COASTER:
        speed=min(9.7,r.speed*(1.22 if name=='fast-cat-ferry' else 1.14))
    length=round(length,3);beam=round(beam,3);speed=round(speed,4)
    safe_length,safe_beam=envelope(name,length,beam)
    margin=bank_margin(r)
    recheck=(safe_length>r.length+1.05*margin or safe_beam>r.beam+1.65*margin)
    if name in ('single-scull','traditional-punt','sailing-barge','broads-gaff','sailing-cat'):
        recheck=True
    return Candidate(r,model,length,beam,speed,reason,recheck)


def guards(choices,args):
    fresh=[choice for choice in choices if choice.recheck]
    if not fresh:
        return choices,{}
    features,_=select_features(args.raw)
    wet=LocalWet(features,args.vector,cached_structures(args.vector.parent/'monuments'/'maritime'),args.resources)
    sea=Sea(args.resources/'Britain'/'Cover.bin')
    confirmed=[]
    rejected={}
    tested=[]
    for choice in fresh:
        r=choice.route
        length,beam=envelope(choice.model['key'],choice.length,choice.beam)
        marine=bool(r.flags&MARINE)
        guard=2.8 if marine else .55 if r.kind<=CRUISER else 1.10
        hull=rectangles(r.xy,r.u,.5*length+guard,.5*beam+guard)
        swept=sh.convex_hull(sh.multipoints(np.concatenate((hull[:-1],hull[1:]),axis=1)))
        valid=True
        for (x,y), idx in groups((np.floor(r.xy[:-1]/STEP)*STEP).astype(int)):
            mapped,blockers=wet.tile(int(x),int(y))
            active=swept[idx]
            check=sh.covers(mapped,active)
            if marine and not check.all():
                check[~check]=sea.covers(active[~check])
                check &= ~sh.intersects(blockers,active)
            if not check.all():
                valid=False
                break
        if valid:
            confirmed.append(choice)
            tested.append(replace(r,length=length,beam=beam))
        else:
            rejected[r.key]='polygon or navigational exclusion'
    if tested:
        print(f'{len(tested)} widened or elongated hulls passed exact polygon sweep. Checking terrain.',flush=True)
        profiles=run_probe(tested,SimpleNamespace(probe=args.probe,scratch=args.output,resources=args.resources))
        for choice, probe, hit in zip(confirmed,tested,profiles):
            heights, good=render_profile(probe,hit,sea)
            if not good.all() or np.max(np.abs(probe.z-heights))>.51:
                rejected[probe.key]='rendered bank, obstruction or water datum'
    return [c for c in choices if c.route.key not in rejected],rejected


def write_bundle(path,choices,archive):
    rows=sorted(choices,key=lambda c:c.route.key)
    count,stamp=archive_stamp(archive)
    body=bytearray(EXT_HEADER.pack(EXT_MAGIC,len(rows),count,stamp))
    for c in rows:
        kind=c.route.kind|(RECHECKED if c.recheck else 0)
        body.extend(ASSIGNMENT.pack(c.route.key,c.model['id'],kind,c.length,c.beam,c.speed))
    temp=path.with_suffix('.part')
    temp.write_bytes(body)
    temp.replace(path)
    return hashlib.sha256(body).hexdigest()


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--routes',type=Path,default=ROOT.parent/'assets'/'Activity'/'WaterRoutes.bin')
    p.add_argument('--cameras',type=Path,default=CHECK/'cameras.json')
    p.add_argument('--protected',type=Path,default=CHECK/'open-water-views.json')
    p.add_argument('--rig',type=Path,default=CHECK/'rig-cases.txt')
    p.add_argument('--resources',type=Path,default=RESOURCES)
    p.add_argument('--raw',type=Path,default=CHECK/'raw')
    p.add_argument('--vector',type=Path,default=ROOT/'cache'/'vector')
    p.add_argument('--probe',type=Path,default=CHECK/'terrain-samples')
    p.add_argument('--output',type=Path,default=CHECK/'new')
    args=p.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    catalog={item['key']:item for item in json.loads(Path(__file__).with_name('variants.json').read_text())}
    snapshots=json.loads(args.cameras.read_text())
    keep=protected(args.protected,args.rig)
    routes=list(read_routes(args.routes,snapshots))
    plans=[]
    for r in routes:
        match=select(r) if r.key not in keep and r.label else None
        if match:
            name,reason=match
            plans.append(propose(r,catalog[name],reason))
    print(f'{len(plans)} assignments proposed, {sum(c.recheck for c in plans)} require a fresh sweep',flush=True)
    choices,rejected=guards(plans,args)
    sha=write_bundle(args.output/'WaterFleet.bin',choices,args.routes)
    evidence=[]
    for c in choices:
        r=c.route
        evidence.append(dict(route_key=r.key,route=r.label,source=r.evidence,kind=r.kind,
                             variant=c.model['key'],variant_id=c.model['id'],length=c.length,beam=c.beam,speed=c.speed,
                             rechecked=c.recheck,rationale=c.rationale))
    assigned=dict(Counter(c.model['key'] for c in choices))
    out=dict(routes=len(routes),preserved=len(routes)-len(choices),assigned=len(choices),by_variant=assigned,
             new_sweeps=sum(c.recheck for c in choices),rejected=rejected,
             bundle_sha256=sha,protected=sorted(keep),assignments=evidence)
    (args.output/'fleet-report.json').write_text(json.dumps(out,indent=2)+'\n')
    print(json.dumps({k:out[k] for k in ('routes','preserved','assigned','new_sweeps','by_variant','bundle_sha256')},indent=2))


if __name__=='__main__':
    main()
