#!/usr/bin/env python3
"""Append original habitat-driven birds to the existing Atlas database."""

import argparse
from collections import Counter, defaultdict
import hashlib
import json
import math
from pathlib import Path
import sys

import numpy as np
import pyproj
from scipy.ndimage import distance_transform_edt, uniform_filter

from catalogue import SENSITIVE, SPECIES

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import bake as legacy

BASE_COUNT=len(legacy.SPECIES)


class Habitat(legacy.Terrain):
    def __init__(self,resources):
        super().__init__(resources)
        self.low=1.-legacy.soft(self.elevation,155.,470.)
        self.rich=legacy.soft(self.fields,.28,.76)*(1.-legacy.soft(self.towns,.18,.65))
        self.edge=legacy.soft(self.woods,.039,.31)*legacy.soft(self.fields,.18,.60)
        self.urban=legacy.soft(self.towns,.035,.37)
        self.moor=legacy.soft(self.elevation,180.,445.)*legacy.soft(self.relief,63.,218.)*(1.-legacy.soft(self.woods,.16,.44))
        self.mountain=legacy.soft(self.elevation,230.,680.)*legacy.soft(self.relief,111.,442.)
        self.seafront=1.-legacy.soft(self.sea_distance,390.,6250.)
        self.inshore=(1.-legacy.soft(self.land_distance,750.,5600.))*self.sea*self.valid
        self.shelf=legacy.soft(self.land_distance,480.,1300.)*(1.-legacy.soft(self.land_distance,5700.,13900.))*self.sea*self.valid
        self.marine=legacy.soft(self.land_distance,1100.,4500.)*(1.-legacy.soft(self.land_distance,9100.,17500.))*self.sea*self.valid
        # Shore pixels also include intertidal water. Differentiate
        # freshwater sources for river and inland lake specialists.
        self.fresh_distance=distance_transform_edt(~self.fresh).astype(np.float32)*legacy.STEP
        fraction=uniform_filter(self.fresh.astype(np.float32),9)
        self.hydro=1.-legacy.soft(self.fresh_distance,420.,2730.)
        self.pond=self.hydro*(.33+.67*legacy.soft(fraction,.012,.067))
        self.tide=(1.-legacy.soft(self.wet_distance,290.,2450.))*self.seafront
        self.hollow=1.-legacy.soft(self.elevation,35.,155.)
        self.woodline=legacy.soft(self.woods,.10,.58)*self.land

    def expanded(self,key):
        fields=self.rich
        shore=self.seafront
        low=self.low
        land=self.land
        wet=self.pond
        edge=self.edge
        towns=self.urban
        coast=self.tide
        sea=self.inshore
        if key=='Heron':return land*(.91*wet+.41*coast+.19*self.hydro*edge)*(.57+.43*low)+.32*self.fresh
        if key=='Egret':return land*(.73*wet+.82*coast+.22*self.hydro*fields)*low+.52*self.shore
        if key=='Swan':return (land*(.99*wet+.58*self.hydro*fields)+.44*self.fresh)*low
        if key=='Greylag':return (land*fields*(.74*self.hydro+.39*shore+.16*wet)+.47*self.fresh+.31*self.shore)*low
        if key=='Mallard':return (land*(.87*wet+.29*self.hydro*towns+.22*coast)+.62*self.fresh+.25*self.shore)*(.58+.42*low)
        if key=='Osprey':return (.76*land*wet+.75*self.fresh+.13*land*coast)*(.67+.33*low)
        if key=='Lapwing':return land*fields*(.35+.58*wet+.23*self.hollow)*(.46+.54*low)+.36*self.shore
        if key=='Curlew':return land*(.81*self.moor+.54*coast*fields+.41*wet*fields)+.71*self.shore+.49*sea*coast
        if key=='Swift':return land*low*(.80*towns+.27*self.hydro+.23*fields)*(1.-.42*self.woodline)
        if key=='Martin':return land*(.57*fields+.64*towns+.16*self.hydro)*(.56+.44*low)
        if key=='Jackdaw':return land*(.63*towns+.54*fields+.30*edge+.23*shore)*(.67+.33*low)
        if key=='Rook':return land*(.75*fields+.19*towns+.34*edge)*(.68+.32*low)
        if key=='Magpie':return land*(.74*towns+.54*edge+.31*fields)*low
        if key=='Pheasant':return land*(.81*edge+.42*fields+.33*self.woodline)*(.28+.72*low)
        if key=='Tern':return .80*sea+.89*self.shore+.64*self.fresh+.36*land*wet*shore
        if key=='Peregrine':return land*(.88*shore*legacy.soft(self.relief,45.,211.)+.62*self.mountain+.58*towns)+.24*sea
        if key=='Eagle':return land*(.88*self.mountain+.28*self.moor)*(1.-.82*self.woodline)
        if key=='MarshHarrier':return low*(land*self.hollow*(.94*wet+.59*coast*fields+.11*self.hydro*fields)+.54*self.shore)
        if key=='HenHarrier':return land*(.83*self.moor+.22*self.mountain+.24*coast*self.hollow)
        if key=='Puffin':return .86*self.shelf+.36*self.marine
        if key=='Guillemot':return .93*self.shelf+.41*self.marine
        if key=='Cormorant':return .58*sea+.61*self.shore+.78*self.fresh+.43*land*wet
        if key=='Kittiwake':return .48*self.shelf+.76*self.marine+.32*sea
        if key=='Grouse':return land*self.moor*(.78+.14*self.mountain)
        if key=='Kingfisher':return .73*self.fresh+.71*land*wet+.33*land*self.hydro*edge
        if key=='Goldfinch':return land*(.51*edge+.42*fields+.48*towns)*(.64+.36*low)
        if key=='Jay':return land*(.79*self.woodline+.38*edge)*(1.-.68*self.mountain)
        raise ValueError(key)


def factors(key,east,north):
    """Broad original gradients. The model has no known colonies or nests."""
    n=float(legacy.soft(north,404000.,778000.))
    s=1.-float(legacy.soft(north,168000.,538000.))
    e=float(legacy.soft(east,298000.,562000.))
    w=1.-float(legacy.soft(east,236000.,437000.))
    if key in ('Eagle','HenHarrier','Grouse'):
        defaults={'Eagle':(.015,1.32,.97),'HenHarrier':(.18,.79,.41),'Grouse':(.07,1.,.44)}
        base,strength,western=defaults[key]
        return base+strength*n*(.57+western*w)
    if key=='Osprey':return .29+.62*n+.24*w
    if key=='Egret':return .14+.95*s+.32*e*(1.-n)
    if key=='MarshHarrier':return .12+.48*s+.90*e*(1.-.48*n)
    if key in ('Puffin','Guillemot','Kittiwake'):return .17+.91*n+.33*w
    if key=='Lapwing':return .67+.41*e
    if key=='Curlew':return .70+.34*n+.30*w
    if key=='Pheasant':return .55+.71*s+.17*e
    if key=='Kingfisher':return .48+.46*s+.17*e
    if key=='Greylag':return .50+.39*n+.35*e
    if key in ('Swift','Martin'):return .64+.43*s
    return 1.


def observations(filename):
    data=json.loads(filename.read_bytes())
    if len(data['windows'])!=len(legacy.WINDOWS) or len(data['species'])!=len(SPECIES):
        raise ValueError('Expanded observations and programme species differ')
    if not all(d['licence'] in ('CC0_1_0','CC_BY_4_0') for d in data['datasets']):
        raise ValueError('Unverified source licence')
    for cfg,row in zip(SPECIES,data['species']):
        if cfg.name!=row['common'] or cfg.enum!=row['id'] or len(row['months'])!=12:
            raise ValueError('Expanded observation order changed')
    return data


def weights(row,config,effort):
    totals=np.asarray(row['regions'],dtype=np.float32)
    compare=max(60.,float(np.sum(totals)))*effort
    # Observation effort differs by habitat and latitude. These broad
    # priors are deliberately weak and cannot place individual birds.
    blend=.17 if config.enum in SENSITIVE else .31
    evidence=np.clip(((totals+compare*.76+12.)/(compare*1.76+12.))**blend,.69,1.44)
    months=np.asarray(row['months'],dtype=np.float32)
    timing=np.round(255*np.asarray(config.seasons)*(.84+.16*np.sqrt((months+1.)/(months.max()+1.))))
    return evidence,timing.astype('u1')


def build(args):
    meta=observations(args.observations)
    base=args.base.read_bytes()
    magic,n,width,nroles,nmonths=legacy.HEADER.unpack_from(base)
    if (magic,width,nroles,nmonths)!=(legacy.MAGIC,legacy.POST.size,BASE_COUNT,12):
        raise ValueError('Need the existing twelve-species distribution')
    stop=legacy.HEADER.size+12*BASE_COUNT
    previous=base[stop:]
    if len(previous)!=n*width:raise ValueError('Invalid existing bird distribution')
    original_month=base[legacy.HEADER.size:stop]
    terrain=Habitat(args.resources)
    rows,cols=len(terrain.north)//legacy.BIN,len(terrain.east)//legacy.BIN
    e,north=np.meshgrid(legacy.WEST+(np.arange(cols)+.5)*legacy.WIDTH,
                       legacy.SOUTH+(np.arange(rows)+.5)*legacy.WIDTH)
    project=pyproj.Transformer.from_crs(27700,4326,always_xy=True)
    lon,lat=project.transform(e,north)
    windows=[[legacy.window(x,y) for x,y in zip(er,nr)] for er,nr in zip(lon,lat)]
    effort=sum(np.asarray(b['regions'],dtype=np.float64) for b in meta['species'] if b['id'] in ('Jackdaw','Pheasant','Mallard','Magpie'))
    effort=(effort+21.)/sum(effort+21.)
    extra,calendar=[],[]
    names=[pair[0] for pair in legacy.SPECIES]+[p.name for p in SPECIES]
    cells=defaultdict(lambda:[0.,0.,0])
    per_role=Counter()
    by_role=defaultdict(set)
    by_habitat=defaultdict(Counter)

    def add(x,y,role,flags,strength,duty,midday,months):
        i=math.floor((x+502000-legacy.WEST)/legacy.WIDTH)
        j=math.floor((y+108000-legacy.SOUTH)/legacy.WIDTH)
        cell=cells[i,j]
        cell[0]+=duty*midday*strength*months[5]/255.
        cell[1]+=duty*midday*strength*months[0]/255.
        cell[2]|=1<<role
        per_role[role]+=1
        by_role[role].add((i,j))
        for bit,key in enumerate(('coast','wetland','upland','wooded','offshore')):
            if flags&(1<<bit):by_habitat[role][key]+=1

    for x,y,_,_,strength,_,role,flags,_,_ in legacy.POST.iter_unpack(previous):
        add(x,y,role,flags,strength,legacy.DUTY[role],legacy.MIDDAY[role],original_month[12*role:12*role+12])

    for role,(cfg,sample) in enumerate(zip(SPECIES,meta['species']),BASE_COUNT):
        grid=terrain.expanded(cfg.enum).astype('f4')
        regional,months=weights(sample,cfg,effort)
        calendar.append(months.tobytes())
        for j in range(rows):
            for i in range(cols):
                height,width=j*legacy.BIN,i*legacy.BIN
                raw=grid[height:height+legacy.BIN,width:width+legacy.BIN].reshape(-1)
                eligible=np.flatnonzero(raw>.13)
                if not eligible.size:continue
                window=windows[j][i]
                adjusted=(.91 if window is None else regional[window])*factors(cfg.enum,e[j,i],north[j,i])
                if adjusted<.065:continue
                suitable=raw[eligible].astype('f8')
                seed=np.random.default_rng(np.random.SeedSequence([1882191,role,i,j]))
                chance=cfg.density*(legacy.STEP/1000)**2*suitable.sum()*adjusted
                count=min(33,int(chance+seed.random()),len(eligible))
                if not count:continue
                choices=seed.choice(eligible,p=suitable/suitable.sum(),replace=False,size=count)
                occupied=[]
                for c in choices:
                    yy,xx=height+c//legacy.BIN,width+c%legacy.BIN
                    x,y=terrain.east[xx]+seed.uniform(-142.,142.),terrain.north[yy]+seed.uniform(-142.,142.)
                    if any((x-u)**2+(y-v)**2<cfg.spacing**2 for u,v in occupied):continue
                    occupied.append((x,y))
                    z=float(terrain.elevation[yy,xx])
                    intensity=.43+.48*min(1.,float(raw[c])/.77)
                    coast=terrain.sea_distance[yy,xx]<6800. and terrain.land_distance[yy,xx]<17500.
                    wet=terrain.wet_distance[yy,xx]<2600. and terrain.wetlands[yy,xx]>.011
                    up=z>195. and terrain.relief[yy,xx]>130.
                    flags=int(coast)+2*int(wet)+4*int(up)+8*int(terrain.woods[yy,xx]>.16)+16*int(terrain.sea[yy,xx])
                    heading=float(terrain.tangent[yy,xx]) if coast and cfg.coastal else seed.uniform(-math.pi,math.pi)
                    serial=int(seed.integers(1,2**32,dtype=np.uint64))
                    x,y=x-502000.,y-108000.
                    extra.append(legacy.POST.pack(x,y,z,heading,intensity,serial,role,flags,0,0))
                    add(x,y,role,flags,intensity,cfg.duty,cfg.midday,months)
        if len(by_role[role])<25:raise ValueError(f'Inadequate regional habitat for {cfg.name}')
        print(cfg.name,per_role[role],len(by_role[role]),flush=True)
    binary=legacy.HEADER.pack(legacy.MAGIC,n+len(extra),legacy.POST.size,len(names),12)+original_month+b''.join(calendar)+previous+b''.join(extra)
    if len(extra)<8000 or n+len(extra)>290000:
        raise ValueError('Unexpected expanded population size')
    table=[[round((legacy.WEST+i*legacy.WIDTH)/1000,1),round((legacy.SOUTH+j*legacy.WIDTH)/1000,1),
            round(c[0]*100),round(c[1]*100),c[2]&0xffffffff,c[2]>>32] for (i,j),c in sorted(cells.items())]
    path=args.output/'Activity/BirdsHabitat.bin'
    temp=path.with_suffix('.partial.bin');temp.write_bytes(binary);temp.replace(path)
    digest=hashlib.sha256(binary).hexdigest()
    summary=dict(original=n,additional=len(extra),anchors=n+len(extra),cells=len(cells),species=len(names),
                 counts={names[role]:dict(id=role,anchors=per_role[role],cells=len(by_role[role]),habitats=by_habitat[role])
                         for role in range(len(names))},
                 broadCounts=sum(b['national'] for b in meta['species']),sha256=digest,size=len(binary))
    (args.output/'coverage.json').write_text(json.dumps(summary,indent=2,sort_keys=True)+'\n')
    (args.output/'map.json').write_text(json.dumps(dict(step=12,cells=table,species=names,
        units=['BNG SW easting km','BNG SW northing km','June midday groups ×100','January midday groups ×100',
               'presence bits 0–31 (unsigned)','presence bits 32–63 (unsigned)']),separators=(',',':'))+'\n')
    print(n,'original anchors and',len(extra),'new anchors.',len(cells),'cells.',digest)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('resources',type=Path)
    p.add_argument('observations',type=Path)
    p.add_argument('base',type=Path)
    p.add_argument('output',type=Path)
    build(p.parse_args())
