"""Bake lightweight, deterministic OSM-anchored activity records for Open Sky Atlas."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import json
import math
from pathlib import Path
import re
import struct
import zlib

import numpy as np
from scipy.spatial import cKDTree
import shapely as sh
from shapely.affinity import rotate, scale
from shapely.ops import substring

from extract import PROJECTION, read

SOURCE = Path(__file__).parent
ORIGIN = 502000, 108000
GRID_ORIGIN = 460000, 91800
KINDS = {"quarry": 1, "mine": 2, "stockyard": 3, "depot": 4,
         "soccer": 10, "cricket": 11, "rugby": 12, "bowls": 13, "tennis": 14,
         "vapour": 20, "process": 21}
KIND_NAMES = {v: k for k, v in KINDS.items()}
SPORT = {
    "soccer": (33, 53, 101, 131),
    "cricket": (39, 44, 168, 177),
    "rugby_union": (35, 68, 98, 153),
    "rugby_league": (35, 68, 98, 153),
    "bowls": (19, 22, 70, 76),
    "tennis": (8, 18, 48, 49),
}
SITE = struct.Struct("<9fIIHBB")
PATH = struct.Struct("<3f")
HEADER = struct.Struct("<8sII")
WORK_NAMES = {
    "work": re.compile(r"quarr|asphalt|aggregate|concrete|cement|sawmill|"
                       r"recycl|scrap|timber|block works|brick works|gravel|"
                       r"skip hire|stone works|crushing|ready.?mix", re.I),
    "depot": re.compile(r"depot|distribution|logistics|haulage|freight|sawmill|"
                        r"warehouse|builders merchants?|building supplies|pallet", re.I),
}
STOP_NAME = re.compile(
    r"\b(?:former|closed|old coal|old slate|old quarry|disused|restored|dormant|"
    r"opencast history|heritage|museum|abandoned|brownfield|reclaimed|wildlife|"
    r"nature reserve|proposed|restoration|flooded|defence|military|mod|naval|"
    r"rocket|school|cycling|climbing|country park|recreational)\b", re.I)
QUIET_QUARRIES = {
    # Modern sources for excluded redevelopment and decommissioned pits are in README.
    "westfield", "dorothea quarry", "parc slate quarry", "vivian quarry",
    "dinorwic quarry", "dinorwig quarry", "aberllefenni quarry", "aberllefenni slate quarry",
    "glyn rhonwy quarry", "glyn rhonwy", "south crofty mine", "hemmerdon quarry",
    "drakelands mine", "daw mill colliery",
}


@dataclass
class Record:
    uid: str
    kind: str
    name: str
    e: float
    n: float
    bearing: float
    width: float
    length: float
    aux_x: float = 0
    aux_y: float = 0
    aux_a: float = 0
    aux_b: float = 0
    flags: int = 0
    route: list = field(default_factory=list)
    details: dict = field(default_factory=dict)

    @property
    def key(self):
        return zlib.crc32(self.uid.encode())

    @property
    def block(self):
        return block(self.e, self.n)


def block(e, n):
    return tuple(o + math.floor((p-o)/12000)*12000 for p, o in zip((e, n), GRID_ORIGIN))


def blocks(resources):
    return {
        tuple(map(int, m.groups()))
        for path in (resources / "Atlas", resources / "XC")
        for f in path.glob("*.dtm")
        if (m := re.fullmatch(r"(\d+)[_](\d+)\.dtm", f.name))
    }


def installed(e, n, coverage):
    x, y = e - ORIGIN[0], n - ORIGIN[1]
    if not (-437975 <= x <= 209975 and -112175 <= y <= 907775):
        return False
    legacy = -42000 <= x <= 66000 and -16000 <= y <= 44400 and (x < -13200 or y < 24000)
    return legacy or block(e, n) in coverage


def components(geom, types):
    if geom.is_empty:
        return
    if geom.geom_type in types:
        yield geom
    elif hasattr(geom, "geoms"):
        for part in geom.geoms:
            yield from components(part, types)


class Index:
    def __init__(self, values):
        self.values = values
        self.tree = sh.STRtree([v.shape for v in values])

    def nearby(self, geom, metres=0):
        ids = (self.tree.query(geom, predicate="dwithin", distance=metres)
               if metres else self.tree.query(geom, predicate="intersects"))
        return [self.values[i] for i in ids]


def candidate_name(f):
    return f.tags.get("name", f.tags.get("operator", ""))


def heightmap(resources):
    terrain = np.memmap(resources / "Britain" / "Ground.bin", "<i2", "r", shape=(20000, 14000))
    cache = {}

    def at(e, n):
        tile = block(e, n)
        if tile not in cache:
            name = f"{tile[0]}_{tile[1]}.dtm"
            f = resources / "Atlas" / name
            if not f.exists():
                f = resources / "XC" / name
            cache[tile] = np.memmap(f, "<i2", "r", shape=(1201, 1201)) if f.is_file() else None
        a = cache[tile]
        if a is None:
            # OS Terrain 50 coarse relief at cell centres.
            a, x, y = terrain, (e-25)/50, (n-25)/50
        else:
            x, y = (e-tile[0])/10, (n-tile[1])/10
        x, y = max(0., min(a.shape[1]-1.001, x)), max(0., min(a.shape[0]-1.001, y))
        i, j = int(x), int(y)
        u, v = x-i, y-j
        return .1*((1-v)*((1-u)*int(a[j, i])+u*int(a[j, i+1]))+
                   v*((1-u)*int(a[j+1, i])+u*int(a[j+1, i+1])))

    return at


def axis_of(box):
    xy = np.array(box.exterior.coords)[:4]
    centre = xy.mean(axis=0)
    delta = np.roll(xy, -1, axis=0)-xy
    lengths = np.linalg.norm(delta, axis=1)
    i = int(lengths.argmax())
    forward = delta[i]/lengths[i]
    if forward[1] < 0 or (abs(forward[1]) < 1.e-8 and forward[0] < 0):
        forward *= -1
    bearing = math.atan2(*forward)
    return centre, bearing, min(lengths), max(lengths)


def frame(p, x, y, theta):
    return p[0]+x*math.cos(theta)+y*math.sin(theta), p[1]-x*math.sin(theta)+y*math.cos(theta)


def sport_geometry(poly, category, height):
    if not poly.is_valid or poly.area < 130:
        return None
    c, theta, w, l = axis_of(poly.minimum_rotated_rectangle)
    w0, l0, w1, l1 = SPORT[category]
    if not (w0 <= w <= w1 and l0 <= l <= l1):
        return None
    if category == "soccer" and (l/w > 2.9 or l/w < 1.11):
        return None
    if category.startswith("rugby") and l/w < 1.25:
        return None
    if category == "bowls" and l/w > 1.6:
        return None
    if category == "tennis" and l/w < 1.30:
        return None

    # The model is inscribed, never stretched across a mapped pitch edge.
    # Cricket grounds can be round or polygonal. Fit a real oval clearance
    # instead of discarding the short corners of a playing field.
    fit = None
    for s in (.97, .94, .9, .85, .80, .74, .68):
        a, b = w*s*.5, l*s*.5
        if category == "cricket":
            origin = sh.Point(*c)
            trial = rotate(scale(origin.buffer(1, quad_segs=12), a, b), -theta, use_radians=True)
        else:
            trial = sh.Polygon([frame(c, x, y, theta) for x, y in ((-a,-b), (a,-b), (a,b), (-a,b))])
        if poly.covers(trial):
            fit = trial
            w, l = a*2, b*2
            break
    if fit is None or w < w0*.84 or l < l0*.84:
        return None
    intervals = ((-0.36,-0.36), (-.36,.36), (.36,-.36), (.36,.36), (0,0))
    zs = [height(*frame(c, x*w, y*l, theta)) for x, y in intervals]
    if max(zs)-min(zs) > max(2.5, min(w,l)*.105):
        return None
    return c, theta, w, l, fit


def spectator_space(c, theta, w, l, kind, poly, avoid):
    # Put observers in one or two little gaps along a boundary. Try the
    # two touchlines, then the ends. For cricket a spectator arc would
    # extend off irregular greens, so use the middle third of one side.
    sides = (
        (-1, w, l, theta, 0), (1, w, l, theta, 0),
        (-1, l, w, theta + math.pi/2, 1), (1, l, w, theta + math.pi/2, 1),
    )
    candidates = []
    for sign, across, along, facing, end in sides:
        if end and kind in {"soccer", "rugby"}:
            continue
        for offset in (3.3, 5.4, 2.2):
            lateral = sign*(across*.5+offset)
            for start in (-.21, .13, .0):
                long = start*along
                for extent in (min(14, along*.20), min(6.5, along*.12), 2.1):
                    score = extent - offset*.12 - end*.5 - abs(start)*.21
                    candidates.append((score, lateral, long, extent, facing))
    edge = poly.buffer(5.)
    sh.prepare(edge)
    sh.prepare(avoid)
    for score, lateral, long, extent, facing in sorted(candidates, reverse=True):
        a = frame(c, lateral, long-extent, facing)
        b = frame(c, lateral, long+extent, facing)
        side = sh.LineString([a,b]).buffer(.56)
        if edge.covers(side) and not avoid.intersects(side):
            return score, frame(c, lateral, long, facing), extent, math.remainder(facing, 2*math.pi)
    return None


def sports(features, context, coverage, height, skip):
    pitches = [v for v in features if v.kind == "pitch"]
    sport_areas = Index([v for v in features if v.kind in {"school", "sports"}])
    places = [v for v in features if v.kind == "place"]
    villages = cKDTree([f.shape.coords[0] for f in places if f.tags["place"] in {"village","hamlet"}])
    towns = cKDTree([f.shape.coords[0] for f in places if f.tags["place"] in {"town","city","suburb"}])
    obstructions = Index([v for v in context if v.kind in {"building","water","wood","service","footway"}])
    output = []
    for v in pitches:
        categories = [k for k in (v.tags.get("sport") or "").split(";") if k in SPORT]
        if not categories:
            continue
        poly = max(components(v.shape, {"Polygon"}), key=lambda p: p.area)
        p = poly.representative_point()
        if not installed(p.x, p.y, coverage):
            skip["pitch_outside"] += 1
            continue
        viable = [(k, q) for k in categories if (q := sport_geometry(poly, k, height))]
        if not viable:
            skip["pitch_shape"] += 1
            continue
        category, (c, theta, w, l, fit) = viable[0]
        kind = "rugby" if category.startswith("rugby") else category
        if not installed(*c, coverage):
            continue
        venues = sport_areas.nearby(poly, 16)
        school = any(v.kind == "school" and v.shape.intersects(poly) for v in venues) or v.tags.get("access") == "private"
        parent = next((v for v in venues if v.kind == "sports"), None)
        named = candidate_name(v)
        rural = villages.query(c)[0] < min(2200, .92*towns.query(c)[0])
        club = bool((named and named not in {"Pitch", "Tennis Court"}) or (parent and candidate_name(parent)))
        hard = v.tags.get("surface") in {"hard","concrete","asphalt","paved","artificial_turf","acrylic","clay"}
        flags = int(school) | (2*club) | (4*(v.tags.get("lit") == "yes")) | (8*rural) | (16*hard)
        nearby = obstructions.nearby(poly, 10)
        bad = [f.shape for f in nearby if f.kind in {"building","water"}]
        inside = fit.buffer(-1.5)
        if any(o.intersects(inside) and o.intersection(inside).area > min(35., .03*fit.area) for o in bad):
            skip["pitch_obstructed"] += 1
            continue
        if v.tags.get("access") in {"no", "customers"} or (parent and parent.kind == "sports" and
                 "stadium" in parent.tags.values() and parent.shape.area > 22000):
            skip["pitch_access_or_stadium"] += 1
            continue
        aim = None
        if not school and kind in {"cricket","soccer","rugby","bowls","tennis"}:
            ob = sh.union_all([f.shape.buffer(1.4 if f.kind in {"service","footway"} else .6)
                               for f in nearby if not f.shape.within(fit)])
            aim = spectator_space(c, theta, w, l, kind, poly, ob)
        name = named or (candidate_name(parent) if parent else "")
        r = Record(v.uid, kind, name, *c, theta, w, l, flags=flags,
                   details={"osm_area": round(poly.area), "surface": v.tags.get("surface",""),
                            "school": school, "club": club, "rural": bool(rural)})
        if aim:
            _, observer, r.aux_a, r.aux_b = aim
            r.aux_x, r.aux_y = observer[0]-r.e, observer[1]-r.n
        output.append(r)

    # Overlapping mappings often tag three adjacent courts as a collection,
    # plus each court separately. Prefer an individually marked pitch.
    output.sort(key=lambda r: (r.kind, r.width*r.length, not bool(r.name), r.uid))
    bins = defaultdict(list)
    unique = []
    for r in output:
        i, j = int(r.e//200), int(r.n//200)
        nearby = [v for y in range(j-1,j+2) for x in range(i-1,i+2) for v in bins[x,y]]
        if any(v.kind == r.kind and (math.hypot(v.e-r.e, v.n-r.n) <
               (.54*max(v.width,r.width) if r.kind in {"tennis","bowls"} else .46*max(v.width,r.width)))
               for v in nearby):
            skip["pitch_overlap"] += 1
            continue
        bins[i,j].append(r)
        unique.append(r)
    return unique


def work_kind(v):
    name = candidate_name(v)
    if STOP_NAME.search(name) or name.casefold().strip() in QUIET_QUARRIES:
        return ""
    if v.uid in {"w29230185", "w41121948"}:
        return "mine"
    if v.uid in {"w925100796", "w23007568"}:
        return "stockyard"
    if v.kind == "quarry":
        return "quarry" if name or v.tags.get("resource") else ""
    if v.kind not in {"work", "industrial"} or v.shape.area < 2100:
        return ""
    industrial = v.tags.get("industrial", "")
    if industrial in {"aggregates","asphalt","cement","clay","concrete","recycling","scrap_yard","steel","mining"}:
        return "stockyard"
    if industrial in {"depot","distribution","logistics","sawmill","timber","warehouse"}:
        return "depot"
    if WORK_NAMES["work"].search(name):
        return "stockyard"
    if WORK_NAMES["depot"].search(name):
        return "depot"
    return ""


def retained_context(folder, features):
    # County files intentionally keep generous geodesic gutters. Limit the
    # in-memory placement index to actual workspaces and spectator margins.
    masks = []
    for f in features:
        if f.kind == "pitch":
            if f.shape.area >= 130:
                masks.append(sh.box(*f.shape.bounds).buffer(11, quad_segs=1))
        elif work_kind(f) and 2000 <= f.shape.area <= 9_000_000:
            masks.append(sh.box(*f.shape.bounds).buffer(28, quad_segs=1))
    tree = sh.STRtree(masks)
    seen = {}
    import gzip
    from extract import Feature
    for path in sorted(folder.glob("*.json.gz")):
        with gzip.open(path, "rt") as f:
            rows = json.load(f)["features"]
        for i in range(0,len(rows),16000):
            batch = rows[i:i+16000]
            g = sh.from_wkb([item[4] for item in batch])
            ids = np.unique(tree.query(g, predicate="intersects")[0])
            for j in ids:
                uid, version, kind, tags, _ = batch[j]
                key = uid, kind
                if key not in seen or seen[key].version < version:
                    seen[key] = Feature(uid, version, kind, tags, g[j])
        print("Placement context", path.stem, len(seen), flush=True)
    return list(seen.values())


def safe_route(lines, workspace, height, deep):
    core = workspace.buffer(-3.5 if deep else -2.2)
    if core.is_empty:
        return []
    pieces = []
    for f in lines:
        if f.tags.get("service") in {"driveway","parking_aisle","emergency_access"}:
            continue
        if f.tags.get("surface") in {"grass","mud","sand","woodchips"}:
            continue
        pieces.extend(components(f.shape.intersection(core), {"LineString"}))
    if not pieces:
        return []
    merged = sh.line_merge(sh.union_all(pieces))
    options = sorted(components(merged, {"LineString"}), key=lambda a: a.length, reverse=True)
    for line in options[:12]:
        if line.length < (37 if deep else 22):
            continue
        safe = line.simplify(1.12)
        if not core.buffer(.38).covers(safe):
            safe = line
        if safe.length > 420:
            safe = substring(safe, (safe.length-420)*.5, (safe.length+420)*.5)
        pts = np.array(safe.coords)
        out = []
        for i in range(1, len(pts)):
            u, v = pts[i-1], pts[i]
            # Ease heading around bends while staying inside the corridor.
            if 1 < i < len(pts):
                out.append(tuple(u*.82+v*.18))
            out.append(tuple(u*.18+v*.82 if i<len(pts)-1 else v))
        if len(pts) >= 3:
            bend = sh.LineString([tuple(pts[0]), *out])
            if core.buffer(.35).covers(bend):
                safe = bend
        points = [safe.interpolate(i) for i in np.linspace(0,safe.length, int(safe.length/4.4)+2)]
        alt = [height(p.x,p.y) for p in points]
        if any(abs(alt[i+1]-alt[i]) > .28*max(1,points[i].distance(points[i+1])) + .19 for i in range(len(points)-1)):
            continue
        return [(p.x,p.y) for p in points]
    return []


def pads_from_lines(workspace, lines, height, radius, landuse, spacing):
    pad_areas = workspace.buffer(-radius)
    if pad_areas.is_empty:
        return []
    points = set()
    for line in lines:
        length = line.shape.length
        if line.kind == "footway" or length < 8:
            continue
        for along in np.arange(4, length-3, spacing):
            a = line.shape.interpolate(along)
            b = line.shape.interpolate(min(length, along+3))
            angle = math.atan2(b.x-a.x,b.y-a.y)
            for d in (radius+5., radius+10., radius+18.):
                for side in (-1,1):
                    p = frame((a.x,a.y),d*side,0,angle)
                    if pad_areas.covers(sh.Point(*p)):
                        points.add((p[0],p[1],math.remainder(angle+side*math.pi/2, 2*math.pi)))
    if not points and landuse:
        for part in sorted(components(pad_areas, {"Polygon"}), key=lambda p:p.area, reverse=True)[:8]:
            p = sh.maximum_inscribed_circle(part, tolerance=2).coords[0]
            points.add((*p, axis_of(part.minimum_rotated_rectangle)[1]))
    flat = []
    for x,y,heading in sorted(points):
        ends = [frame((x,y),a*radius,b*radius,heading) for a,b in
                ((0.,0.),(-.75,0),(.75,0),(0,-.75),(0,.75),(.5,.5),(-.5,-.5))]
        z = [height(*p) for p in ends]
        relief = max(z)-min(z)
        if relief > .20*radius+.50:
            continue
        flat.append((x,y,heading,relief))
    return flat


def work(features, context, coverage, height, skip):
    paths = Index([r for r in context if r.kind in {"service","track"}])
    structures = Index([r for r in context if r.kind in {"building","water","wood"}])
    sensitive = Index([r for r in features if r.kind in {"school","pitch","sports"}])
    result = []
    for f in features:
        kind = work_kind(f)
        if not kind or f.shape.area < 2200 or f.shape.area > 9_000_000:
            continue
        poly = max(components(f.shape, {"Polygon"}), key=lambda p:p.area)
        name, operator = candidate_name(f), f.tags.get("operator","")
        if kind == "quarry" and poly.area < (3600 if operator else 6200):
            skip["quarry_small"] += 1
            continue
        p = poly.representative_point()
        if not installed(p.x,p.y,coverage):
            skip["work_outside"] += 1
            continue
        paths_here = paths.nearby(poly)
        if kind == "quarry" and not operator and not f.tags.get("resource") and len(paths_here)<3:
            skip["quarry_weak_map_signal"] += 1
            continue
        if kind not in {"quarry","mine"} and not paths_here:
            skip["work_no_yard_access"] += 1
            continue
        risk_zones = [o.shape.buffer(4.5 if o.kind=="building" else 5.5)
                      for o in structures.nearby(poly,7)]
        risk_zones += [o.shape.buffer(6) for o in sensitive.nearby(poly,5)]
        workspace = poly.buffer(-2.1).difference(sh.union_all(risk_zones)) if risk_zones else poly.buffer(-2.1)
        if workspace.is_empty:
            skip["work_obstructed"] += 1
            continue
        large = kind == "quarry" and poly.area >= 15000
        radius = 9.7 if large else 7.3 if kind in {"quarry","mine","stockyard"} else 5.6
        lane = safe_route(paths_here, workspace, height, kind in {"quarry","mine","stockyard"})
        if not lane and kind=="quarry" and not operator and not f.tags.get("resource"):
            skip["quarry_no_yard_access"] += 1
            continue
        pads = pads_from_lines(workspace, paths_here, height, radius, bool(operator or f.tags.get("resource")), 15)
        if not pads:
            skip["work_no_flat_clearance"] += 1
            continue
        if len(lane)<2 or not all(installed(*p,coverage) for p in lane):
            lane = []
        if lane:
            # Choose the load-end pad near a lane end and hold another route
            # outside the turning and digging envelope.
            options = [(math.hypot(x-a,y-b)+2.8*flat, i, j)
                       for i,(x,y,_,flat) in enumerate(pads)
                       for j,(a,b) in enumerate((lane[0],lane[-1]))]
            _, pad, end = min(options)
            if end:
                lane.reverse()
            loading_pad = pads[pad]
        else:
            working_centre = workspace.representative_point()
            loading_pad = min(pads,key=lambda a: (a[3]*8+working_centre.distance(sh.Point(a[:2]))))
        x,y,theta,slope = loading_pad
        scale_factor = 1.08 if large else .88 if kind=="quarry" else .98
        moved = 0.
        if lane and (math.hypot(lane[0][0]-x,lane[0][1]-y)<10.5):
            # Reserve the excavator's sweep. Clip a fouling short access lane
            # at its nearest safe endpoint.
            while len(lane)>1 and math.hypot(lane[0][0]-x,lane[0][1]-y)<10.5:
                lane.pop(0)
            if len(lane)<2 or sh.LineString(lane).length<22:
                lane=[]
        if lane:
            moved=sh.LineString(lane).length
        flags=0
        centre = sh.Point(x,y)
        secondary = [p for p in pads if 23<math.hypot(p[0]-x,p[1]-y)<140 and
                     (not lane or sh.LineString(lane).distance(sh.Point(p[:2]))>10)]
        other = min(secondary,key=lambda a:(a[3]*11+centre.distance(sh.Point(a[:2])))) if secondary else None
        if kind in {"quarry","mine","stockyard"} and other and radius>=7:
            flags |= 1
        if f.uid in {"w125548836","w29230185","w41121948"}:
            flags |= 2 # documented shift operation
        if operator or f.uid in {"w29230185","w41121948"}:
            flags |= 4
        if f.uid in {"w925100796","w23007568","w125548836","w23310088","w351151666","w92548694"}:
            flags |= 8 # verified feature with noteworthy local detail
        if kind=="depot":
            lane = [] # Forklifts stay in their mapped bay and off internal HGV routes.
            moved = 0.
        r = Record(f.uid,kind,name,x,y,theta,radius,scale_factor,aux_b=moved,flags=flags,route=lane,
                   details={"operator":operator,"mapped_kind":f.kind,"open_area":round(workspace.area),
                            "polygon_area":round(poly.area),"cycle_length":round(moved,1)})
        if other and flags & 1:
            r.aux_x,r.aux_y,r.aux_a=other[0]-x,other[1]-y,other[2]
        result.append(r)

    # One work performance per small industrial estate or quarry face.
    priority = {"mine":0,"quarry":1,"stockyard":2,"depot":3}
    result.sort(key=lambda r:(not bool(r.flags & 8),priority[r.kind],not bool(r.flags & 4),-r.aux_b,r.uid))
    unique=[]
    bins=defaultdict(list)
    for r in result:
        i,j=int(r.e//220),int(r.n//220)
        exists = any(math.hypot(q.e-r.e,q.n-r.n)<(185. if r.kind=="depot" else 125.)
                     for v in range(j-1,j+2) for u in range(i-1,i+2) for q in bins[u,v])
        if exists:
            skip["work_overlap"] += 1
            continue
        bins[i,j].append(r)
        unique.append(r)
    return unique


def emitters(features, coverage, resources):
    cfg = json.loads((SOURCE / "emitters.json").read_text())
    known = {f.uid: f for f in features if f.kind in {"chimney","cooling_tower","work","plant"}}
    # If the installed Atlas already has a matching height and position,
    # use that top. Short estimated OSM markers get a proper enclosing shell.
    asset = resources / "XC" / "Structures.bin"
    n, = struct.unpack("<I", asset.open("rb").read(12)[8:12])
    dtype = np.dtype([("x","<f4"),("y","<f4"),("h","<f4"),("angle","<f4"),
                      ("rotor","<f4"),("kind","u1"),("flags","u1"),("seed","<u2")])
    raw = np.memmap(asset, dtype, "r", offset=16, shape=(n,))
    stacks = raw[raw["kind"]==63]
    stack_index = cKDTree(np.c_[stacks["x"]+ORIGIN[0],stacks["y"]+ORIGIN[1]])
    found=[]
    for site in cfg["sites"]:
        u = site["fixture"]
        if "east" in site:
            e,n = site["east"],site["north"]
        elif u in known:
            p = known[u].shape.centroid
            e,n = p.x,p.y
        else:
            raise ValueError(f"Verified outlet is absent from the survey: {site}")
        if not installed(e,n,coverage):
            raise ValueError(f"Verified outlet is outside the installed survey: {site}")
        if "plant" in site:
            plant = known[site["plant"]]
            if plant.shape.distance(sh.Point(e,n)) > 130:
                raise ValueError(f"Verified outlet moved outside its site: {site}")
        d,i=stack_index.query([e,n])
        h = site["height"]
        x,y = e-ORIGIN[0],n-ORIGIN[1]
        # The legacy L omits the national chimney table in this area.
        legacy = -42000 <= x <= 66000 and -16200 <= y <= 44400 and (x < -13200 or y < 24000)
        existing = bool(not legacy and d < 1.25 and abs(stacks["h"][i]-h) < 2.2)
        if existing:
            h = float(stacks["h"][i])
        dx,dy,duct_height = site.get("duct",[0,0,0])
        flags = int(existing) | (8 if duct_height else 0)
        found.append(Record(u,site["kind"],site["name"],e,n,0,site["radius"],h,
                     aux_x=dx,aux_y=dy,aux_a=site["strength"],aux_b=duct_height,flags=flags,
                     details={"operation":site["operation"],"dimensions":site["dimensions"],"existing":existing}))
    d=cfg["cooling_towers"]
    plant=known[d["plant"]]
    for i,(tower,e,n,present) in enumerate(d["centres"]):
        if not installed(e,n,coverage) or plant.shape.distance(sh.Point(e,n))>150:
            raise ValueError(f"Cooling tower isn't in its plant survey: {tower}")
        found.append(Record("drax-"+tower,"vapour",d["name"]+" "+tower,e,n,0,
                     d["radius"],d["height"],aux_a=(.83+.075*(i%3)) if present else 0.,
                     flags=2 if present else 6,
                     details={"operation":d["operation"],"dimensions":d["dimensions"],
                              "existing":False,"cooling_tower":True,"eligible_vapour":present}))
    return found


def produce(records, coverage, output, scratch, skip):
    records.sort(key=lambda r: (r.block,r.kind,r.uid))
    sites, points = bytearray(), bytearray()
    names = set()
    inventory = defaultdict(Counter)
    manifest = []
    for r in records:
        if r.key in names:
            raise ValueError(f"Repeated or colliding OSM ID {r.uid}")
        names.add(r.key)
        inventory[r.block][r.kind] += 1
        if r.route:
            inventory[r.block]["yard_routes"] += 1
        if r.flags & 4 and r.kind=="vapour":
            inventory[r.block]["unlit_cooling_towers"] += 1
        sites += SITE.pack(r.e-ORIGIN[0],r.n-ORIGIN[1],r.bearing,r.width,r.length,r.aux_x,r.aux_y,
                           r.aux_a,r.aux_b,r.key,len(points)//PATH.size,len(r.route),KINDS[r.kind],r.flags)
        distance=0.
        for i,(x,y) in enumerate(r.route):
            if i:
                distance+=math.hypot(x-r.route[i-1][0],y-r.route[i-1][1])
            points += PATH.pack(x-ORIGIN[0],y-ORIGIN[1],distance)
        lon,lat=PROJECTION.transform(r.e,r.n,direction="INVERSE")
        manifest.append(dict(osm_id=r.uid,name=r.name,category=r.kind,easting=round(r.e,2),
            northing=round(r.n,2),world_x=round(r.e-ORIGIN[0],2),world_y=round(r.n-ORIGIN[1],2),
            lat=round(lat,6),lon=round(lon,6),block=list(r.block),
            heading_deg=round(math.degrees(r.bearing),2),width=round(r.width,2),
            length=round(r.length,2),flags=r.flags,seed=r.key,**r.details))
    output.parent.mkdir(parents=True,exist_ok=True)
    part=output.with_suffix(".part")
    part.write_bytes(HEADER.pack(b"OSPLACE1",len(records),len(points)//PATH.size)+sites+points)
    part.replace(output)
    totals=Counter()
    for counts in inventory.values():
        totals.update(counts)
    occupied=len(inventory)
    meta={"scope":"Installed 12 km atlas blocks and the original regional L",
        "coverage_blocks":len(coverage),"occupied_blocks":len(inventory),"counts":dict(sorted(totals.items())),
        "block_counts":[{"e":e,"n":n,**dict(sorted(inventory[e,n].items()))} for e,n in sorted(coverage|inventory.keys())],
        "filters":dict(sorted(skip.items())),"bytes":output.stat().st_size}
    (scratch/"blocks.json").write_text(json.dumps(meta,indent=2)+"\n")
    (scratch/"placements.json").write_text(json.dumps(manifest,ensure_ascii=False,separators=(",",":"))+"\n")
    print(f"{len(coverage)} survey blocks, {occupied} with mapped activity; {output.stat().st_size} bytes", flush=True)
    print(dict(sorted(totals.items())), flush=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--scratch",type=Path,required=True)
    p.add_argument("--resources",type=Path,required=True)
    p.add_argument("--output",type=Path,required=True)
    p.add_argument("--fixtures-only",action="store_true")
    a=p.parse_args()
    coverage=blocks(a.resources)
    if len(coverage)<500:
        p.error("Use the installed countrywide terrain resources")
    source=read(a.scratch/"sites")
    proven=emitters(source,coverage,a.resources)
    skip=Counter()
    if a.fixtures_only:
        produce(proven,coverage,a.output,a.scratch,skip)
        return
    context=retained_context(a.scratch/"context",source)
    height=heightmap(a.resources)
    jobs=work(source,context,coverage,height,skip)
    print("Work sites",len(jobs),flush=True)
    games=sports(source,context,coverage,height,skip)
    print("Sports sites",len(games),flush=True)
    produce([*proven,*jobs,*games],coverage,a.output,a.scratch,skip)


if __name__=="__main__":
    main()
