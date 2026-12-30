"""Plan conservative vessel paths using mapped centre lines and wet envelopes."""
from __future__ import annotations

from collections import Counter, defaultdict
from contextlib import closing
from dataclasses import dataclass
from functools import lru_cache
import hashlib
import json
import math
from pathlib import Path
import re
import sqlite3
import struct
import sys

import numpy as np
import shapely as sh

from survey import ROOT, DENIED

sys.path.insert(0, str(ROOT))
from atlas.monuments.maritime.water import Water as OSWater  # noqa: E402


ORIGIN = np.array([502000., 108000.])
LIMIT = sh.box(64030., -4170., 711970., 1015770.)
STEP = 3000
WATER_OPEN = {"yes", "designated", "permissive", "public"}
CANAL_UNSUITABLE = ("feeder", "drain", "abandoned", "disused", "overflow", "relief channel",
                    "old bed", "outfall", "leat", "former", "restoration", "intake")
# Named waterways with a navigable reach. Local width, obstructions and both
# mapped and rendered water support still govern the exact retained pieces.
RIVER_REACHES = {
    "thames": [(419000, 149000, 586000, 213000)],
    "great ouse": [(503000, 247000, 574000, 345000)],
    "little ouse": [(560000, 280000, 609000, 294000)],
    "wissey": [(561000, 296000, 578000, 308000)],
    "lark": [(557000, 264000, 577000, 280000)],
    "nene": [(475000, 256000, 559000, 331000)],
    "cam": [(544000, 256000, 563000, 272000)],
    "trent": [(452000, 322000, 493000, 434000)],
    "severn": [(378000, 204000, 399000, 294000)],
    "avon": [(386000, 226000, 429000, 266000), (350000, 169000, 378000, 184000),
             (410000, 91000, 421000, 103000)],
    "wey": [(496000, 141500, 508000, 167500)],
    "medway": [(559000, 144000, 591000, 184000)],
    "lea": [(535000, 180000, 541000, 214000)],
    "lee": [(535000, 180000, 541000, 214000)],
    "stort": [(537000, 204000, 554000, 225000)],
    "ouse": [(454000, 418000, 475000, 457000)],
    "ure": [(622000, 315000, 654000, 326500)],
    "bure": [(617500, 306000, 656000, 329000)],
    "ant": [(634500, 313500, 641000, 326000)],
    "thurne": [(639000, 311000, 647000, 322000)],
    "yare": [(614000, 304000, 652000, 313000)],
    "waveney": [(633500, 287000, 652000, 308000)],
    "chet": [(635000, 297000, 642000, 304000)],
    "wensum": [(623000, 308000, 633000, 312000)],
    "broads": [(618000, 286000, 657000, 334000)],
    "witham": [(498000, 342000, 538000, 375000)],
    "soar": [(452000, 305000, 463000, 331000)],
    "aire": [(432000, 418000, 459000, 431000)],
    "tawe": [(264000, 192000, 267000, 201000)],
    "hull": [(503000, 427000, 513000, 458000)],
    "hamble": [(447000, 105000, 454000, 114000)],
    "dart": [(277500, 50000, 290500, 62300)],
    "exe": [(290000, 77800, 305000, 91000)],
    "teign": [(284500, 72000, 295000, 75000)],
    "dartmouth": [(287000, 50000, 292000, 62000)],
    "tamar": [(242000, 54500, 248500, 69000)],
    "fal": [(179000, 31000, 190000, 43000)],
    "fowey": [(209000, 50500, 218000, 58900)],
    "deben": [(625000, 233000, 635000, 252000)],
    "orwell": [(615000, 231000, 628000, 246000)],
    "blackwater": [(584000, 204000, 615000, 220000)],
    "colne": [(599000, 207000, 616000, 229000)],
    "crouch": [(573000, 188000, 610000, 203000)],
    "tyne": [(415000, 559000, 438000, 571000)],
    "clyde": [(215000, 668000, 261000, 678000)],
}
# A reservoir needs direct access evidence as well. The list permits a
# representative leisure scene only where there is a known boating facility.
LAKE_NAMES = {
    "windermere", "coniston water", "ullswater", "derwent water", "derwentwater", "bala lake",
    "llyn tegid", "llangorse lake", "loch lomond", "loch tay", "loch earn",
    "loch ken", "loch morlich", "loch insh", "loch venachar", "loch ness", "loch lochy",
    "loch oich", "loch awe", "loch rannoch", "loch tummel", "loch shiel",
    "hickling broad", "barton broad", "oulton broad", "wroxham broad",
    "salhouse broad", "south walsham broad", "ranworth broad", "filby broad",
}
RESERVOIR_NAMES = {
    "rutland water", "grafham water", "carsington water", "draycote water", "kielder water",
    "bewl water", "queen mary reservoir", "farmoor reservoir", "farmoor reservoir 1",
    "farmoor reservoir 2", "queen mother reservoir", "pitsford reservoir", "blithfield reservoir",
    "scammonden reservoir", "llyn brenig", "llandegfedd reservoir", "llyn llandegfedd",
    "chew valley lake", "blagdon lake", "sutton bingham reservoir",
    "staunton harold reservoir", "chasewater", "alton water", "south staffordshire reservoir",
    "bough beech reservoir", "ardingly reservoir", "weir wood reservoir", "wimbleball lake",
    "roadford lake", "stithians reservoir", "stithians lake", "siblyback lake", "whiteadder reservoir",
    "mugdock reservoir", "lochore", "loch ore", "llanelli reservoir",
}
EXCLUDED_WATERS = {
    "ivy lake", "blashford lake", "chew valley lake", "blagdon lake", "loch muick",
    "loch of lintrathen", "redgrave pinsent rowing lake", "hartlepool marina", "granton harbour",
}
# Coast recreational waters with mapped regular use and independent open-sea checks.
COAST_COURSES = (
    ("Western Solent", 434850, 97580, 860, 305, -.26),
    ("Central Solent", 452100, 97540, 815, 370, .21),
    ("Spithead", 461700, 97750, 1100, 440, -.40),
    ("Poole Bay", 406380, 88170, 830, 360, .29),
    ("Weymouth Bay", 370950, 78680, 615, 312, .84),
    ("Plymouth Sound", 247400, 51230, 890, 410, 1.39),
    ("Carrick Roads", 183850, 36250, 890, 280, 1.27),
    ("Falmouth Bay", 182050, 29290, 1000, 420, -.32),
    ("Tor Bay", 293480, 62070, 950, 430, -.36),
    ("Swansea Bay", 265620, 185440, 1150, 430, .22),
    ("Menai Strait", 254870, 371640, 620, 190, .25),
    ("Cardigan Bay", 250150, 313430, 1100, 450, .80),
    ("Milford Haven", 186900, 204180, 820, 250, .15),
    ("Firth of Clyde", 218180, 660670, 1650, 560, .46),
    ("Gare Loch", 223330, 682080, 820, 270, 1.20),
    ("Firth of Forth", 326930, 688570, 1250, 460, .11),
    ("Oban Bay", 183740, 729540, 730, 270, .20),
    ("Stornoway Harbour", 141410, 931910, 630, 230, 1.11),
    ("Isle of Bute", 210950, 665800, 1030, 340, .25),
    ("Dart Estuary", 288540, 51010, 455, 162, 1.35),
    ("Christchurch Bay", 420650, 91050, 1000, 405, .45),
    ("Start Bay", 287620, 46770, 790, 365, 1.45),
    ("Teignmouth", 295930, 71980, 860, 350, 1.54),
    ("Fowey", 212370, 50180, 510, 225, 1.37),
    ("Aberystwyth Bay", 256250, 283210, 715, 330, 1.18),
    ("Exmouth", 300680, 79070, 900, 356, 1.35),
)

# Generic roll-on/roll-off hull sizes for the larger mapped vehicle services.
# Changes in hull dimensions are checked against the same swept navigation guard.
CAR_FERRIES = {
    ("southampton","cowes"): (85.4,16.6),
    ("portsmouth","fishbourne"): (81.6,17.7),
    ("lymington","yarmouth"): (60.1,14.4),
    ("oban","craignure"): (74.5,16.5),
    ("oban","colonsay"): (69.8,15.6),
    ("oban","castlebay"): (83.1,16.2),
    ("wemyss bay","rothesay"): (60.8,15.4),
    ("ardrossan","brodick"): (82.1,15.8),
    ("troon","brodick"): (82.1,15.8),
    ("uig","tarbert"): (81.2,16.3),
    ("ullapool","stornoway"): (96.2,17.6),
    ("dover","calais"): (96.7,19.0),
}
NARROWBOAT, CRUISER, DINGHY, YACHT, COASTER, FERRY = range(6)
VESS_NAMES = ("narrowboat", "river cruiser", "dinghy", "sailing yacht", "coastal launch", "ferry")
CLOSED, REVERSE, MARINE = 1, 2, 4


def hash32(label):
    return int.from_bytes(hashlib.blake2s(str(label).encode(), digest_size=4).digest(), "little")


def unit(key):
    return (key >> 8) * (1 / 16777216.)


def shortname(tags):
    return tags.get("name:en") or tags.get("name") or ""


def source_feature(path):
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        for uid, kind, version, rank, tags, wkb in db.execute(
            "SELECT uid,kind,version,rank,tags,shape FROM feature"
        ):
            yield (uid, kind), (version, rank, len(wkb)), path.stem, tags, wkb


@dataclass(frozen=True)
class Feature:
    uid: str
    kind: str
    source: str
    tags: dict
    g: object

    @property
    def name(self):
        return shortname(self.tags)


def select_features(folder):
    best, counts = {}, Counter()
    for db in sorted(folder.glob("*.sqlite3")):
        for key, score, source, tags, wkb in source_feature(db):
            if key not in best or score > best[key][0]:
                best[key] = (score, source, tags, wkb)
    out = defaultdict(list)
    for (uid, kind), (_, source, tags, wkb) in sorted(best.items()):
        g = sh.from_wkb(wkb)
        if not sh.intersects(LIMIT, g):
            continue
        out[kind].append(Feature(uid, kind, source, json.loads(tags), g))
        counts[kind] += 1
    return out, counts


def parts(g, kind):
    if g.geom_type == kind:
        yield g
    elif g.geom_type.startswith("Multi") or g.geom_type == "GeometryCollection":
        for item in g.geoms:
            yield from parts(item, kind)


def positive(tags, *keys):
    return any(tags.get(k) in WATER_OPEN for k in keys)


@lru_cache(maxsize=None)
def named_reach(name):
    return sh.union_all([sh.box(*bounds) for bounds in RIVER_REACHES[name]])


def nav_region(feature):
    tags = feature.tags
    if tags.get("motorboat") in DENIED:
        return None
    name = feature.name.casefold().strip()
    known = positive(tags, "boat", "motorboat", "navigable", "navigation")
    operator = tags.get("operator", "").casefold()
    public = operator in ("canal & river trust", "canal and river trust", "scottish canals", "broads authority")
    if feature.kind == "canal":
        if any(word in name for word in CANAL_UNSUITABLE):
            return None
        if known or public or "canal" in name or "navigation" in name or name == "new junction canal":
            return LIMIT
        return None
    if known or public:
        return LIMIT
    key = re.sub(r"^river | river$", "", name)
    if key not in RIVER_REACHES:
        return None
    return named_reach(key)


def wet_polygon(f):
    if f.tags.get("tidal") == "yes":
        return False
    kind = f.tags.get("water", "")
    return kind not in ("lagoon", "wastewater", "tailings_pond", "reflecting_pool", "ditch")


def make_legacy(resources):
    """Exclude the exact old LocalJourneys launch axes and named quay patches."""
    p = (resources / "Ridge.bin").read_bytes()
    if p[:8] != b"RDGE2601":
        raise ValueError("The legacy ridge overlay revision changed")
    count = struct.unpack_from("<I", p, 8)[0]
    old = {31, 30, 29, 28, 27, 26, 25, 23, 24, 22, 21, 12, 11, 10, 20, 9, 8, 19, 1, 18, 17, 16, 15, 14, 0}
    offset = 16
    guards = []
    for i in range(count):
        kind, _, _, n = struct.unpack_from("<BBHH", p, offset)
        offset += 6
        if i in old:
            if kind != 0:
                raise ValueError("The legacy launch way IDs changed")
            xy = np.frombuffer(p, "<u4", n * 2, offset).reshape(-1, 2) * .01 + ORIGIN
            guards.append(sh.LineString(xy).buffer(35.))
        offset += 8 * n
    return guards + [sh.box(502475., 111801., 502586., 112041.),
                     sh.box(541886., 110132., 542012., 110396.)]


def cached_structures(folder):
    """Physical hulls, landing stages and pier arms from the existing scenery sources."""
    result = []
    if not folder.is_dir():
        return result
    queries = {
        "maritime.sqlite3": ("SELECT geometry FROM candidate",
                             "SELECT geometry FROM feature WHERE kind IN ('pier','pontoon','jetty','breakwater')"),
        "maritime.dense.sqlite3": ("SELECT geometry FROM candidate",),
    }
    for name, jobs in queries.items():
        dbfile = folder / name
        if not dbfile.is_file():
            continue
        with closing(sqlite3.connect(dbfile.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            for query in jobs:
                for (blob,) in db.execute(query):
                    g = sh.from_wkb(blob)
                    if g.geom_type != "Point":
                        result.append(g.buffer(2.2, quad_segs=3))
    return result


class LocalWet:
    def __init__(self, features, vector, structures, resources):
        self.os = OSWater(vector)
        waters = []
        for f in features["water"]:
            if wet_polygon(f):
                waters.extend(parts(f.g, "Polygon"))
        self.water = sh.STRtree(waters)
        barriers = make_legacy(resources) + structures
        for kind, clearance in (("barrier", 12.), ("blocked_water", 2.1), ("restricted_axis", 10.),
                                ("restricted_area", 5.)):
            for item in features[kind]:
                barriers.append(sh.buffer(item.g, clearance, quad_segs=4))
        self.guards = sh.STRtree(barriers)

    def union(self, tree, region):
        gs = tree.geometries[tree.query(region, predicate="intersects")]
        pieces = sh.intersection(gs, region, grid_size=.1)
        return sh.union_all([g for p in pieces for g in parts(p, "Polygon")], grid_size=.1)

    @lru_cache(maxsize=96)
    def tile(self, x, y):
        box = sh.box(x-110, y-110, x+STEP+110, y+STEP+110)
        window = self.os._tile(x, y)
        water = self.union(self.water, box)
        # Use independent mapped polygon outlines wherever available. Remove
        # drying land even where a chart or tidal waterway covers it.
        wet = sh.union_all([window.retained, water], grid_size=.1)
        forbidden = self.union(self.guards, box)
        if not window.foreshore.is_empty:
            forbidden = sh.union_all([forbidden, window.foreshore.buffer(1.65, quad_segs=3)], grid_size=.1)
        result = sh.difference(wet, forbidden, grid_size=.1)
        sh.prepare(result)
        sh.prepare(forbidden)
        return result, forbidden


class Sea:
    """Independently verify open water using the atlas's 20 m OS cover raster."""
    def __init__(self, path):
        if path.stat().st_size != 875000000:
            raise ValueError(f"Unexpected cover raster dimensions in {path}")
        self.map = np.memmap(path, "u1", mode="r", shape=(50000,17500))

    def wet(self, xy):
        i, j = np.floor(xy / 20.).astype(int).T
        good = (i >= 0) & (i < 35000) & (j >= 0) & (j < 50000)
        mask = np.zeros(len(j), dtype=bool)
        u, v = i[good], j[good]
        mask[good] = ((self.map[v, u//2] >> ((u&1)*4)) & 7) == 0
        return mask

    def covers(self, envelopes):
        # A one-cell extra margin includes every 20 m raster cell touched
        # by the rotated envelopes, as well as their immediate surroundings.
        bounds = sh.bounds(envelopes)
        lo = np.floor((bounds[:, :2]-20.)/20.).astype(int)
        hi = np.floor((bounds[:, 2:]+20.)/20.).astype(int)
        span = hi-lo+1
        i,j = np.meshgrid(np.arange(span[:,0].max()),np.arange(span[:,1].max()))
        stencil = np.column_stack((i.ravel(), j.ravel()))
        cells = lo[:, None] + stencil
        inside = (stencil < span[:, None]).all(axis=2)
        wet = self.wet((cells.reshape(-1,2)+.5)*20.).reshape(inside.shape)
        return (wet | ~inside).all(axis=1)


@dataclass
class Route:
    label: str
    evidence: str
    kind: int
    flags: int
    key: int
    speed: float
    length: float
    beam: float
    phase: float
    idle: float
    xy: object
    u: object
    z: object = None


def spec(kind, label, scale=None):
    seed = hash32(label)
    sizes = {
        NARROWBOAT: (12.4, 17.6, 2.01, 2.11, .91, 1.62),
        CRUISER: (6.9, 10.8, 2.56, 3.35, 1.54, 2.68),
        DINGHY: (3.7, 4.58, 1.47, 1.83, 1.42, 2.97),
        YACHT: (7.8, 10.8, 2.55, 3.18, 2.22, 3.98),
        COASTER: (8.6, 14.8, 2.73, 4.28, 3.2, 5.4),
        FERRY: (18., 45., 5.25, 12.5, 4.7, 8.15),
    }
    a,b,c,d,e,f = sizes[kind]
    t = unit(seed) if scale is None else scale
    return seed, e+(f-e)*unit(hash32(f"speed:{seed}")), a+(b-a)*t, c+(d-c)*t


def groups(cell):
    unique, ix = np.unique(cell, axis=0, return_inverse=True)
    for i, key in enumerate(unique):
        yield key, np.flatnonzero(ix == i)


def unit_vector(xy):
    z = np.linalg.norm(xy, axis=1, keepdims=True)
    return xy / np.maximum(z, 1.e-8)


def samples(line, pitch, arm, closed):
    length = line.length
    t = np.linspace(0., length, max(3, int(math.ceil(length/pitch))+1))
    def at(s):
        s = np.mod(s, length) if closed else np.clip(s, 0., length)
        return sh.get_coordinates(sh.line_interpolate_point(line, s))
    centre = at(t)
    before, after = unit_vector(centre-at(t-arm)), unit_vector(at(t+arm)-centre)
    directors = unit_vector(before+after)
    turn = np.einsum("ij,ij->i", before, after)
    if not closed:
        turn[0] = turn[-1] = 1.
    else:
        directors[-1], turn[-1] = directors[0], turn[0]
    return t, centre, directors, turn


def rectangles(centre, u, fore, across):
    a, b = u*fore, u[:, ::-1]*[-across, across]
    return centre[:, None] + np.stack((a+b, a-b, -a-b, -a+b), axis=1)


def screened(line, kind, length, beam, flags, wet, sea):
    """Require the entire swept hull to fit. The edge hulls overlap."""
    marine, closed = bool(flags & MARINE), bool(flags & CLOSED)
    pitch = 4.4 if kind == NARROWBOAT else 5.8 if kind == CRUISER else 9.8 if kind <= YACHT else 13.8
    arm = .46*length
    arc, xy, u, turn = samples(line, pitch, arm, closed)
    good = (turn > (.891 if kind == NARROWBOAT else .796)) & sh.contains_xy(LIMIT, *xy.T)
    # A conservative oblong includes the moving hull as well as a modest bank
    # margin. Reduced curvature and adjacent hulls bound intermediate poses.
    clearance = .46 if kind <= CRUISER else 1.25 if not marine else 3.9
    hulls = rectangles(xy, u, .5*length+clearance+pitch*.12, .5*beam+clearance)
    sweep = sh.convex_hull(sh.multipoints(np.concatenate((hulls[:-1], hulls[1:]), axis=1)))
    ok = good[:-1] & good[1:]
    for cell, js in groups((np.floor(xy[:-1]/STEP)*STEP).astype(int)):
        i = js[ok[js]]
        if not len(i):
            continue
        mapped, excluded = wet.tile(*map(int,cell))
        s = sweep[i]
        proof = sh.covers(mapped, s)
        if marine and np.any(~proof):
            proof[~proof] = sea.covers(s[~proof])
            proof &= ~sh.intersects(excluded, s)
        ok[i] &= proof
    return arc, xy, u, ok


def uninterrupted(ok):
    t = np.flatnonzero(np.diff(np.r_[False, ok, False]))
    yield from zip(t[::2], t[1::2]+1)


def group_lines(fs):
    groups = defaultdict(list)
    for f in fs:
        label = f.name
        if f.kind in ("canal", "river"):
            area = nav_region(f)
            if area is None:
                continue
            if area != LIMIT:
                g = f.g.intersection(area)
            else:
                g = f.g
        else:
            g = f.g
        if not g.is_empty:
            key = (f.kind, label or f.tags.get("operator") or f.kind.title())
            groups[key].append((f.uid, g))
    for (kind, name), ways in sorted(groups.items()):
        lines = sorted((g for _, g in ways), key=lambda g: g.bounds)
        joined = sh.line_merge(sh.union_all(lines, grid_size=.1))
        ids = [p for p, _ in ways]
        links = list(parts(joined, "LineString"))
        if not links:
            continue
        tree = sh.STRtree([g for _, g in ways])
        for line in links:
            if line.length >= (235. if kind in ("canal", "river") else 720.):
                shared = tree.query(line, predicate="dwithin", distance=.12)
                evidence = ",".join(sorted(ids[i] for i in shared))
                if evidence:
                    yield kind, name, evidence, line


def mapped_speed(value):
    if not value:
        return None
    result = re.fullmatch(r"(\d+(?:\.\d+)?)\s*(mph|mi/h|kph|km/h|knots?|kt)?",value.lower().strip())
    if not result:
        return None
    speed = float(result[1])
    unit = result[2] or "km/h"
    factor = .44704 if unit in ("mph","mi/h") else .514444 if unit in ("kt", "knot", "knots") else 1/3.6
    return speed*factor if .8<=speed*factor<=15. else None


def path_candidates(features):
    tracks = []
    sources = {}
    for k in ("canal", "river", "ferry", "fairway"):
        for f in features[k]:
            label = (f.name+" "+f.tags.get("operator","")).casefold()
            if k=="ferry" and any(word in label for word in ("hovertravel", "hovercraft", "cable ferry")):
                continue
            tracks.append(f)
            sources[f.uid]=f
    for path, label, evidence, line in group_lines(tracks):
        m = line.interpolate(.5, normalized=True)
        seedname = f"{path}:{label}:{round(m.x)}:{round(m.y)}"
        flags = hash32(seedname) & REVERSE
        tags = [sources[i].tags for i in evidence.split(",") if i in sources]
        scale = None
        if path == "canal":
            kind = CRUISER if any(name in label.casefold() for name in ("caledonian", "crinan",
                           "forth and clyde", "manchester ship", "gloucester and sharpness")) else NARROWBOAT
        elif path == "river":
            kind = CRUISER
        elif path == "ferry":
            seed = hash32(seedname)
            if line.length > 71000.:
                continue
            if line.length > 2100 and (any(t.get("motor_vehicle") in WATER_OPEN for t in tags)
                    or line.length > 6500.):
                kind, scale = FERRY, min(.94, max(.11, (line.length-2100.) / 39000. + .15*unit(seed)))
            else:
                kind = COASTER
            flags |= MARINE
        else:
            if line.length < 1300:
                continue
            kind, flags = COASTER, flags | MARINE
        key,speed,length,beam=spec(kind,seedname,scale)
        if kind==FERRY:
            vessel_name=label.casefold()
            for endpoints,size in CAR_FERRIES.items():
                if all(endpoint in vessel_name for endpoint in endpoints):
                    length,beam=size
                    break
        limits = [v for tag in tags if (v:=mapped_speed(tag.get("maxspeed")))]
        if label in ("River Thames", "Thames") and path=="river":
            limits.append(2.22)
        if limits:
            speed=min(speed,min(limits))
        yield path, label, evidence, kind, flags, (key,speed,length,beam), line


def oval(x, y, major, minor, angle, style):
    # Rounded reaches with varied geometry. Near-straight legs run between
    # broad racing turns and keep the boat from repeatedly spinning at a point.
    theta = np.linspace(0., math.tau, 89)
    c, s = np.cos(theta), np.sin(theta)
    p = np.column_stack((major*c*(1.+.078*style*s), minor*s*(1.+.23*style*c)))
    if style < 0:
        p[:, 0] += .14*minor*np.sin(2.*theta)
    rotation = np.array([[np.cos(angle), np.sin(angle)], [-np.sin(angle), np.cos(angle)]])
    coords = p@rotation + [x, y]
    coords[-1] = coords[0]
    return sh.LineString(coords)


def lake_candidates(features):
    waters = []
    for f in features["water"]:
        label = f.name
        key = label.lower().strip()
        tags = f.tags
        if not key or key in EXCLUDED_WATERS or tags.get("tidal") == "yes" or (
            tags.get("sailboat") in DENIED or tags.get("boat") in DENIED or tags.get("access") in DENIED
        ):
            continue
        if tags.get("drinking_water") == "yes" or tags.get("boundary") == "protected_area":
            continue
        if tags.get("water") not in (None,"lake","loch","reservoir","pond") and key not in LAKE_NAMES:
            continue
        if f.g.area < 62000 or f.g.area > 100e6:
            continue
        geom = max(parts(f.g,"Polygon"), key=lambda g:g.area, default=None)
        if geom is None:
            continue
        reservoir = (tags.get("water") == "reservoir" or tags.get("landuse") == "reservoir" or
                     "reservoir" in key or key in RESERVOIR_NAMES)
        waters.append((geom, label, f.uid, tags, reservoir))
    waters.sort(key=lambda t: (-t[0].area,t[2]))
    places = defaultdict(list)
    tree = sh.STRtree([r[0] for r in waters])
    for site in features["sailing_site"]:
        matches,distances = tree.query_nearest(site.g, max_distance=175., return_distance=True)
        if len(matches):
            # A single club may touch adjacent gravel pits. Assign the site
            # to the closest water outline, using a stable tie break.
            match = min(zip(distances,matches))[1]
            places[match].append(site.g.representative_point())
    accepted = []
    for i,(geom,label,evidence,tags,reservoir) in enumerate(waters):
        key = label.lower().strip()
        sailing = positive(tags, "sailboat")
        boating = positive(tags, "boat")
        clubhouse = places[i]
        if reservoir and not (clubhouse and (key in RESERVOIR_NAMES or boating or sailing)):
            continue
        if not reservoir and not (key in LAKE_NAMES or sailing or clubhouse):
            continue
        if any(geom.intersection(g).area > .54 * geom.area for g in accepted):
            continue
        accepted.append(geom)
        yield label, evidence, geom, clubhouse, reservoir


def lake_loops(features, wet, sea):
    for label, evidence, base, clubs, reservoir in lake_candidates(features):
        safe = base.buffer(-26., quad_segs=8)
        if safe.is_empty:
            continue
        goals = list(clubs)
        if not goals:
            goals = [safe.representative_point()]
        xmin, ymin, xmax, ymax = safe.bounds
        nx = max(2, min(36, int((xmax-xmin)/135)))
        ny = max(2, min(36, int((ymax-ymin)/135)))
        e, n = np.meshgrid(np.linspace(xmin,xmax,nx+2)[1:-1],np.linspace(ymin,ymax,ny+2)[1:-1])
        xy = np.column_stack((e.ravel(), n.ravel()))
        xy = xy[sh.contains_xy(safe, *xy.T)]
        if not len(xy):
            continue
        interior = sh.points(xy)
        shore = sh.distance(interior, safe.boundary)
        score = shore - .13*np.min(np.vstack([sh.distance(interior,g) for g in goals]), axis=0)
        used = []
        max_count = 3 if base.area > 7e6 else 2 if base.area > 1.4e6 else 1
        for i in np.argsort(-score):
            if len(used) >= max_count:
                break
            x,y = xy[i]
            if shore[i] < 31 or any(np.linalg.norm(xy[i]-c) < 550. for c in used):
                continue
            label_seed = f"lake:{evidence}:{len(used)}"
            rng = unit(hash32(label_seed))
            kind = YACHT if base.area > 2.2e6 and not reservoir and (rng < .55 or used) else DINGHY
            key, speed, length, beam = spec(kind,label_seed)
            minor = min(227., max(36., .62*shore[i]))
            major = min(522., 1.9*minor)
            ok = False
            for angle in (0., .49, 1.02, 1.57, 2.1, 2.59):
                line = oval(x,y,major,minor,angle, 2.*rng-1.)
                if not safe.covers(line):
                    continue
                arc, points, u, valid = screened(line, kind, length, beam, CLOSED, wet, sea)
                if valid.all():
                    ok = True
                    break
            if not ok:
                continue
            used.append(xy[i])
            yield Route(label, evidence, kind, CLOSED | (key & REVERSE), key, speed, length, beam, rng, 0., points, u)


def coast_loops(wet, sea, features):
    facilities = features["sailing_site"] + features["marina"]
    sites = sh.STRtree([f.g for f in facilities])
    for label, x, y, major, minor, angle in COAST_COURSES:
        label_seed = f"coast:{label}"
        rng = unit(hash32(label_seed))
        kind = COASTER if rng < .38 else YACHT
        key, speed, length, beam = spec(kind, label_seed)
        flags = CLOSED | MARINE | (key & REVERSE)
        for s in (1., .76, .55):
            if s*minor < 89:
                continue
            route = oval(x, y, s*major, s*minor, angle, 2.*rng-1.)
            matches=sites.query_nearest(route,max_distance=6500.)
            if not len(matches):
                continue
            arc, points, u, valid = screened(route, kind, length, beam, flags, wet, sea)
            if valid.all():
                clue=facilities[min(matches)]
                yield Route(label, f"coastal facilities: {clue.uid}", kind, flags, key, speed, length, beam,
                            rng, 0., points, u)
                break
