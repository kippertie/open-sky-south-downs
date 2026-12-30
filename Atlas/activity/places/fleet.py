"""Compile working fleet roles for the mapped yards in an existing Places.bin bake."""

from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import gzip
import json
import math
from pathlib import Path
import re
import struct

from shapely import LineString, Point

from bake import HEADER, ORIGIN, PATH, SITE, block

SIGNATURE = b"OSFLEET2"
ROLE = struct.Struct("<I10BH")
MOVING_PAD = {6,9,10,11,12,13,21,22,23}
MODELS = (
    "mini-excavator","crawler-excavator","long-reach","loading-shovel","wheeled-excavator",
    "tracked-dozer","wheel-loader","articulated-dumper","rigid-haul-truck","motor-grader",
    "single-drum","tandem-roller","compact-forklift","rough-forklift","telehandler",
    "mobile-crane","crawler-crane","crawler-drill","mobile-crusher","radial-conveyor",
    "scrap-handler","yard-tractor","skid-steer","tracked-carrier","backhoe",
)
STOCK = ("mixed", "limestone", "granite", "slate", "sand", "salt", "potash", "scrap", "timber", "pallets")
NONE = 255
RADIUS = (3.23,6.31,9.13,9.84,5.58,4.02,5.46,5.72,6.37,4.90,2.85,2.56,2.39,
          2.88,4.02,7.59,9.63,3.42,6.72,8.83,6.63,2.94,2.79,2.23,5.29)


def records(path):
    data = path.read_bytes()
    magic, count, route_count = HEADER.unpack_from(data)
    offset = HEADER.size + SITE.size * count
    if magic != b"OSPLACE1" or len(data) != offset + PATH.size * route_count:
        raise ValueError(f"Invalid base activity file {path}")
    for i in range(count):
        row = SITE.unpack_from(data, HEADER.size + i * SITE.size)
        if not 1 <= row[-2] <= 4:
            continue
        route = [PATH.unpack_from(data, offset + (row[10] + j) * PATH.size)
                 for j in range(row[11])]
        yield row, route


def notes(folder, ids):
    found = {}
    for path in sorted(folder.glob("*.json.gz")):
        with gzip.open(path, "rt") as source:
            for uid, version, kind, tags, _ in json.load(source)["features"]:
                if uid in ids and kind in {"work", "industrial", "quarry", "mine", "building", "plant"}:
                    if uid not in found or found[uid][0] < version:
                        found[uid] = version, tags
    return {uid: tags for uid, (_, tags) in found.items()}


def material(source, tags):
    name = source["name"].casefold()
    operator = source.get("operator", "").casefold()
    resource = ";".join(tags.get(t, "").casefold() for t in ("industrial","resource","produce","product"))
    cue = f"{resource};{name}"
    if source["osm_id"] == "w29230185":
        return 6
    if source["osm_id"] == "w41121948":
        return 5
    if source["osm_id"] == "w125548836" or "glensanda" in name:
        return 2
    for i, criteria in (
        (8,r"timber|sawmill|forestry"),(7,r"scrap|skip hire|metal recycling|auto recycler"),
        (2,r"granite|granit|diabas|diorite|basalt|gritstone|whinstone|dolerite|gabbro|igneous|hard rock"),
        (3,r"slate|shale"),(1,r"limestone|chalk|dolomite|cement works"),
        (4,r"\bsand\b|gravel|alluvium"),(5,r"halite|rock salt|salt mine"),
        (6,r"potash|polyhalite"),(9,r"pallet|warehouse|distribution|freight|haulage|logistics"),
    ):
        if re.search(criteria,cue):
            return i
    if "hope cement" in name or "hope cement" in operator or "bretton" in name:
        return 1
    return 9 if source["category"] == "depot" else 0


def route_segment(route, obstacles):
    """The longest already-surveyed private segment clear of both work pads."""
    if len(route)<2:
        return None
    pads=[(Point(x,y),r) for x,y,r in obstacles]
    runs=[]
    start=0
    for i,(a,b) in enumerate(zip(route,route[1:])):
        segment=LineString([a[:2],b[:2]])
        if any(segment.distance(p)<r for p,r in pads):
            if i>start:
                runs.append((start,i))
            start=i+1
    if len(route)-1>start:
        runs.append((start,len(route)-1))
    if not runs:
        return None
    start,end=max(runs,key=lambda x:route[x[1]][2]-route[x[0]][2])
    if route[end][2]-route[start][2]<20.:
        return None
    return start,end


def choose(row, route, data, tags):
    x,y,_,pad,scale,dx,dy,_,_,seed,_,_,kind,flags = row
    stock = material(data,tags)
    named = data["name"].casefold()
    industrial = tags.get("industrial","")
    surface = tags.get("surface","")
    open_area = data.get("open_area",0)
    large = open_area >= 200000 and pad >= 9.
    broad = open_area >= 49500 and pad >= 9.
    high = open_area >= 9800
    k = (seed ^ (seed >> 11)) % 97
    firsts, seconds = (), ()
    if kind == 1:
        firsts = (3,1,3,1,5,6) if large and stock not in (3,4) else                  (1,2,6,1,4,5) if broad and stock in (2,3,4) else                  (1,6,1,5,1,4) if broad else (1,0,1,6,4,24,5,22)
        seconds = (18,19,17,18,5,9,6,17,15,16) if broad else (18,0,5,9,10,6,23,17)
    elif kind == 2:
        firsts,seconds = (6,), (19,18,6,9,17)
    elif kind == 3:
        if stock == 7:
            firsts,seconds = (20,20,20,6), (20,13,16,6,23)
        elif stock == 8:
            firsts,seconds = (14,6,13,14), (13,14,21)
        elif industrial in ("recycling","landfill") or "recycling" in named or "landfill" in named:
            firsts,seconds = (6,20,4,5), (5,18,14,16,6)
        elif industrial == "asphalt" or "asphalt" in named:
            firsts,seconds = (6,22,11), (11,10,21,13,9)
        elif industrial in ("steel", "cement","concrete") or re.search(r"cement|concrete|steel|precast",named):
            firsts,seconds = (6,14,13,6), (18,15,21,13,19)
        else:
            firsts,seconds = (6,6,22,24,13,4), (18,10,9,14,5,15)
    elif kind == 4:
        if stock == 8:
            firsts,seconds = (13,14,13,14,13), ()
        elif re.search(r"builders|building suppl|sawmill|timber",named):
            firsts,seconds = (13,14,13,24,12), ()
        elif open_area > 8500 and not surface in {"grass", "mud"}:
            firsts,seconds = (12,12,21,13,12,14), ()
        else:
            firsts,seconds = (12,12,13,12,22), ()
    first,second = firsts[k%len(firsts)],seconds[(k+k//5)%len(seconds)] if flags&1 and seconds else NONE
    if "glensanda" in named:
        first,second = 3,18 if flags&1 else NONE
    if "hope" in named and kind == 1 and large:
        first,second=3,17 if flags&1 else NONE
    if large and kind==1 and stock in (1,2,3) and second==17 and k%8==3:
        second=16
    if route and kind != 4:
        line = LineString([(a,b) for a,b,_ in route])
        proximity=line.distance(Point(x,y))
        second_proximity=line.distance(Point(x+dx,y+dy))
        curve=max((abs(math.remainder(
            math.atan2(c[0]-b[0],c[1]-b[1])-math.atan2(b[0]-a[0],b[1]-a[1]),math.tau))
            for a,b,c in zip(route,route[1:],route[2:])),default=0.)
        # Rigid rock trucks stage only at large open sites with long, gently turning haul roads.
        truck=8 if large and line.length>69. and curve<.38 and stock in (0,1,2,3) and k%3!=1 else             23 if (not high or line.length<32.) and k%3==0 else 7
        ts=(.92 if truck==8 else min(scale,.95) if truck==7 else .98)
        nominal_route_width=3.5
        radial_sweep=min(1., curve/(1.22 if truck==8 else 1.54))*RADIUS[truck]*.89
        tyre_radius=(2.48 if truck==8 else 1.77 if truck==7 else .85)
        ts=min(ts,(nominal_route_width-.12)/(tyre_radius+radial_sweep))
        # Tight separation can be met with a slightly smaller class rather than shrink a large class.
        if ts<.73:
            truck=23
            ts=.97
        transport_radius=RADIUS[truck]*ts
        r1=min(pad-.27,proximity-transport_radius-.24)
        r2=min(pad-.31,second_proximity-transport_radius-.31)
    else:
        truck,ts,r1,r2=NONE,1.,pad-.27,pad-.32
    walk = .67 if first in MOVING_PAD else .0
    if r1<2.4:
        r1=pad-.29
    if r1 < RADIUS[first]*.73+walk:
        if kind==1: first=0 if r1<4.75 else 1
        elif kind==2: first=6 if r1>4.32 else 22
        elif kind==3 and stock!=7: first=13 if r1<4.98 else 6
        elif kind==3: first=4 if r1<5.8 else first
        walk=.52 if first in (6,12,13,22) else .0
    first_scale=max(.57, min(1.0 if pad<9. else 1.04,scale if scale<1. else 1.04,(r1-walk)/RADIUS[first]))
    if second != NONE and r2 < RADIUS[second]*(.65 if second in (15,16) else .78):
        second=17 if kind==1 else 13 if kind!=2 else 6
    second_scale=max(.61,min(scale,1., r2/RADIUS[second])) if second!=NONE else 1.
    if second!=NONE and second_scale*RADIUS[second]>min(r2,pad-.31):
        second=NONE
    assert first_scale*RADIUS[first]+walk<pad+.05, (data,first_scale)
    a,b,c=round(first_scale*100),round(second_scale*100),round(ts*100)
    start=end=0
    if truck!=NONE:
        truck_radius=RADIUS[truck]*c*.01
        buffers=[(x,y,RADIUS[first]*a*.01+walk+truck_radius+.26)]
        if second!=NONE:
            buffers.append((x+dx,y+dy,RADIUS[second]*b*.01+(second in MOVING_PAD)*.67+truck_radius+.26))
        safe=route_segment(route,buffers)
        if safe is not None:
            start,end=safe
        else:
            truck=NONE
    return stock,first,second,truck,a,b,c,start,end


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--places",type=Path,required=True)
    parser.add_argument("--placements",type=Path,required=True)
    parser.add_argument("--tags",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    args=parser.parse_args()
    works={r["seed"]:r for r in json.loads(args.placements.read_text())
           if r["category"] in {"quarry","mine","stockyard","depot"}}
    tags=notes(args.tags,{x["osm_id"] for x in works.values()})
    print(f"Using {len(tags)} deduplicated work-site tag records",flush=True)
    output,details=[],[]
    counts=Counter()
    route_summary=Counter()
    blocks=defaultdict(Counter)
    args.output.mkdir(parents=True,exist_ok=True)
    for row,path in records(args.places):
        seed=row[9]
        r=works[seed]
        fields=choose(row,path,r,tags.get(r["osm_id"],{}))
        output.append((seed,*fields,0,0))
        stock,first,second,truck,a,b,c,start,end=fields
        if path:
            route_summary["surveyed"]+=1
            if truck==NONE:
                route_summary["no_clear_working_span"]+=1
            elif start or end+1<len(path):
                route_summary["trimmed_to_clearance"]+=1
            else:
                route_summary["retained_full_span"]+=1
        where=block(row[0]+ORIGIN[0],row[1]+ORIGIN[1])
        for m in (first,second,truck):
            if m!=NONE:
                counts[MODELS[m]]+=1
                blocks[where][MODELS[m]]+=1
        details.append({"osm_id":r["osm_id"],"name":r["name"],"category":r["category"],"seed":seed,
                        "x":round(row[0],3),"y":round(row[1],3),"heading_rad":row[2],"primary":MODELS[first],
                        "secondary":None if second==NONE else MODELS[second],
                        "route_fleet":None if truck==NONE else MODELS[truck],
                        "scales":[a*.01,b*.01,c*.01],"stock":STOCK[stock],
                        "secondary_offset":[round(row[5],3),round(row[6],3)],
                        "secondary_heading_rad":row[7] if second!=NONE else None,
                        "route_bounds":[start,end] if truck!=NONE else None,
                        "route_length_m":round(path[end][2]-path[start][2],2) if truck!=NONE else None,
                        "route_start":[round(path[start][0],3),round(path[start][1],3)] if truck!=NONE else None})
    output.sort()
    if len(output)!=len(works):
        raise ValueError("Working sites and placement manifest differ")
    if any(x[0]==y[0] for x,y in zip(output,output[1:])):
        raise ValueError("Duplicate working site seeds")
    binary=args.output/"PlacesFleet.bin"
    data=struct.pack("<8sI",SIGNATURE,len(output))+b"".join(ROLE.pack(*r) for r in output)
    part=binary.with_suffix(".part")
    part.write_bytes(data)
    part.replace(binary)
    details.sort(key=lambda x:(x["category"],x["name"],x["seed"]))
    (args.output/"fleet.json").write_text(json.dumps(details,ensure_ascii=False,separators=(",",":"))+"\n")
    stats={"binary_bytes":len(data), "sites":len(output),"counts":dict(sorted(counts.items())),"routes":dict(sorted(route_summary.items())),
           "blocks":[{"e":e,"n":n,**dict(sorted(blocks[e,n].items()))} for e,n in sorted(blocks)]}
    (args.output/"fleet-blocks.json").write_text(json.dumps(stats,indent=2)+"\n")
    print(json.dumps({k:v for k,v in stats.items() if k!="blocks"},indent=2),flush=True)


if __name__=="__main__":
    main()
