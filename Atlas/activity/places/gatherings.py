"""Fit surveyed temporary festival and games footprints and pack the event calendar."""

from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
from datetime import date
import json
import math
from pathlib import Path
import struct
import zlib

import numpy as np
import osmium
import shapely as sh
from shapely.affinity import rotate, translate

from bake import ORIGIN, block, blocks, frame, heightmap, installed
from extract import PROJECTION, geometry, identity, to_grid

HERE = Path(__file__).parent
KINDS = {"highland":1,"lakeland":2,"fete":3,"food":4,"morris":5}
HEADER = struct.Struct("<8sI")
RECORD = struct.Struct("<7fIHBB")
AREA_TAGS = (
    ("landuse","village_green"),("landuse","grass"),("landuse","recreation_ground"),("landuse","meadow"),
    ("leisure","park"),("leisure","pitch"),("leisure","stadium"),("leisure","track"),
    ("natural","water"),("natural","wood"),("landuse","forest"),("tourism","museum"),
    ("building","yes"),("building","pavilion"),("building","grandstand"),("building","roof"),
    ("building","church"),("building","residential"),("building","public"),("amenity","parking"),
    ("amenity","marketplace"),("place","square"),
)
LINE_TAGS = (
    ("barrier","wall"),("barrier","fence"),("highway","footway"),("highway","path"),("amenity","pub"),
    ("highway","pedestrian"),("highway","residential"),("highway","unclassified"),("highway","service"),
    ("highway","primary"),("highway","secondary"),("highway","tertiary"),("highway","trunk"),
)
ANCHORS = {
    "Braemar":(314680,791187),"Ballater":(337124,796175),"Aboyne":(352650,798380),
    "Pitlochry":(294177,757692),"Luss":(235929,692682),
    "Grasmere":(334059,507331),"Chiddingfold":(496126,135489),"Tilford":(487273,143394),
    "Amport":(430808,139861),"St Fagans":(311356,177321),"Bampton":(431651.35,203177.50),
}


def survey(args):
    vector, region, towns = args
    targets={name:PROJECTION.transform(*ANCHORS[name],direction="INVERSE") for name in towns}
    features={name:[] for name in towns}
    file=vector/(region+".osm.pbf")
    proc=osmium.FileProcessor(file,thread_pool=osmium.io.ThreadPool(1))
    proc.with_locations("flex_mem").with_areas(osmium.filter.TagFilter(*AREA_TAGS))
    proc.with_filter(osmium.filter.TagFilter(*(AREA_TAGS+LINE_TAGS)))
    for item in proc:
        try:
            if item.is_relation():
                continue
            pos=(next(iter(item.outer_rings()))[0].location if item.is_area() else
                 item.nodes[0].location if item.is_way() else item.location)
            near=[name for name,(x,y) in targets.items()
                  if pos.valid() and abs(pos.lon-x)<.032 and abs(pos.lat-y)<.019]
            if not near:
                continue
            g=geometry(item)
            if g is None or g.is_empty:
                continue
            g=to_grid(g)
            tags={tag.k:tag.v for tag in item.tags}
            for name in near:
                features[name].append((identity(item),tags,g))
        except (RuntimeError, ValueError, IndexError, StopIteration, osmium.InvalidLocationError, sh.errors.GEOSException):
            continue
    return features


def checked_ground(rows, site):
    named=[g for uid,_,g in rows if uid==site["osm_id"] and g.area>0.]
    if site["kind"]=="morris":
        points=[g for uid,_,g in rows if uid==site["osm_id"] and g.geom_type=="Point"]
        if not points:
            raise ValueError(f"{site['name']}: missing location")
        g=points[0].buffer(site["focus"][2]).difference(points[0].buffer(2.1))
    else:
        if not named:
            raise ValueError(f"{site['name']}: mapped venue polygon missing")
        g=max(named,key=lambda x:x.area)
        if "focus" in site:
            x,y,r=site["focus"]
            g=g.intersection(sh.Point(x,y).buffer(r))
    zone=g.buffer(22.,quad_segs=2)
    objects=[]
    for uid,t,h in rows:
        if uid==site["osm_id"] or not h.intersects(zone):
            continue
        if h.area>0.0 and (t.get("building") not in (None,"no") or
            t.get("natural") in ("water","wood") or t.get("landuse")=="forest" or
            (site["kind"]=="morris" and t.get("amenity")=="parking")):
            objects.append(h.buffer(1.65 if "building" in t else 2.,quad_segs=2))
        elif h.geom_type=="LineString":
            if t.get("highway") in {"residential","service","unclassified","tertiary","secondary","primary","trunk"}:
                half=3.6 if t["highway"] in {"primary","secondary","tertiary","trunk"} else 2.35
                objects.append(h.buffer(half,quad_segs=2))
            elif t.get("highway") in {"footway","pedestrian","path"} or "barrier" in t:
                objects.append(h.buffer(.75,quad_segs=2))
    return g.buffer(-1.40,quad_segs=2).difference(sh.union_all(objects)) if objects else g.buffer(-1.40)


def fit(g, site, height):
    kind=site["kind"]
    lo_w,lo_l={"highland":(32,41),"lakeland":(34,45),"fete":(24,34),"food":(11,17),"morris":(8.3,12.)}[kind]
    hi_w,hi_l=site["limit"]
    established=[]
    for piece in sh.get_parts(g):
        if piece.area<lo_w*lo_l or piece.geom_type!="Polygon":
            continue
        mrr=piece.minimum_rotated_rectangle
        a,b=mrr.exterior.coords[:2]
        initial=math.degrees(math.atan2(b[1]-a[1],b[0]-a[0]))
        angles=sorted({round(initial%180.,5),round((initial+90.)%180.,5),*range(0,180,12)})
        for angle in angles:
            local=rotate(piece, -angle, origin=(0,0))
            sh.prepare(local)
            mx,my,Mx,My=local.bounds
            seed=sh.maximum_inscribed_circle(local,tolerance=.75).coords[0]
            dx=max(2.4,min(8.,(Mx-mx)/12.))
            dy=max(2.4,min(8.,(My-my)/12.))
            centres=[seed]+[(x,y) for x in np.arange(mx+lo_w*.5,Mx-lo_w*.5+.5,dx)
                             for y in np.arange(my+lo_l*.5,My-lo_l*.5+.5,dy)
                             if local.covers(sh.Point(x,y))]
            trial=sh.box(-lo_w*.5,-lo_l*.5,lo_w*.5,lo_l*.5)
            for x,y in centres:
                if not local.covers(translate(trial,x,y)):
                    continue
                length=max(lo_l,min(hi_l,2.*min(y-my,My-y)))
                width=max(lo_w,min(hi_w,2.*min(x-mx,Mx-x)))
                ws=sorted({round(width,1),lo_w,*np.arange(lo_w,width,dx*.80)},reverse=True)
                for w in ws:
                    if w<lo_w or w*length>piece.area*1.09:
                        continue
                    bot,top=lo_l,length
                    if not local.covers(sh.box(x-w*.5,y-bot*.5,x+w*.5,y+bot*.5)):
                        continue
                    for _ in range(7):
                        t=(bot+top)*.5
                        if local.covers(sh.box(x-w*.5,y-t*.5,x+w*.5,y+t*.5)):
                            bot=t
                        else:
                            top=t
                    if bot<w*.50 or bot<w*.61 and kind!="food":
                        continue
                    p=rotate(sh.Point(x,y),angle,origin=(0,0))
                    bearing=math.remainder(-math.radians(angle),math.tau)
                    da=math.hypot(p.x-ANCHORS[site["town"]][0],p.y-ANCHORS[site["town"]][1])
                    score=w*bot*(1.-min(.17,da*.001))
                    established.append((score,p.x,p.y,bearing,w,bot))
    if not established:
        raise ValueError(f"{site['name']}: no suitable temporary footprint")
    for _,x,y,angle,w,d in sorted(established,reverse=True)[:650]:
        alt=np.array([[height(*frame((x,y),w*i*.22,d*j*.22,angle))
                       for i in range(-2,3)] for j in range(-2,3)])
        slope=max(float(np.max(np.abs(np.diff(alt,axis=0))))/(d*.22),
                  float(np.max(np.abs(np.diff(alt,axis=1))))/(w*.22))
        if slope < (.12 if kind in {"highland","lakeland"} else .171):
            return x,y,angle,w,d,float(alt[2,2]),slope
    raise ValueError(f"{site['name']}: fitted field is steep or uneven")


def emit(results, dest):
    dest.mkdir(parents=True,exist_ok=True)
    detail=[]
    output=bytearray()
    inventory=defaultdict(Counter)
    checked=sorted(results,key=lambda q:(q[0]["date"],q[0]["name"]))
    for site,x,y,heading,w,d,z,slope in checked:
        ordinal=date.fromisoformat(site["date"]).timetuple().tm_yday
        seed=zlib.crc32(site["name"].encode())
        days=site.get("days",1)
        start,finish=site["utc"]
        flags=(days-1) | (2 if site["tug"] else 0)
        output.extend(RECORD.pack(x-ORIGIN[0],y-ORIGIN[1],heading,w,d,start,finish,seed,ordinal,KINDS[site["kind"]],flags))
        e,n=block(x,y)
        inventory[e,n][site["kind"]]+=1
        lon,lat=PROJECTION.transform(x,y,direction="INVERSE")
        detail.append({**site,"x":round(x-ORIGIN[0],3),"y":round(y-ORIGIN[1],3),"height":round(z,3),
                       "width":round(w,2),"length":round(d,2),"heading_rad":round(heading,6),"day":ordinal,
                       "lat":round(lat,6),"lon":round(lon,6),"max_slope":round(slope,3),
                       "baked_seed":seed,"block":[e,n]})
    path=dest/"PlacesEvents.bin"
    temp=path.with_suffix(".part")
    temp.write_bytes(HEADER.pack(b"OSEVENT1",len(checked))+output)
    temp.replace(path)
    stats={"count":len(checked),"categories":dict(Counter(s["kind"] for s in detail)),
           "blocks":[{"e":e,"n":n,**dict(c)} for (e,n),c in sorted(inventory.items())],"venues":detail}
    (dest/"events.json").write_text(json.dumps(stats,indent=2,ensure_ascii=False)+"\n")
    print(json.dumps({"count":stats["count"],"categories":stats["categories"],"bytes":path.stat().st_size}),flush=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vector",type=Path,required=True)
    p.add_argument("--resources",type=Path,required=True)
    p.add_argument("--output",type=Path,required=True)
    a=p.parse_args()
    registry=json.loads((HERE/"gatherings.json").read_text())
    regions=defaultdict(list)
    for r in registry:
        regions[r["region"]].append(r["town"])
    with ProcessPoolExecutor(max_workers=2) as pool:
        parts=pool.map(survey,[(a.vector,r,sorted(set(t))) for r,t in sorted(regions.items())])
        features={k:v for part in parts for k,v in part.items()}
    heights=heightmap(a.resources)
    coverage=blocks(a.resources)
    checked=[]
    for row in registry:
        g=checked_ground(features[row["town"]],row)
        x,y,heading,w,d,z,slope=fit(g,row,heights)
        if not installed(x,y,coverage):
            raise ValueError(f"{row['name']}: venue is outside usable terrain")
        checked.append((row,x,y,heading,w,d,z,slope))
        print(row["name"],round(w,1),round(d,1),round(slope,3),flush=True)
    emit(checked,a.output)


if __name__=="__main__":
    main()
