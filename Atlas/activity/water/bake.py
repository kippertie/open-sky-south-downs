"""Build the water route bundle and 12 km survey coverage report."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from dataclasses import replace
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import time

import numpy as np
import shapely as sh
from scipy.ndimage import median_filter

from routes import (
    CLOSED, COASTER, CRUISER, FERRY, MARINE, NARROWBOAT, ORIGIN,
    REVERSE, VESS_NAMES, LocalWet, Route, Sea, cached_structures, coast_loops,
    hash32, lake_loops, path_candidates, screened, select_features, unit, uninterrupted,
)
from survey import CHECK, ROOT


RESOURCES = ROOT / "sky/build/Open Sky Atlas.app/Contents/Resources"
DESTINATION = ROOT.parent / "assets" / "Activity" / "WaterRoutes.bin"
FORMAT = b"OSWATER1"
GRID_WEST, GRID_SOUTH, GRID_PITCH = -438000, -112200, 3000
GRID_COLS, GRID_ROWS = 216, 340
RECORD = struct.Struct("<IIIHH5f")
HIT = np.dtype([("z","<f4"), ("coarse","<f4"), ("pitch","<f4"), ("bits","<u4")])
MINIMUM = (240., 340., 225., 375., 920., 1550.)
SPACING = (1800., 2750., 700., 1600., 5800., 15000.)
MAX_LENGTH = (2200., 3650., 5500., 5500., 8500., 26500.)


def routes_on_lines(features, wet, sea):
    pools = list(path_candidates(features))
    pools.sort(key=lambda row: (int(row[-1].bounds[1]//6000.), row[-1].bounds[0], row[1]))
    for index, (path, label, evidence, kind, flags, traits, line) in enumerate(pools, 1):
        key,speed,length,beam = traits
        arc, xy, u, valid = screened(line, kind, length, beam, flags, wet, sea)
        for i, j in uninterrupted(valid):
            extent = arc[j-1] - arc[i]
            if extent >= MINIMUM[kind]:
                yield Route(label, f"{path}: {evidence}", kind, flags, key, speed, length, beam, .5, 0., xy[i:j], u[i:j])
        if index % 125 == 0:
            print(f"Checked {index:,}/{len(pools):,} mapped waterway lines", flush=True)


def stage_routes(opts, sources):
    features, counts = select_features(sources)
    print(f"Loaded {sum(counts.values()):,} OSM features", dict(counts), flush=True)
    wet = LocalWet(features, opts.vector, cached_structures(opts.vector.parent / "monuments" / "maritime"),
                   opts.resources)
    sea = Sea(opts.resources / "Britain" / "Cover.bin")
    candidate = list(routes_on_lines(features, wet, sea))
    candidate.extend(lake_loops(features, wet, sea))
    candidate.extend(coast_loops(wet, sea, features))
    for route in candidate:
        route.xy = np.ascontiguousarray(route.xy)
        route.u = np.ascontiguousarray(route.u)
    return candidate,counts


def save_plan(path, routes, inventory):
    arr = []
    header = []
    for i, route in enumerate(routes):
        d = route.__dict__.copy()
        d.pop("xy")
        d.pop("u")
        d.pop("z")
        header.append(d)
        arr.append(np.column_stack((route.xy,route.u)))
    with path.open("wb") as f:
        np.savez_compressed(f, header=json.dumps({"inventory":inventory, "routes":header}),
                            nodes=np.concatenate(arr), lengths=np.array([len(a) for a in arr]))


def read_plan(path):
    with np.load(path) as f:
        summary = json.loads(f["header"].item())
        ways = [Route(**row, xy=g[:,:2], u=g[:,2:]) for row,g in zip(
            summary["routes"],np.split(f["nodes"],np.cumsum(f["lengths"])[:-1]))]
        return ways, summary["inventory"]


def probe_count(route):
    return 2*len(route.xy)-1


def probes(route):
    # Check between stored nodes too. At canal speed and beam this catches
    # paved or bank pixels that fit between two adjacent route samples.
    xy=np.empty((probe_count(route),2),dtype=float)
    unit=np.empty_like(xy)
    xy[::2],unit[::2]=route.xy,route.u
    xy[1::2]=(route.xy[:-1]+route.xy[1:])*.5
    bisectors=route.u[:-1]+route.u[1:]
    unit[1::2]=bisectors/np.maximum(np.linalg.norm(bisectors,axis=1,keepdims=True),.001)
    a=unit*route.length*.42
    b=unit[:,::-1]*[-1,1]*route.beam*.44
    return np.stack([xy,xy-a,xy+a,xy-b,xy+b],axis=1)


def run_probe(candidates, opts):
    if not opts.probe.is_file():
        src = ROOT / "sky" / "src"
        subprocess.run(["clang++", "-std=c++17", "-O2", "-DSOUTH_DOWNS_PILOT", "-DOPEN_SKY_ATLAS_PREVIEW",
                        "-I"+str(src), str(ROOT / "atlas" / "monuments" / "samples.cpp"), str(src / "Land.cpp"),
                        "-lcompression", "-lz", "-o", str(opts.probe)], check=True)
    requests = opts.scratch / "terrain.xy"
    response = opts.scratch / "terrain.hits"
    with requests.open("wb") as stream:
        for route in candidates:
            probes(route).astype("<f8",copy=False).tofile(stream)
    subprocess.run([opts.probe,opts.resources,requests,response],check=True)
    data = np.memmap(response, HIT, mode="r").reshape(-1,5)
    lengths = [probe_count(r) for r in candidates]
    if len(data) != sum(lengths):
        raise ValueError("Mismatched terrain probe output")
    return np.split(data,np.cumsum(lengths)[:-1])


def render_profile(route, hits, sea):
    bits = hits["bits"]
    shore = bits & 255
    transport = (bits >> 8) & 255
    surface = (bits >> 29) & 3
    assigned = hits["pitch"] > 0
    # A wet mask must reach the full vessel. Narrow canals may round a
    # two-metre atlas texel onto the bank, so tolerate one quarter metre on
    # their sides only. The exact polygon sweep independently covers them.
    wet = (shore < 128) & (surface != 2) & ((bits >> 31) == 0) & (transport <= 25)
    if route.kind == NARROWBOAT:
        wet[:, 3:] |= (shore[:, 3:]<=129) & (surface[:, 3:]!=2) & (
            (bits[:, 3:]>>31)==0) & (transport[:, 3:]<=18)
    if route.flags & MARINE:
        # The open ocean has no close atlas page in some stretches. The
        # 20 m national survey is the backdrop in those reaches.
        national = sea.wet(probes(route).reshape(-1,2)).reshape(-1,5)
        wet |= ~assigned & national
    good = wet.all(axis=1)
    fine = np.where(assigned,hits["z"],0.)
    coarse = np.where(assigned,hits["coarse"],0.)
    med = np.median(fine,axis=1)
    vertical = .68*med+.32*np.median(coarse,axis=1)
    spread = np.maximum(fine.max(axis=1),coarse.max(axis=1))-np.minimum(fine.min(axis=1),coarse.min(axis=1))
    cap = (1.08 if route.kind == NARROWBOAT else .95 if route.kind == CRUISER else
           1.12 if route.kind >= COASTER else .62)
    good &= (spread <= cap) & np.isfinite(vertical) & (vertical > -3.5) & (vertical < 630.)
    # Long flat water should not produce vertical oscillation at 5 m seams.
    # Nearby changes are retained on flowing rivers, with a natural gradient.
    wet_elevation = np.maximum(fine[:,0],coarse[:,0])
    medians = median_filter(vertical,size=5,mode="wrap" if route.flags&CLOSED else "nearest")
    z = np.minimum(np.maximum(medians, wet_elevation - .10), wet_elevation+.28)
    if route.flags & CLOSED:
        z[-1] = z[0]
    step = np.linalg.norm(np.diff(route.xy,axis=0),axis=1)
    joined = good[:-2:2] & good[1::2] & good[2::2]
    joined &= (np.abs(z[:-2:2]-z[1::2]) <= .2 + .036*step)
    joined &= (np.abs(z[2::2]-z[1::2]) <= .2 + .036*step)
    return z[::2],joined


def distances(xy):
    return np.r_[0.,np.cumsum(np.linalg.norm(np.diff(xy,axis=0),axis=1))]


def normalise_traffic(candidates, profiles, sea):
    traces = []
    rejected = Counter()
    for route, hits in zip(candidates, profiles):
        z, good = render_profile(route,hits,sea)
        rejected[VESS_NAMES[route.kind]] += int((~good).sum())
        if route.flags & CLOSED:
            if good.all():
                traces.append(replace(route,z=z))
            continue
        arc = distances(route.xy)
        for lo,stop in uninterrupted(good):
            if arc[stop-1]-arc[lo] < MINIMUM[route.kind]:
                continue
            b = replace(route,xy=route.xy[lo:stop],u=route.u[lo:stop],z=z[lo:stop])
            traces.append(b)
    return traces,rejected


def choose_vessels(routes):
    """Sparse representative traffic, selected from separately cleared reaches."""
    sailing, inland, coast = [],[],[]
    for route in routes:
        if route.flags & CLOSED:
            sailing.append(route)
        elif route.flags & MARINE:
            coast.append(route)
        else:
            inland.append(route)
    chosen = []
    locations = defaultdict(list)
    def block(x,y,step):
        return int(x//step),int(y//step)
    def nearby_locations(x,y,spacing,key):
        a,b = block(x,y,2000.)
        pad = math.ceil(spacing/2000.)
        for i in range(a-pad,a+pad+1):
            for j in range(b-pad,b+pad+1):
                for e,n,band in locations[i,j]:
                    if band == key and (e-x)**2+(n-y)**2<spacing**2:
                        return True
        return False

    def choose(group, band):
        priority = lambda r: (-int(distances(r.xy)[-1] >= 1000.), -distances(r.xy)[-1],r.label,r.key)
        for source in sorted(group,key=priority):
            arc = distances(source.xy)
            spacing = SPACING[source.kind]
            length = arc[-1]
            count = max(1,math.ceil(length/MAX_LENGTH[source.kind]))
            if band == "coast":
                # Retain one ferry per underlying service geometry in most
                # coastal regions. Simultaneous crossings remain sparse.
                spacing = 5350. if source.kind==FERRY else 3750.
            split = np.searchsorted(arc,np.linspace(0.,length,count+1),side="left")
            for first,last in zip(split[:-1],split[1:]):
                run = arc[last]-arc[first]
                if run < MINIMUM[source.kind]:
                    continue
                x,y = source.xy[(first+last)//2]
                key = hash32(f"{source.key}:{x:.1f}:{y:.1f}")
                if nearby_locations(x,y,spacing,band):
                    continue
                locations[block(x,y,2000.)].append((x,y,band))
                # Time-seekable schedules are spaced along the reach. A
                # vessel remains off its surveyed reach during turnaround.
                phase = .13 + .65*unit(hash32(f"phase:{key}"))
                idle = min(1200., max(96.,.26*run/source.speed))
                flags = source.flags & ~REVERSE | (key & REVERSE)
                chosen.append(replace(source,key=key,phase=phase,idle=idle,flags=flags,
                                      xy=source.xy[first:last+1],u=source.u[first:last+1],z=source.z[first:last+1]))
    choose(inland,"inland")
    choose(coast,"coast")
    chosen.extend(sailing)
    return sorted(chosen,key=lambda v:(float(v.xy[0,1]),float(v.xy[0,0]),v.kind,v.key))


def pose(r, seconds):
    d = distances(r.xy)
    total = d[-1]
    phase = (r.phase*(total+r.idle*r.speed) + seconds*r.speed) % (total+r.idle*r.speed)
    if phase >= total:
        return None
    if r.flags & REVERSE:
        phase = total-phase
    j = min(len(d)-1,max(1,np.searchsorted(d,phase,side="right")))
    v = (phase-d[j-1])/(d[j]-d[j-1])
    u = r.u[j-1]*(1-v)+r.u[j]*v
    return np.array([*(r.xy[j-1]*(1-v)+r.xy[j]*v),r.z[j-1]*(1-v)+r.z[j]*v]), (
        math.degrees(math.atan2(u[0],u[1]))+(180. if r.flags&REVERSE else 0.)
    )%360.


def pack(path, routes):
    records, nodes, bins = bytearray(), [], defaultdict(list)
    first = 0
    for i,r in enumerate(routes):
        if len(r.xy)<3 or not np.isfinite(np.column_stack((r.xy,r.u,r.z))).all():
            raise ValueError(f"Invalid {r.label} line")
        arc = distances(r.xy)
        # Single precision world metres are the established draw format.
        xy = (r.xy-ORIGIN).astype("<f4")
        arc = distances(xy.astype(float)).astype("<f4")
        if np.any(np.diff(arc)<=0.) or not np.all(sh.contains_xy(sh.box(
            GRID_WEST,GRID_SOUTH,GRID_WEST+GRID_PITCH*GRID_COLS,GRID_SOUTH+GRID_ROWS*GRID_PITCH),*xy.T)):
            raise ValueError(f"Non-increasing or out-of-domain {r.label} line")
        body = np.column_stack((xy,r.z,arc,r.u)).astype("<f4",copy=False)
        nodes.append(body)
        records.extend(RECORD.pack(first,len(xy),r.key,r.kind,r.flags,r.speed,r.length,r.beam,r.phase,r.idle))
        first+=len(xy)
        cell = np.floor((xy-[GRID_WEST,GRID_SOUTH])/GRID_PITCH).astype(int)
        # A diagonal segment can cross an adjacent grid cell without a
        # node. Include the rectangle of each short segment's two ends.
        cells = set()
        for a,b in zip(cell[:-1],cell[1:]):
            for row in range(min(a[1],b[1]),max(a[1],b[1])+1):
                for col in range(min(a[0],b[0]),max(a[0],b[0])+1):
                    cells.add(row*GRID_COLS+col)
        for key in sorted(cells):
            bins[key].append(i)
    lengths = np.array([len(bins.get(i,())) for i in range(GRID_COLS*GRID_ROWS)],dtype="<u4")
    directory = np.r_[0,np.cumsum(lengths)].astype("<u4")
    links = np.fromiter((i for k in sorted(bins) for i in bins[k]),dtype="<u4",count=int(directory[-1]))
    tmp = path.with_suffix(".writing.bin")
    with tmp.open("wb") as f:
        f.write(struct.pack("<8sIII",FORMAT,len(routes),first,len(links)))
        directory.tofile(f)
        links.tofile(f)
        f.write(records)
        np.concatenate(nodes).tofile(f)
    tmp.replace(path)
    return {"bytes":path.stat().st_size,"nodes":first,"refs":len(links),"cells":len(bins),
            "sha256":hashlib.sha256(path.read_bytes()).hexdigest()}


def report(routes, coverage, counts, discarded, bundle, out):
    bits = defaultdict(Counter)
    traversed = defaultdict(Counter)
    samples = []
    kinds = Counter()
    for r in routes:
        k = VESS_NAMES[r.kind]
        kinds[k] += 1
        t0 = pose(r,0.)
        t1 = pose(r,12.)
        def tile(p):
            return (int(math.floor((p[0]-64000.)/12000.))*12000+64000,
                    int(math.floor((p[1]+4200.)/12000.))*12000-4200)
        for cell in {tile(p) for p in r.xy}:
            traversed[cell][k] += 1
        if t0:
            bits[tile(t0[0])][k] += 1
            if t1:
                p,h = t0
                q,j = t1
                if np.linalg.norm((q-p)[:2])>3.:
                    samples.append({"label":r.label,"kind":k,"id":r.key,"source":r.evidence,
                                    "closed":bool(r.flags&CLOSED),"s0":0.,"s1":12.,
                                    "p0":np.round(p- [*ORIGIN,0.],3).tolist(),"p1":np.round(q-[*ORIGIN,0.],3).tolist(),
                                    "heading0":round(h,2),"heading1":round(j,2),
                                    "length":round(r.length,2),"beam":round(r.beam,2),
                                    "path_metres":round(float(distances(r.xy)[-1]),1)})
    summary = dict(format=FORMAT.decode(),route_counts=dict(kinds),active_at_noon=sum(map(lambda x: sum(x.values()),bits.values())),
                   blocks=len(traversed),render_rejected_segments=discarded,inventory=counts,stages=coverage,bundle=bundle,
                   attribution={"osm":"Map features © OpenStreetMap contributors via Geofabrik, ODbL 1.0",
                                "os":"Contains OS data © Crown copyright and database right 2026. OGL v3.0."})
    (out/"coverage.json").write_text(json.dumps(summary,indent=2,sort_keys=True)+"\n")
    (out/"cameras.json").write_text(json.dumps(samples,indent=1)+"\n")
    with (out/"blocks.tsv").open("w") as f:
        print("easting\tnorthing\tkind\tactive_noon\treaches",file=f)
        for e,n in sorted(traversed,key=lambda l:(l[1],l[0])):
            for k,total in sorted(traversed[e,n].items()):
                print(e,n,k,bits[e,n][k],total,sep="\t",file=f)
    return summary


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vector",type=Path,default=ROOT/"cache"/"vector")
    p.add_argument("--resources",type=Path,default=RESOURCES)
    p.add_argument("--scratch",type=Path,default=CHECK)
    p.add_argument("--raw",type=Path,default=CHECK/"raw")
    p.add_argument("--probe",type=Path,default=CHECK/"terrain-samples")
    p.add_argument("--output",type=Path,default=DESTINATION)
    p.add_argument("--resume-geometry",action="store_true")
    opts = p.parse_args()
    opts.scratch.mkdir(parents=True,exist_ok=True)
    opts.output.parent.mkdir(parents=True,exist_ok=True)
    start = time.monotonic()
    plan = opts.scratch/"route-stage.npz"
    if opts.resume_geometry:
        candidates, counts = read_plan(plan)
    else:
        candidates, counts = stage_routes(opts,opts.raw)
        save_plan(plan,candidates,counts)
    print(f"Geometric screening retained {len(candidates):,} reaches in "
          f"{time.monotonic()-start:.1f}s",flush=True)
    hits = run_probe(candidates,opts)
    reaches,discarded = normalise_traffic(candidates,hits,Sea(opts.resources/"Britain"/"Cover.bin"))
    routes = choose_vessels(reaches)
    bundle = pack(opts.output,routes)
    summary = report(routes,{"geometry":len(candidates),"terrain":len(reaches)},counts,dict(discarded),bundle,opts.scratch)
    print(json.dumps(summary,ensure_ascii=False,indent=2),flush=True)
    print(f"Finished in {time.monotonic()-start:.1f}s",flush=True)


if __name__=="__main__":
    main()
