"""Bake on-ground mineral patches and clearance-checked quarry set pieces."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from functools import lru_cache
import gzip
import json
import math
from pathlib import Path
import struct
import zlib

import numpy as np
from PIL import Image
from rasterio.features import rasterize
from rasterio.transform import Affine
from scipy.ndimage import distance_transform_edt
import shapely as sh

from bake import ORIGIN, block, components
from extract import read

CELL=5
PAGE=600
EDGE=PAGE//CELL
MASK_BYTES=EDGE*EDGE*4
FAMILY={
    "w23310088":32,   # Hope limestone
    "w125548836":64,  # Glensanda granite
    "w351151666":128, # Clee Hill dolerite
    "w92548694":128,  # Criggion dolerite and gabbro
    "w925100796":160, # Marchwood marine aggregate processing
}
LAYOUT={
    "rock_lip":0,
    "high_spoil":1,
    "graded_stock":2,
    "mobile_stacker":3,
    "drill":4,
    "maintenance":5,
    "debris":6,
}


class Survey:
    def __init__(self, resources):
        self.resources=resources
        self.elevation={}
        self.cover={}
        self.far=np.memmap(resources/"Britain"/"Ground.bin","<i2","r",shape=(20000,14000))

    def page(self, key, ext):
        table=self.elevation if ext=="dtm" else self.cover
        if key not in table:
            name=f"{key[0]}_{key[1]}.{ext}"
            p=self.resources/"Atlas"/name
            if not p.is_file():
                p=self.resources/"XC"/name
            table[key]=(
                np.memmap(p,"<i2","r",shape=(1201,1201)) if p.is_file() and ext=="dtm" else
                np.memmap(p,np.uint8,"r",shape=(240,240,4)) if p.is_file() else None
            )
        return table[key]

    def sample(self,x,y,ext):
        shape=np.broadcast_shapes(np.shape(x),np.shape(y))
        x=np.broadcast_to(x,shape)
        y=np.broadcast_to(y,shape)
        e=np.floor((x-460000)/12000).astype(np.int32)*12000+460000
        n=np.floor((y-91800)/12000).astype(np.int32)*12000+91800
        out=np.zeros(shape+(4,),np.float32) if ext=="air" else np.zeros(shape,np.float32)
        for ex in np.unique(e):
            for ny in np.unique(n):
                tile=(int(ex),int(ny))
                inside=(e==ex)&(n==ny)
                if not np.any(inside):
                    continue
                p=self.page(tile,ext)
                x0,y0=x[inside],y[inside]
                if ext=="air":
                    if p is None:
                        continue
                    i=np.clip(((x0-ex)/50).astype(np.int32),0,239)
                    j=np.clip(((y0-ny)/50).astype(np.int32),0,239)
                    out[inside]=p[j,i]
                    continue
                if p is None:
                    p=self.far
                    u,v=(x0-25.)/50.,(y0-25.)/50.
                else:
                    u,v=(x0-ex)/10.,(y0-ny)/10.
                u,v=np.clip(u,0,p.shape[1]-1.01),np.clip(v,0,p.shape[0]-1.01)
                i,j=u.astype(np.int32),v.astype(np.int32)
                a,b=u-i,v-j
                out[inside]=.1*((1-b)*((1-a)*p[j,i]+a*p[j,i+1])+b*((1-a)*p[j+1,i]+a*p[j+1,i+1]))
        return out

    def h(self,x,y):
        return self.sample(np.asarray(x),np.asarray(y),"dtm")

    @lru_cache(maxsize=32)
    def photograph(self,e,n):
        for name in ("Atlas","XC","Britain"):
            p=self.resources/name/f"{e}_{n}.jpg"
            if p.is_file():
                with Image.open(p) as f:
                    return np.array(f.convert("RGB"),copy=True)
        return None

    def colour(self,x,y):
        e=np.floor((x-460000)/12000).astype(np.int32)*12000+460000
        n=np.floor((y-91800)/12000).astype(np.int32)*12000+91800
        out=np.zeros(x.shape+(3,),np.float32)
        for ex in np.unique(e):
            for ny in np.unique(n):
                selected=(e==ex)&(n==ny)
                im=self.photograph(int(ex),int(ny))
                if im is not None and np.any(selected):
                    pitch=10 if im.shape[0]==1208 else 20
                    gutter=4 if pitch==10 else 2
                    i=np.clip(((x[selected]-ex)/pitch+gutter).astype(int),0,im.shape[1]-1)
                    j=np.clip(((ny+12000-y[selected])/pitch+gutter).astype(int),0,im.shape[0]-1)
                    out[selected]=im[j,i]/255.
        return np.moveaxis(out,2,0)


def ease(x):
    u=np.clip(x,0.,1.)
    return u*u*(3.-2.*u)


def provenance(f):
    if f.uid in FAMILY:
        return FAMILY[f.uid]
    text=" ".join(f.tags.get(k,"") for k in ("resource","material","name")).casefold()
    if any(a in text for a in ("limestone","chalk","marble","calcareous","dolomite")):
        return 32
    if any(a in text for a in ("granite","granodiorite","rhyolite")):
        return 64
    if any(a in text for a in ("slate","shale","llechi")):
        return 96
    if any(a in text for a in ("dolerite","gabbro","basalt","ironstone","whinstone")):
        return 128
    if any(a in text for a in ("sand","gravel","clay","aggregate","ballast")):
        return 160
    return 0


def clipped_context(paths,sites):
    regions=[sh.box(*f.shape.bounds).buffer(12,quad_segs=1) for f in sites]
    tree=sh.STRtree(regions)
    constraints={}
    for path in sorted(paths.glob("*.json.gz")):
        with gzip.open(path,"rt") as f:
            raw=json.load(f)["features"]
        for i in range(0,len(raw),16000):
            batch=raw[i:i+16000]
            g=sh.from_wkb([r[4] for r in batch])
            ids=np.unique(tree.query(g,predicate="intersects")[0])
            for j in ids:
                uid,ver,kind,tags,_=batch[j]
                if kind in {"building","water","wood","service","track"}:
                    old=constraints.get((uid,kind))
                    if old is None or old[0]<ver:
                        constraints[uid,kind]=(ver,kind,tags,g[j])
    return list(constraints.values())


def raster(geoms,shape,t,all_touched=False):
    if not geoms:
        return np.zeros(shape,np.uint8)
    return rasterize([(a,1) for a in geoms if not a.is_empty],out_shape=shape,
                      transform=t,fill=0,dtype=np.uint8,all_touched=all_touched)


def pad_candidate(mask,x,y,grad,lanes,e,n,need,min_d,max_d,seed):
    d=np.hypot(x-e,y-n)
    viable=(mask>=need)&(d>=min_d)&(d<max_d)&(grad<.151)&(lanes>need*.64)
    j,i=np.nonzero(viable)
    if not len(i):
        return None
    noise=seed.random(len(i))
    fit=np.abs(d[j,i]-(min_d*.57+max_d*.43))+.32*grad[j,i]*96.-noise*8.
    k=int(fit.argmin())
    jj,ii=j[k],i[k]
    return float(x[jj,ii]),float(y[jj,ii]),float(mask[jj,ii])


def dressing(kind,x,y,bearing,w,length,height,style,key):
    # The runtime pages by float positions. Quantise before ordering so a
    # point rounding onto the next 600 m boundary remains in its page.
    return (float(np.float32(x-ORIGIN[0])),float(np.float32(y-ORIGIN[1])),math.remainder(bearing,2*math.pi),
            w,length,height,kind,style,key)


def props_for(record, style, x,y,gx,gy,slope,valid,lanes,survey):
    local=[]; places=[]
    seed=record["seed"]; rng=np.random.default_rng(seed)
    base_e,base_n=record["easting"],record["northing"]
    core=np.hypot(x-base_e,y-base_n)
    setback=distance_transform_edt(valid)*CELL
    clear_lane=distance_transform_edt(~lanes)*CELL if np.any(lanes) else np.full(valid.shape,90.)
    # Pick real grade breaks near a work area. Outcrops grow out of the real
    # bench face and follow the fall line, rather than replacing its profile.
    rock=(slope>.30)&(slope<1.58)&(core<460)&(setback>=8)&(clear_lane>7)
    jj,ii=np.nonzero(rock)
    if len(jj):
        more=2+int(min(48,np.count_nonzero(rock)*.026))
        order=rng.permutation(len(jj))
        for k in order:
            j,i=jj[k],ii[k]
            e,n=float(x[j,i]),float(y[j,i])
            if any(math.hypot(e-u,n-v)<14.9 for u,v in places):
                continue
            heading=math.atan2(float(gx[j,i]),float(gy[j,i]))
            # Tangent marks the fracture band. A low toe of broken rock
            # softens into the original DTM surface on the downslope side.
            width=float(rng.uniform(5.6,10.7))
            length=float(rng.uniform(2.3,4.8))
            z=float(rng.uniform(.58,1.99)*np.clip(slope[j,i],.62,1.17))
            local.append(dressing(LAYOUT["rock_lip"],e,n,heading,width,length,z,style,int(rng.integers(1,2**32-1))))
            places.append((e,n))
            # Look below the actual cut for a mineral apron. Leave a
            # clear corridor along mapped haul tracks and wet benches.
            if rng.random()>.28:
                for offset in (7.5,12.5,5.5):
                    qx=e-math.sin(heading)*offset
                    qy=n-math.cos(heading)*offset
                    qj=int(round((qy-float(y[0,0]))/CELL))
                    qi=int(round((qx-float(x[0,0]))/CELL))
                    extent=width*.61+3.
                    if not (0<=qj<x.shape[0] and 0<=qi<x.shape[1]):
                        continue
                    if setback[qj,qi]>extent and clear_lane[qj,qi]>extent and slope[qj,qi]<.66:
                        local.append(dressing(LAYOUT["debris"],qx,qy,heading,width*1.37,
                                              length*1.24,.90,style,int(rng.integers(1,2**32-1))))
                        break
            if len(places)>=more:
                break
    # Layered mounds, screens and work vehicles belong on near-flat ground
    # inside the mapped operating boundary, away from hauling lanes.
    choices=[
        ("high_spoil",19.,55.,10.0, float(rng.uniform(6.9,10.9)), .44),
        ("graded_stock",22.,84.,8.5,float(rng.uniform(5.7,8.4)),.46),
        ("graded_stock",36.,113.,7.3,float(rng.uniform(4.4,7.2)),.53),
        ("graded_stock",55.,146.,6.4,float(rng.uniform(4.1,6.9)),.57),
        ("maintenance",15.,52.,6.8,float(rng.uniform(4.9,6.2)),1.0),
        ("mobile_stacker",38.,112.,13.,float(rng.uniform(9.8,14.5)),.33),
        ("drill",31.,109.,6.1,float(rng.uniform(4.3,6.5)),.86),
    ]
    broad=record["polygon_area"]>52000
    for j,(kind,near,far,want,size,shear) in enumerate(choices):
        if not broad and (j>=3 or j==2 and record["polygon_area"]<29000):
            continue
        if kind=="drill" and style==160:
            continue
        if kind=="drill" and record["seed"]%4==0:
            continue
        if kind=="mobile_stacker" and record["flags"]&1:
            # The mapped production pad already has a shorter mobile
            # screen. Put the longer conveyor further away.
            near=max(near,68.)
        pick=pad_candidate(setback,x,y,slope,clear_lane,base_e,base_n,want,near,far,rng)
        if pick is None:
            continue
        e,n,room=pick
        width=min(size,room*.81)
        length=width*float(rng.uniform(.72,1.12))
        top=width*shear
        theta=float(rng.uniform(-math.pi,math.pi))
        if kind in {"mobile_stacker","maintenance","drill"}:
            # Reject a level pad that fronts a steep mineral face at
            # either pedestal or outrigger. The raster safe space can
            # miss a narrow bench edge between cells.
            bx=width*.54*np.sin(theta);by=width*.54*np.cos(theta)
            heights=survey.h(np.array([e-bx,e,e+bx]),np.array([n-by,n,n+by]))
            if np.ptp(heights)>.21*width:
                continue
        local.append(dressing(LAYOUT[kind],e,n,theta,width,length,top,style,int(rng.integers(1,2**32-1))))
        exclusion=np.hypot(x-e,y-n)<max(10.,width+6.)
        setback[exclusion]=0
    return local


def quarry_tile(f,record,survey,context,tree,tiles,prop):
    polygon=max(components(f.shape,{"Polygon"}),key=lambda p:p.area)
    family=provenance(f)
    i0,j0=np.floor((np.asarray(polygon.bounds[:2])-np.asarray(ORIGIN))/PAGE).astype(int)
    i1,j1=np.floor((np.asarray(polygon.bounds[2:])-np.asarray(ORIGIN))/PAGE).astype(int)
    if (i1-i0+1)*(j1-j0+1)>168:
        return 0
    i0,j0,i1,j1=map(int,(i0,j0,i1,j1))
    e0,n0=ORIGIN[0]+i0*PAGE,ORIGIN[1]+j0*PAGE
    width,height=(i1-i0+1)*EDGE,(j1-j0+1)*EDGE
    transform=Affine(CELL,0,e0,0,CELL,n0)
    qq=polygon.buffer(8)
    ids=tree.query(qq,predicate="intersects")
    solids=[]; haul=[]
    for k in ids:
        _,kind,tags,g=context[k]
        if kind in {"building","water","wood"}:
            solids.append(g.buffer(2.5 if kind=="building" else 1.8))
        elif kind in {"service","track"} and tags.get("service") not in {"parking_aisle","emergency_access"}:
            if g.length<14 or tags.get("surface") in {"grass","mud"}:
                continue
            haul.append(g.buffer(3.65 if kind=="service" else 3.05,quad_segs=2))
    shape=(height,width)
    boundary=raster([polygon],shape,transform).astype(bool)
    protect=raster(solids,shape,transform,True).astype(bool)
    lanes=raster(haul,shape,transform).astype(bool)&boundary&~protect
    xx=e0+(np.arange(width)+.5)*CELL
    yy=n0+(np.arange(height)+.5)*CELL
    x,y=np.meshgrid(xx,yy)
    z=survey.h(x,y)
    gy,gx=np.gradient(z,CELL)
    slope=np.hypot(gx,gy)
    air=survey.sample(x,y,"air")/255.
    dry=air[:,:,2]
    woodland=ease((air[:,:,0]-.12)*2.3)
    water=ease((air[:,:,1]-.04)*4.6)
    safe=boundary&~protect&(air[:,:,0]<.68)&(air[:,:,1]<.30)
    exposed=ease((slope-.18)/.77)
    nearby=ease((126.-np.hypot(x-record["easting"],y-record["northing"]))/76.)
    floor=ease((distance_transform_edt(safe)-.20)/3.8)
    # AirSurface's full "live" default describes flux, rather than a
    # mapped crop. It is also present across the exposed benches at Hope
    # and Glensanda. Use actual brown/pale aerial material and the mapped
    # operating envelope to find bare rock. Grass still participates
    # through its green excess, spectral separation and brightness.
    red,green,blue=survey.colour(x,y)
    luminance=(.26*red+.58*green+.16*blue)
    grass=ease((green-red+.0015)/.072)*ease((green-blue-.021)/.11)*ease((.89-luminance)/.31)
    dark_plant=ease((green-red-.012)/.048)*ease((.54-luminance)/.27)
    grass=np.maximum(grass,dark_plant)
    pale=ease((luminance-.40)/.26)*(1.-.85*grass)
    neutral=ease((red-green+.028)/.08)*ease((luminance-.16)/.34)
    bare=np.maximum(pale,.87*neutral)
    signal=np.maximum.reduce((bare,nearby*.97,ease((dry-.08)*1.35)*.91,exposed*.94))
    vegetation=grass*(.94-.36*nearby)
    cover=floor*(.57+.39*signal+.15*exposed)*(1.-vegetation)*(1.-woodland)*(1.-water)
    cover=np.maximum(cover,lanes*floor*.94)
    cover=np.clip(cover*safe,0.,1.)
    worn=lanes*(.61+.39*ease((.16-slope)/.18))
    # A soft shoulder around the runway of internal heavy traffic.
    if np.any(lanes):
        shoulder=ease((2.3-distance_transform_edt(~lanes))/2.3)*.47
        worn=np.maximum(worn,shoulder)*safe
    mask=np.stack((np.round(255*cover),np.full(shape,family),
                   np.round(255*exposed*(1.-.65*worn)),
                   np.round(255*worn)),axis=2).astype(np.uint8)
    mask[mask[:,:,0]==0]=0
    for j in range(j0,j1+1):
        for i in range(i0,i1+1):
            blockmask=mask[(j-j0)*EDGE:(j-j0+1)*EDGE,(i-i0)*EDGE:(i-i0+1)*EDGE]
            if not blockmask[:,:,0].any():
                continue
            if (i,j) in tiles:
                prior=tiles[i,j]
                winner=blockmask[:,:,0]>prior[:,:,0]
                prior[winner]=blockmask[winner]
            else:
                tiles[i,j]=blockmask.copy()
    prop.extend(props_for(record,family,x,y,gx,gy,slope,safe,lanes,survey))
    return int((cover>.025).sum())


def encode(tiles,catalogue,out):
    def write(name,data):
        f=out/name
        p=f.with_suffix(".part")
        p.write_bytes(data)
        p.replace(f)
    mask=bytearray()
    directory=bytearray()
    for (x,y),tile in sorted(tiles.items(),key=lambda p:(p[0][1],p[0][0])):
        payload=zlib.compress(tile.tobytes(),6)
        directory+=struct.pack("<iiII",x,y,len(mask),len(payload))
        mask+=payload
    write("PlacesGround.bin",struct.pack("<8sIII",b"OSQMASK1",len(tiles),EDGE,len(mask))+directory+mask)
    details=bytearray()
    for q in sorted(catalogue,key=lambda p:(int(p[1]//600),int(p[0]//600),p[6],p[8])):
        details+=struct.pack("<6fBBHI",*q[:8],0,q[8])
    write("PlacesQuarry.bin",struct.pack("<8sI",b"OSQPROP1",len(catalogue))+details)
    return len(mask),len(directory)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--scratch",type=Path,required=True)
    p.add_argument("--resources",type=Path,required=True)
    p.add_argument("--output",type=Path,required=True)
    a=p.parse_args()
    f=read(a.scratch/"sites")
    manifest=json.loads((a.scratch/"placements.json").read_text())
    accepted={r["osm_id"]:r for r in manifest
              if r["category"]=="quarry" or r["osm_id"]=="w925100796"}
    sites=[r for r in f if r.uid in accepted and r.kind=="quarry"]
    survey=Survey(a.resources)
    print("Mine and quarry surroundings",len(sites),flush=True)
    context=clipped_context(a.scratch/"context",sites)
    print("Retained constraints",len(context),flush=True)
    tree=sh.STRtree([f[3] for f in context])
    tiles={}; props=[]; cells=0
    counts=defaultdict(Counter)
    for k,f in enumerate(sites):
        prior=len(props)
        r=accepted[f.uid]
        count=quarry_tile(f,r,survey,context,tree,tiles,props)
        counts[tuple(r["block"])]["mineral_texels"]+=count
        for q in props[prior:]:
            b=block(q[0]+ORIGIN[0],q[1]+ORIGIN[1])
            counts[b][next(k for k,l in LAYOUT.items() if l==q[6])]+=1
        cells+=count
        if (k+1)%70==0:
            print(k+1,"quarries",len(tiles),"pages",len(props),"props",flush=True)
    segment,entries=encode(tiles,props,a.output)
    result={"quarries":len(sites),"pages":len(tiles),"mapped_sqm":cells*CELL*CELL,
            "compressed_bytes":segment+entries+20,
            "counts":{name:sum(c.get(name,0) for c in counts.values()) for name in LAYOUT},
            "block_counts":[{"e":e,"n":n,**c} for (e,n),c in sorted(counts.items())]}
    (a.scratch/"quarries.json").write_text(json.dumps(result,indent=2)+"\n")
    print({k:v for k,v in result.items() if k!="block_counts"},flush=True)


if __name__=="__main__":
    main()
