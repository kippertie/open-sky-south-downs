#!/usr/bin/env python3
"""Build fictional British bird habitat anchors from open mapped habitat and CC0 totals."""

import argparse
from collections import Counter, defaultdict
import hashlib
import json
import math
from pathlib import Path
import struct

import numpy as np
import pyproj
from scipy.ndimage import distance_transform_edt, maximum_filter, minimum_filter, uniform_filter

from observations import SPECIES, WINDOWS

KITE, BUZZARD, RAVEN, KESTREL, GULL, GANNET, PINKFOOT, BRENT, STARLING, PIGEON, SWALLOW, OYSTER = range(12)
WEST, SOUTH, EAST, NORTH = 64000, -4200, 712000, 1015800
STEP, WIDTH = 400, 12000
BIN = WIDTH // STEP
MAGIC = b'OSABRD01'
HEADER = struct.Struct('<8s4I')
POST = struct.Struct('<5fI4B')
# Each value is the typical upper number of candidate centres per square
# kilometre of good habitat. Encounter rates and group sizes are separate.
DENSITY = (.14, .17, .14, .13, .29, .19, .36, .39, .145, .24, .185, .32)
# Resident and migratory windows. Monthly CC0 proportions lightly modulate
# their interiors; phenology keeps visitors out of unsuitable seasons.
SEASONS = (
    (.87,.86,.94,1.,1.,.96,.88,.84,.86,.9,.94,.89),
    (.69,.74,.92,1.,1.,.98,.9,.88,.88,.78,.72,.66),
    (.91,.92,.96,1.,1.,.89,.86,.88,.94,1.,.96,.91),
    (.77,.80,.87,1.,1.,1.,.91,.87,.85,.77,.75,.73),
    (.92,.85,.84,.88,.91,.97,1.,1.,.95,.93,.93,.94),
    (.11,.19,.43,.72,.98,1.,1.,.96,.78,.51,.24,.12),
    (.99,1.,.90,.49,.07,.0,.0,.0,.26,.88,1.,1.),
    (1.,1.,.91,.60,.11,.0,.0,.0,.14,.78,1.,1.),
    (1.,.99,.86,.62,.48,.41,.49,.54,.65,.84,.96,1.),
    (.73,.73,.76,.85,.92,.88,.82,.88,1.,.98,.92,.8),
    (.0,.0,.02,.52,.96,1.,1.,.98,.95,.38,.015,.0),
    (.91,.89,.94,.88,.80,.79,.81,.88,.98,1.,.97,.92),
)
# Reference event duty cycles match the midpoints of the runtime periods and
# encounter durations. Used only in the public overview of expected groups.
DUTY = (.25,.31,.27,.29,.36,.28,.21,.24,.25,.27,.34,.27)
MIDDAY = (.95,.98,.82,.78,.78,.89,.37,.53,.53,.71,.93,.83)


def unit(x):
    return np.clip(x, 0., 1.)


def soft(x, start, end):
    x = unit((x-start)/(end-start))
    return x*x*(3-2*x)


class Terrain:
    def __init__(self, root):
        # Read through memory mappings at 400 m stations with no copy of
        # either full Great Britain raster. Working rasters are ~4M values.
        bitfield = np.memmap(root/'Britain/Cover.bin', 'u1', 'r', shape=(50000,17500))
        height = np.memmap(root/'Britain/Ground.bin', '<i2', 'r', shape=(20000,14000))
        self.east = np.arange(WEST+STEP//2, EAST, STEP)
        self.north = np.arange(SOUTH+STEP//2, NORTH, STEP)
        self.valid = ((self.north[:,None]>=0)&(self.north[:,None]<1000000)&
                      (self.east[None,:]>=0)&(self.east[None,:]<700000))
        x, y = np.clip(self.east//20,0,34999), np.clip(self.north//20,0,49999)
        classes = bitfield[np.ix_(y,x//2)]
        classes = (classes >> (4*(x&1))) & 7
        classes[~self.valid] = 0
        x, y = np.clip(self.east//50,0,13999), np.clip(self.north//50,0,19999)
        self.elevation = height[np.ix_(y,x)].astype(np.float32)*.1
        self.elevation[~self.valid] = 0
        self.land = (classes!=0)&(classes!=6)&(classes!=7)
        self.fresh = classes==6
        self.shore = classes==7
        self.sea = classes==0
        self.open = classes==1
        self.wood = classes==2
        self.town = (classes==3)|(classes==4)|(classes==5)
        self.fields = uniform_filter(self.open.astype(np.float32), 7)
        self.woods = uniform_filter(self.wood.astype(np.float32), 7)
        self.towns = uniform_filter(self.town.astype(np.float32), 7)
        self.land_distance = distance_transform_edt(self.sea).astype(np.float32)*STEP
        self.sea_distance = distance_transform_edt(~self.sea).astype(np.float32)*STEP
        self.wet_distance = distance_transform_edt(~(self.fresh|self.shore)).astype(np.float32)*STEP
        self.wetlands = uniform_filter((self.fresh|self.shore).astype(np.float32),11)
        self.relief = maximum_filter(self.elevation, 11)-minimum_filter(self.elevation, 11)
        self.slope = np.hypot(*np.gradient(self.elevation))/STEP
        # Broad coastal gradients give a tangent for shore-parallel flight.
        # Beyond it, the land model provides the aircraft's live clearance.
        dy, dx = np.gradient(uniform_filter(self.sea_distance-self.land_distance, 7))
        self.tangent = np.arctan2(dy,-dx)

    def weights(self, species):
        low = 1.-soft(self.elevation,250.,650.)
        open_rural = soft(self.fields,.29,.78)*(1.-soft(self.towns,.16,.45))
        wooded_edges = soft(self.woods,.035,.27)*soft(self.fields,.22,.65)
        upland = soft(self.elevation,155.,530.)*soft(self.relief,75.,340.)
        climate = 1.-.84*soft(self.elevation,690.,1140.)
        fresh = (1.-soft(self.wet_distance,440.,3150.))*(.31+.69*soft(self.wetlands,.010,.095))
        near_sea = 1.-soft(self.sea_distance,550.,9200.)
        sea_margin = 1.-soft(self.land_distance,590.,4600.)
        tidal = 1.-soft(self.wet_distance,790.,4450.)
        if species==KITE:
            return self.land*low*(.78*wooded_edges+.16*open_rural+.13*soft(self.relief,52.,241.))*climate
        if species==BUZZARD:
            return self.land*climate*((.41+.49*low)*wooded_edges+.37*open_rural+.21*upland)*.91
        if species==RAVEN:
            cliff=near_sea*soft(self.relief,40.,205.)
            return self.land*climate*(.72*upland+.56*cliff+.14*open_rural*(1.-low)+.025*wooded_edges)
        if species==KESTREL:
            return self.land*climate*(.68*open_rural+.16*wooded_edges+.18*upland)*(1.-.85*soft(self.woods,.38,.68))
        if species==GULL:
            return .86*(near_sea*(.70*self.sea*sea_margin+.38*(self.land|self.shore)*low)+
                        .19*self.land*low*soft(self.towns,.035,.21)+.12*self.land*low*fresh)
        if species==GANNET:
            return .83*(self.sea*self.valid)*soft(self.land_distance,470.,1550.)*(1.-soft(self.land_distance,6700.,14500.))
        if species==PINKFOOT:
            wetlow=low*(1.-soft(self.elevation,45.,220.))
            return wetlow*(.64*self.land*open_rural*(.72*near_sea+.44*fresh)+.29*self.shore*tidal)
        if species==BRENT:
            return low*(.91*self.shore+.62*self.sea*sea_margin*tidal+.51*self.land*open_rural*near_sea*tidal)*.91
        if species==STARLING:
            return low*(.66*self.land*open_rural+.33*self.land*soft(self.towns,.045,.24)+.17*self.land*fresh)
        if species==PIGEON:
            return self.land*climate*(.83*wooded_edges+.35*open_rural+.11*low*soft(self.towns,.045,.21))
        if species==SWALLOW:
            return self.land*climate*(.51*open_rural+.32*low*fresh+.24*wooded_edges)*(.62+.38*low)
        if species==OYSTER:
            return (.88*self.shore+.63*self.sea*sea_margin*tidal+.24*self.land*low*near_sea*tidal+
                    .17*self.land*fresh*open_rural*(.94-.65*low))
        raise ValueError(species)


def population(meta):
    if len(meta['species'])!=len(SPECIES) or set(meta['licences'])!={'CC0_1_0','CC_BY_4_0'} or len(meta['windows'])!=len(WINDOWS):
        raise ValueError('Unverified aggregate dataset')
    value=np.asarray([row['regions'] for row in meta['species']],dtype=float)
    month=np.asarray([row['months'] for row in meta['species']],dtype=float)
    if value.shape!=(12,12) or month.shape!=(12,12) or np.any(value<0) or np.any(month<0):
        raise ValueError('Wrong bird aggregate shape')
    for a,b in zip(SPECIES,meta['species']):
        if a!=(b['common'],b['scientific']):
            raise ValueError('Species taxonomy and runtime order disagree')
    # Counts are informative at regional scale but do not estimate abundance.
    # Use common terrestrial species as an effort proxy and shrink sparse
    # regions toward the national species share before applying soft bounds.
    reference = value[[BUZZARD,STARLING,PIGEON,SWALLOW]].sum(axis=0)
    reference = (reference+max(15.,reference.mean()*.22))/(reference.sum()+12*max(15.,reference.mean()*.22))
    compare = value.sum(axis=1)[:,None]*reference[None,:]
    scale = ((value+.47*compare+3.)/(1.47*compare+3.))**.39
    scale = np.clip(scale,.43,1.92)
    calendar = np.clip(np.asarray(SEASONS)*(.79+.21*np.sqrt((month+1.)/(month.max(axis=1)[:,None]+1.))),0.,1.)
    return scale, np.rint(255*calendar).astype('u1')


def area_scale(role,x,y):
    # Broad differences supported by the ecological accounts. All curves
    # are original model weights and never delineate a survey site or nest.
    if role==KITE:
        midlands = math.exp(-((x-446000)/134000)**2-((y-211000)/171000)**2)
        west_wales = math.exp(-((x-272000)/110000)**2-((y-253000)/159000)**2)
        central_scotland = math.exp(-((x-276000)/143000)**2-((y-674000)/151000)**2)
        return .22+1.13*midlands+.76*west_wales+.45*central_scotland
    if role==RAVEN:
        return .65+.48*float(soft(y,370000.,745000.))+.31*(1.-float(soft(x,310000.,510000.)))
    if role==GANNET:
        return .29+.84*float(soft(y,470000.,840000.))+.23*(1.-float(soft(x,265000.,495000.)))
    if role==PINKFOOT:
        east=math.exp(-((x-502000)/152000)**2-((y-427000)/250000)**2)
        northwest=math.exp(-((x-332000)/89000)**2-((y-434000)/159000)**2)
        northeast=math.exp(-((x-437000)/128000)**2-((y-781000)/147000)**2)
        return .04+.93*east+.83*northwest+1.02*northeast
    if role==BRENT:
        east=float(soft(x,340000.,586000.))*(1.-float(soft(y,355000.,610000.)))
        south=math.exp(-((x-449000)/209000)**2-((y-94000)/114000)**2)
        return .09+.83*east+.78*south
    return 1.


def window(longitude,latitude):
    for j,(west,south,east,north) in enumerate(WINDOWS):
        if west<=longitude<east and south<=latitude<north:
            return j
    return None


def anchors(args):
    meta = json.loads(args.observations.read_bytes())
    regional, calendar = population(meta)
    terrain = Terrain(args.resources)
    project = pyproj.Transformer.from_crs(27700,4326,always_xy=True)
    rows, cols = len(terrain.north)//BIN, len(terrain.east)//BIN
    east_centre = WEST+WIDTH*(np.arange(cols)+.5)
    north_centre = SOUTH+WIDTH*(np.arange(rows)+.5)
    lon, lat = project.transform(*np.meshgrid(east_centre,north_centre))
    windows = np.asarray([window(x,y) for x,y in zip(lon.ravel(),lat.ravel())],dtype=object).reshape(rows,cols)
    blocks = defaultdict(lambda: [0.,0.,0])
    approved = defaultdict(set)
    per_role = Counter()
    habitats = Counter()
    packed = []
    for role, (name, _) in enumerate(SPECIES):
        weights = terrain.weights(role).astype(np.float32)
        for j in range(rows):
            for i in range(cols):
                lower, left = j*BIN,i*BIN
                raw = weights[lower:lower+BIN,left:left+BIN].reshape(-1)
                eligible = np.flatnonzero(raw>.095)
                if not eligible.size:
                    continue
                region = windows[j,i]
                adjustment = regional[role,region] if region is not None else .78
                adjustment *= area_scale(role,east_centre[i],north_centre[j])
                w = raw[eligible].astype(np.float64)
                expected = w.sum() * (STEP/1000)**2 * DENSITY[role] * adjustment
                fixed = np.random.default_rng(np.random.SeedSequence([101731,role,i,j]))
                count=min(61,int(expected+fixed.random()),len(eligible))
                if not count:
                    continue
                # Weighted, reproducible centres. Weighted sampling without
                # replacement avoids repeated use of a small field or jetty.
                choice=fixed.choice(eligible,p=w/w.sum(),replace=False,size=count)
                sites=[]
                spacing=(1000 if role in (KITE,BUZZARD,RAVEN,KESTREL) else 535)**2
                for station in choice:
                    gy,gx=lower+station//BIN,left+station%BIN
                    x=float(terrain.east[gx])+fixed.uniform(-.4,.4)*STEP
                    y=float(terrain.north[gy])+fixed.uniform(-.4,.4)*STEP
                    if any((x-oldx)**2+(y-oldy)**2<spacing for oldx,oldy in sites):
                        continue
                    sites.append((x,y))
                    floor=float(terrain.elevation[gy,gx])
                    intensity=.43+.53*min(1.,float(raw[station])/.72)
                    coast=terrain.sea_distance[gy,gx]<6800. and terrain.land_distance[gy,gx]<14500.
                    wet=terrain.wet_distance[gy,gx]<2400. and terrain.wetlands[gy,gx]>.012
                    upland=floor>225. and terrain.relief[gy,gx]>120.
                    woods=terrain.woods[gy,gx]>.16
                    flags=int(coast)+2*int(wet)+4*int(upland)+8*int(woods)+16*int(terrain.sea[gy,gx])
                    angle=float(terrain.tangent[gy,gx]) if coast and role in (GULL,GANNET,BRENT,OYSTER) else fixed.uniform(-math.pi,math.pi)
                    seed=int(fixed.integers(1,2**32,dtype=np.uint64))
                    packed.append(POST.pack(x-502000,y-108000,floor,angle,intensity,seed,role,flags,0,0))
                    approved[role].add((i,j))
                    per_role[name]+=1
                    for key, condition in [('coastal',coast),('wetland',wet),('upland',upland),('wooded',woods),('open sea',flags&16)]:
                        if condition:habitats[key]+=1
                    cells=blocks[i,j]
                    for column, month in ((0,5),(1,0)):
                        cells[column]+=DUTY[role]*MIDDAY[role]*intensity*calendar[role,month]/255.
                    cells[2]|=1<<role
    if len(blocks)<700 or len(packed)<4500 or any(len(v)<22 for v in approved.values()):
        raise ValueError('Habitat, geography or species coverage failed')
    if not (calendar[PINKFOOT,5]==calendar[BRENT,5]==calendar[SWALLOW,0]==0 and calendar[SWALLOW,5]>160):
        raise ValueError('Seasonal migration gates are inconsistent')
    binary=HEADER.pack(MAGIC,len(packed),POST.size,len(SPECIES),12)+calendar.tobytes()+b''.join(packed)
    overview=[[round((WEST+i*WIDTH)/1000,1),round((SOUTH+j*WIDTH)/1000,1),round(100*c[0]),round(100*c[1]),c[2]]
              for (i,j),c in sorted(blocks.items())]
    map_data=dict(step=12,cells=overview,species=[a for a,_ in SPECIES],
                  units=['BNG SW easting km','BNG SW northing km','June midday flight groups × 100',
                         'January midday flight groups × 100','species presence bit mask'])
    summary=dict(anchors=len(packed),cells=len(blocks),perSpecies=per_role,habitats=habitats,
                 cellsPerSpecies={SPECIES[r][0]:len(c) for r,c in approved.items()},
                 gbifCounts={a['common']:a['national'] for a in meta['species']},
                 calendar=calendar.tolist(),sha256=hashlib.sha256(binary).hexdigest(),size=len(binary))
    args.summary.write_text(json.dumps(summary,sort_keys=True,indent=2)+'\n')
    args.dashboard.write_text(json.dumps(map_data,separators=(',',':'))+'\n')
    temp=args.output.with_suffix('.partial.bin')
    temp.write_bytes(binary)
    temp.replace(args.output)
    print(json.dumps(summary,sort_keys=True,indent=2))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('resources',type=Path)
    parser.add_argument('observations',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('summary',type=Path)
    parser.add_argument('dashboard',type=Path)
    anchors(parser.parse_args())
