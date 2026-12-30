#!/usr/bin/env python3
"""Write reproducible exhibit specimens and normalized camera suggestions."""

import argparse
import json
from pathlib import Path
import re

from catalogue import SPECIES

DIMORPHIC={'Osprey','Peregrine','Eagle','MarshHarrier','HenHarrier','Mallard','Pheasant','Grouse','Swan'}
AGE_MARKS={'Heron','Egret','Swan','Greylag','Mallard','Osprey','Lapwing','Peregrine',
           'Eagle','MarshHarrier','HenHarrier','Puffin','Cormorant','Kittiwake','Kingfisher','Goldfinch'}
SEASON_MARKS={'Puffin','Guillemot','Kittiwake','Lapwing','Mallard','Tern'}
PERCH={'Heron','Egret','Swan','Mallard','Jackdaw','Rook','Magpie','Pheasant','Puffin','Grouse','Kingfisher','Goldfinch','Jay'}
BANK={'Kestrel','Osprey','Peregrine','Eagle','MarshHarrier','HenHarrier','Tern','Kittiwake','Swift'}
HERO_EYE=[.87,-1.66,.77]


def deterministic(seed):
    seed=(seed^(seed>>16))*0x7feb352d&0xffffffff
    seed=(seed^(seed>>15))*0x846ca68b&0xffffffff
    return (seed^(seed>>16))/4294967296


def specimen_seed(key,female,young):
    threshold=.22 if key in ('Swan','Mallard','Pheasant','Eagle') else .17
    from_seed=11 if not young else 113
    return next(seed for seed in range(from_seed,10000)
                if (deterministic(seed+991)<.5)==female and (deterministic(seed+705)<threshold)==young)


def shot(caption,seed,cycle,pose,day,span,perch=False):
    eye=([.97,-1.30,.51] if perch else HERO_EYE)
    return dict(label=caption,seed=seed,pose=pose,ordinal=day,cycle=cycle,
                eye=[round(k*span,5) for k in eye],aim=[round(.035*span,5),0.,round((-.014 if perch else 0.)*span,5)],
                tanH=.285 if perch else .31)


def main(args):
    base=json.loads(args.original_metadata.read_bytes())['species']
    identities=[dict(name=v['common'],science=v['scientific'],id=key) for key,v in
                zip(('Kite','Buzzard','Raven','Kestrel','Gull','Gannet','Pinkfoot','Brent','Starling','Pigeon','Swallow','Oystercatcher'),base)]
    identities.extend(dict(name=x.name,science=x.scientific,id=x.enum) for x in SPECIES)
    spans=[]
    for filename in ('BirdActivityModels.hpp','BirdMorphs.hpp'):
        data=(args.headers/filename).read_text()
        if filename=='BirdActivityModels.hpp':data=data.partition('Morph anatomy[]={')[2].partition('#include')[0]
        spans.extend(float(s) for s in re.findall(r'^    \{(\d*\.?\d+),',data,re.MULTILINE))
    if len(identities)!=len(spans):raise ValueError('Anatomy and gallery indices differ')
    rows=[]
    for i,(bird,span) in enumerate(zip(identities,spans)):
        key=bird['id']
        adult=17 if i<12 else specimen_seed(key,False,False)
        specimens=[shot('Representative flight',adult,.94 if key in BANK else .96,
                        'Bank' if key in BANK else 'Glide' if key in ('Kite','Gannet','Gull') else 'Flight',166,span)]
        specimens.append(shot('Spread-wing view',adult,.12,'Glide',166,span))
        if key in PERCH:specimens.append(shot('Resting posture',adult,.22,'Perched',166,span,True))
        if key in DIMORPHIC:
            hen=specimen_seed(key,True,False)
            specimens.append(shot('Adult female',hen,.22,'Perched' if key in PERCH else 'Glide',166,span,key in PERCH))
        if key in AGE_MARKS:
            juvenile=specimen_seed(key,False,True)
            specimens.append(shot('Immature plumage',juvenile,.53,'Glide',166,span))
        if key in SEASON_MARKS:
            specimens.append(shot('Non-breeding appearance',adult,.36,'Glide',27,span))
        rows.append(dict(**bird,variant=i,wingspanMetres=span,specimens=specimens))
    args.output.write_text(json.dumps(dict(api='birdshow::draw',axis='metres, +X forward, +Y left, +Z up',
                                           posture=['Flight','Glide','Bank','Perched','Takeoff'],variants=rows),
                                      indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('original_metadata',type=Path)
    p.add_argument('headers',type=Path)
    p.add_argument('output',type=Path)
    main(p.parse_args())
