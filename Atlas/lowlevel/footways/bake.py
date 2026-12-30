"""OSM ground detail for selected 600 m pages. All positions are EPSG:27700."""
import argparse
from collections import Counter, defaultdict
import csv
import importlib.util
import json
from pathlib import Path
import struct
import time
import zlib

import numpy as np
import shapely as sh
from scipy.spatial import cKDTree

if __package__:from .extract import HEADER, ORIGIN
else:from extract import HEADER, ORIGIN

BASE = np.array([244000, 79800])
COLUMNS=660
POINT = struct.Struct('<HHHHBBBBbb')
LINE = np.dtype([('coords','<u2',4),('style','u1',4),('mitre','i1',2)])
OPEN = (1,2,3,9,10)
TAU = 2*np.pi


class ExtraWays:
    """Already screened, deduplicated and aligned local survey lines in BNG."""
    def __init__(self, files):
        data, geometry = [], []
        for path in files:
            src = json.loads(path.read_text())
            if src.get('type') != 'FeatureCollection':
                raise ValueError(f'Expected a BNG FeatureCollection in {path}')
            for item in src['features']:
                props = item.get('properties') or {}
                k = int(props.get('kind',21))
                s = int(props.get('style',0))
                w = round(10*float(props.get('width') or 0.))
                if k not in (21,22,23) or s not in range(13) or w<0:
                    raise ValueError('Invalid extra path class, style or width')
                profile = s|128|(64 if props.get('faint',False) else 0)
                g = sh.from_geojson(json.dumps(item['geometry']))
                if g.geom_type not in ('LineString','MultiLineString') or not g.is_valid:
                    raise ValueError('Expected valid extra path lines')
                for line in sh.get_parts(g):
                    if line.length < .26:
                        continue
                    x,y,r,t = line.bounds
                    if not (100000<x<=r<800000 and 0<y<=t<800000):
                        raise ValueError('Expected British National Grid metres')
                    data.append((k,s,min(w,255),0,profile,-len(data)-1))
                    geometry.append(line)
        self.tags = np.array(data,dtype=np.int64)
        self.tree = sh.STRtree(geometry)
        if files:
            print('additional BNG lines',len(data),'metres',round(sh.length(self.tree.geometries).sum()),flush=True)

    def append(self,block,trail,ways,boundaries,clear):
        x,y = block
        ids = np.sort(self.tree.query(sh.box(x-30,y-30,x+12030,y+12030)))
        if not len(ids):
            return trail,ways,clear
        lines,meta = self.tree.geometries[ids],self.tags[ids]
        i,j = sh.STRtree(boundaries).query(lines,predicate='intersects')
        if len(i):
            pts,index = sh.get_parts(sh.intersection(lines[i],boundaries[j]),return_index=True)
            at = sh.get_type_id(pts)==0
            gaps = np.column_stack((coords(pts[at]),.5*width(meta[i[index[at]]])+.29))
            clear = np.vstack((clear,gaps))
        return np.vstack((trail,meta)),np.concatenate((ways,lines)),clear


def layers(cache, e, n):
    """Join overlapping county extracts, deduplicating IDs per entity type."""
    entries = {}
    for path in sorted(cache.glob(f'*/{e}_{n}.z')):
        if path.parent.name.endswith('.tmp'):
            continue
        with path.open('rb') as stream:
            while size := stream.read(4):
                data = zlib.decompress(stream.read(struct.unpack('<I',size)[0]))
                i = 0
                while i < len(data):
                    ident,k,s,w,h,bearing,nbytes = HEADER.unpack_from(data,i)
                    i += HEADER.size
                    key = (k>10,ident)
                    if key not in entries:
                        entries[key] = ((k,s,w,h,bearing,ident),data[i:i+nbytes])
                    i += nbytes
                assert i == len(data)
    if not entries:
        return np.empty((0,6),int), np.empty(0,object)
    meta, wkb = zip(*(entries[k] for k in sorted(entries)))
    return np.array(meta,dtype=np.int64), sh.from_wkb(wkb)


def coords(points):
    return np.column_stack([sh.get_x(points),sh.get_y(points)])


def direction(ways, points):
    s = sh.line_locate_point(ways, points)
    a = coords(sh.line_interpolate_point(ways,np.maximum(0,s-1.9)))
    b = coords(sh.line_interpolate_point(ways,s+1.9))
    d = b-a
    length = np.linalg.norm(d,axis=1)
    d[length<.01] = [1,0]
    d /= np.where(length<.01,1,length)[:,None]
    return d, np.minimum(s,sh.length(ways)-s)


def width(meta):
    k, _, dm = meta[:,:3].T
    default = np.select([k==21,k==22,k==23,k==24],[1.53,2.35,3.45,3.68],1.34)
    return np.where(dm>=6,np.clip(dm*.1,.86,4.42),default)


def fingers(tree, ways, trail, nodes, marker, primary, direction):
    """Look for the next path arm at a surveyed fingerpost, before verge offset."""
    turns = np.zeros(len(nodes),int)
    style = np.zeros(len(nodes),int)
    for a in np.flatnonzero(marker):
        node = nodes[a]
        nearby = tree.query(node,predicate='dwithin',distance=4.)
        candidates = []
        for i in nearby:
            if i==primary[a] or trail[i,0]==24:
                continue
            line = ways[i]
            pos = line.project(node)
            point = line.interpolate(pos)
            for end in (max(pos-3.,0.),min(pos+3.,line.length)):
                other = line.interpolate(end)
                if point.distance(other)<1.65:
                    continue
                phi = np.arctan2(other.y-point.y,other.x-point.x)-direction[a]
                angle = (round(phi*256/TAU)+128)%256-128
                if 23<=abs(angle)<=105:
                    score = abs(abs(angle)-64)+13*node.distance(point)
                    candidates.append((score,angle,1 if trail[i,0]==22 else 0))
        if candidates:
            _,turns[a],style[a] = min(candidates)
    return turns,style


def furniture(meta, geom, trail, ways, fence, boundaries):
    """Fit each node to its way. Only infer gates at strong interior crossings."""
    node = sh.get_type_id(geom)==0
    node_meta, nodes = meta[node], geom[node]
    tree = sh.STRtree(ways)
    nearby, gap = tree.query_nearest(nodes,max_distance=38,return_distance=True,all_matches=False)
    i,j = nearby
    tags = node_meta[i]
    kinds = tags[:,0]
    # Driveways count only for mapped barriers immediately on the centreline.
    ok = np.where(np.isin(kinds,OPEN), gap<=1.7, gap<np.where(kinds==6,34.,18.))
    ok &= (trail[j,0]!=24) | (np.isin(kinds,OPEN)&(gap<.52))
    i,j = i[ok],j[ok]
    tags = node_meta[i]
    axis,_ = direction(ways[j],nodes[i])
    k,m,dm,cm,bearing,ids = tags.T
    w = width(trail[j])
    w = np.where(dm>=7,np.clip(dm*.1,.84,4.3),w)
    w = np.where((k==2)|(k==3),1.56,w)
    points = coords(nodes[i])
    # Move a centreline marker just onto the verge. The path stays clear
    # for walkers and riders. Preserve the side of the actual mapped point.
    normal = np.column_stack((-axis[:,1],axis[:,0]))
    closest = coords(sh.line_interpolate_point(ways[j],sh.line_locate_point(ways[j],nodes[i])))
    side = np.sum((points-closest)*normal,axis=1)
    rim = .44*w + np.select([k==5,k==6,k==7],[.61,1.28,.54],.33)
    shift = np.maximum(0,rim-np.abs(side)) * np.where(side<0,-1.,1.)
    shift[np.isin(k,OPEN)] = 0
    points += normal*shift[:,None]
    angle = np.arctan2(axis[:,1],axis[:,0])
    # Local +Y follows the path, +X is the right-hand perpendicular.
    # A seat faces -X, normally towards its adjacent path.
    furniture = (k==5)|(k==6)|(k==7)
    angle[furniture & (side>=0)] += np.pi
    tagged = furniture & (bearing!=65535)
    angle[tagged] = -np.deg2rad(bearing[tagged])
    m = m.copy()
    m[(k==4)|(k==8)] = (trail[j,0][(k==4)|(k==8)]==22)
    m[(k==1)&(w>=2.9)] |= 1
    turns,arm = fingers(tree,ways,trail,nodes[i],k==4,j,angle)
    objects = np.column_stack((points,k,m,w,cm,angle,ids%256,turns,arm))
    # Preserve distinct adjacent gates in a paired bridleway entrance.
    mapped = [objects[np.isin(k,OPEN),:2]]
    pair = sh.STRtree(boundaries).query(ways,predicate='intersects')
    i,j = pair
    shared = sh.get_parts(sh.intersection(ways[i],boundaries[j]),return_index=True)
    pt = sh.get_type_id(shared[0])==0
    at = shared[0][pt]
    i,j = i[shared[1][pt]],j[shared[1][pt]]
    here = coords(at)
    # Leave a real opening where the paths cross a measured boundary, even
    # when it has no explicitly mapped gate or stile.
    clear = np.column_stack((here,.5*width(trail[i])+.29))
    select = (trail[i,0] <= 23)&(trail[i,1]!=1)&np.isin(fence[j,0],[11,12,17])
    if len(mapped[0]):
        select &= cKDTree(mapped[0]).query(here)[0] > 9
    i,j,at = i[select],j[select],at[select]
    along,a = direction(ways[i],at)
    across,b = direction(boundaries[j],at)
    cross = (a>2)&(b>2)&(np.abs(np.sum(along*across,axis=1))<.75)
    if cross.any():
        xy = coords(at[cross])
        u = along[cross]
        w = width(trail[i[cross]])
        m = 4+(w>2.9)
        infer = np.column_stack((xy,np.ones(len(xy)),m,w,np.zeros(len(xy)),
                                 np.arctan2(u[:,1],u[:,0]),trail[i[cross],5]%256))
        # Double-mapped hedges and near-parallel fences can give two cuts.
        if len(xy)>1:
            dist = cKDTree(xy).query(xy,k=2)[0][:,1]
            infer = infer[dist>8.]
        objects = np.vstack((objects,np.pad(infer,((0,0),(0,2)))))
    gates = objects[np.isin(objects[:,2],OPEN)]
    clear = np.vstack((clear,np.column_stack((gates[:,:2],.5*gates[:,4]+.23))))
    return objects, clear


def buckets(cache, block):
    e,n = block
    meta, geom = layers(cache,e,n)
    t,b = meta[:,0]>=21,(meta[:,0]>=11)&(meta[:,0]<21)
    trail, ways = meta[t], geom[t]
    fence, boundaries = meta[b], geom[b]
    objects,clear = furniture(meta,geom,trail,ways,fence,boundaries)
    return objects,clear,trail,ways,fence,boundaries


def pages(priority):
    grid = np.zeros((580,660),dtype='u1')
    with priority.open() as stream:
        for row in csv.DictReader(stream):
            i,j = (np.array([int(row['e']),int(row['n'])])-BASE)//600
            assert j*660+i == int(row['id'])
            grid[j,i] = int(row['tier'])
    return grid


def blocks(grid):
    for row,col in zip(*np.nonzero(grid.reshape(29,20,33,20).max(axis=(1,3)))):
        yield tuple(BASE + np.array([col,row])*12000)


def place(objects, block, grid):
    pos = objects[:,:2]
    local = (pos-block)
    valid = (local>=0).all(1)&(local<12000).all(1)
    xy = pos[valid]
    i,j = ((xy-BASE)//600).astype(int).T
    active = grid[j,i]>0
    return objects[valid][active], i[active]+COLUMNS*j[active]


def openings(args):
    grid = pages(args.priority)
    start = time.monotonic()
    counts = Counter()
    with args.openings.open('w',newline='') as stream:
        writer = csv.writer(stream,lineterminator='\n')
        writer.writerow(['e','n','radius'])
        for block in blocks(grid):
            items = place(buckets(args.cache,block)[0],block,grid)[0]
            for x,y,k,mat,w,*_ in items:
                counts[int(k),int(mat)>=4] += 1
                if k in OPEN:
                    writer.writerow([f'{x:.2f}',f'{y:.2f}',f'{.5*w+.86:.2f}'])
    print('objects',counts,'time',time.monotonic()-start,flush=True)


def gap_barriers(boundaries,clear):
    """Trim railings through gates and trail intersections, even at page seams."""
    if not len(clear) or not len(boundaries):
        return boundaries
    b = boundaries.copy()
    p = sh.points(clear[:,:2])
    radius = clear[:,2]
    i,j = sh.STRtree(b).query(p,predicate='dwithin',distance=radius)
    if len(j):
        cutters = sh.buffer(p,radius,quad_segs=4)
        while len(j):
            _,first = np.unique(j,return_index=True)
            b[j[first]] = sh.difference(b[j[first]],cutters[i[first]])
            keep = np.ones(len(j),bool)
            keep[first] = False
            i,j = i[keep],j[keep]
    return b


def deconflict(objects):
    """Keep one furnishing where nearby map nodes describe the same opening."""
    if len(objects)<2:
        return objects
    keep = np.ones(len(objects),bool)
    k = objects[:,2]
    rank = {3:5,2:4,9:3,10:2,1:1}
    for i,j in sorted(cKDTree(objects[:,:2]).query_pairs(1.48)):
        if not keep[i] or not keep[j]:
            continue
        if k[i] in OPEN and k[j] in OPEN:
            keep[i if rank[k[i]]<rank[k[j]] else j] = False
        elif k[i]==k[j] and np.linalg.norm(objects[i,:2]-objects[j,:2]) < .9:
            keep[j] = False
    return objects[keep]


def segments(geometry,meta,block,grid,gates=None,log_extra=False):
    """Split ways at exact 600 m boundaries. Encode mitres at original bends."""
    e,n = block
    clipped = sh.clip_by_rect(geometry,e-30,n-30,e+12030,n+12030)
    pieces, idx = sh.get_parts(clipped,return_index=True)
    curves = sh.simplify(pieces,.16,preserve_topology=False)
    points, part = sh.get_coordinates(curves,return_index=True)
    snapped = np.zeros(len(points),bool)
    terminal = np.zeros(len(points),bool)
    fork = np.zeros(len(points),bool)
    join = np.zeros(len(points),np.int8)
    if gates is None and len(points):
        # Taper a path into the adjacent terrain, but leave the full
        # width through an ordinary join between two mapped ways.
        ends = np.flatnonzero(np.r_[True,np.diff(part)!=0]|np.r_[np.diff(part)!=0,True])
        xy = np.rint(20*points[ends]).astype(np.int64)
        _,which,counts = np.unique(xy[:,0]*10000000+xy[:,1],return_inverse=True,return_counts=True)
        # A T junction often ends at a node in the middle of the other
        # way. Find these against the full lines, including bends retained
        # with sub-metre simplification. Taper only actual isolated ends.
        i,j = sh.STRtree(curves).query(sh.points(points[ends]),predicate='dwithin',distance=.235)
        middle = np.zeros(len(ends),bool)
        middle[i[j!=part[ends[i]]]] = True
        terminal[ends] = (counts[which]==1)&~middle
        # OSM often splits a continuous trail at a change of tag.
        # Make both endpoint cross-sections meet at the same half-turn
        # for compatible paths. Flat ends would leave a V-shaped hole.
        pairs = np.flatnonzero(counts[which]==2)
        if len(pairs):
            order = ends[pairs[np.argsort(which[pairs],kind='stable')]].reshape(-1,2)
            way = meta[idx[part[order]]]
            compatible = ((way[:,0,0]==way[:,1,0]) &
                          (way[:,0,2]==way[:,1,2]) &
                          ((way[:,0,4]&127)==(way[:,1,4]&127)))
            order = order[compatible]
            is_start = np.r_[True,np.diff(part)!=0][order]
            direction = np.where(is_start,1,-1)
            arm = points[order+direction]-points[order]
            arm /= np.maximum(.02,np.linalg.norm(arm,axis=2))[:,:,None]
            u,v = arm[:,0],arm[:,1]
            bend = (u[:,0]*v[:,1]-u[:,1]*v[:,0])/np.maximum(.35,1-(u*v).sum(axis=1))
            join[order] = np.rint(96*np.clip(bend,-1.2,1.2))[:,None]*direction*[1,-1]
        candidates = np.flatnonzero((counts[which]>=3)|((counts[which]==1)&middle))
        if len(candidates):
            winners = candidates[np.argsort(-width(meta[idx[part[ends[candidates]]]]),kind='stable')]
            unique = np.unique(which[winners],return_index=True)[1]
            fork[ends[winners[unique]]] = True
    if gates is not None and len(points) and len(gates):
        # Connect an incoming rail to the actual hinge. Keep short, clipped
        # scraps of wire from crossing an adjacent open leaf.
        side = np.column_stack((np.sin(gates[:,6]),-np.cos(gates[:,6])))
        half = .5*np.maximum(1.26,gates[:,4])
        posts = np.vstack([gates[:,:2]+sign*side*half[:,None] for sign in (-1,1)])
        ends = np.flatnonzero(np.r_[True,np.diff(part)!=0]|np.r_[np.diff(part)!=0,True])
        distance,index = cKDTree(posts).query(points[ends])
        chosen = distance<.86
        snapped[ends[chosen]] = True
        points[ends[chosen]] = posts[index[chosen]]
    diff = np.diff(points,axis=0)
    dist = np.linalg.norm(diff,axis=1)
    pos = np.flatnonzero((np.diff(part)==0)&(dist>.08))
    if not len(pos):
        return
    d = diff[pos]/dist[pos,None]
    bend = np.clip((d[:-1,0]*d[1:,1]-d[1:,0]*d[:-1,1])/
                   np.maximum(.35,1+np.sum(d[:-1]*d[1:],axis=1)), -1.2,1.2)
    bend[np.diff(pos)!=1] = 0
    joint = np.rint(np.r_[0,bend,0]*96).astype(np.int8)
    # Each event leaves the same point on both sides, even where longitude
    # and latitude cross a page corner together. Reject zero-length remnants.
    p = points[pos]
    delta = diff[pos]
    base = (p-BASE)/600
    end = (p+delta-BASE)/600
    events = [np.arange(len(p)+1,dtype=float)]
    for u in (0,1):
        low = np.floor(np.minimum(base[:,u],end[:,u]))
        turns = (np.floor(np.maximum(base[:,u],end[:,u]))-low).astype(int)
        for j in range(1,turns.max(initial=0)+1):
            ix = np.flatnonzero(turns>=j)
            events.append(ix+np.clip((low[ix]+j-base[ix,u])/(end[ix,u]-base[ix,u]),0,1))
    cuts = np.sort(np.concatenate(events))
    take = np.flatnonzero(np.diff(cuts)>1.e-9)
    left, right = cuts[take],cuts[take+1]
    src = np.floor(.5*(left+right)).astype(int)
    start = p[src]+delta[src]*(left-src)[:,None]
    stop = p[src]+delta[src]*(right-src)[:,None]
    mid = .5*(start+stop)
    inside = ((mid-[e,n])>=0).all(1)&((mid-[e,n])<12000).all(1)
    keep = np.flatnonzero(inside)
    indices = ((mid[keep]-BASE)//600).astype(int)
    active = grid[indices[:,1],indices[:,0]]>0
    indices,keep = indices[active],keep[active]
    length = np.linalg.norm(stop[keep]-start[keep],axis=1)
    valid = length>.26
    if gates is not None and len(gates):
        valid &= (length>=1.32)|(cKDTree(gates[:,:2]).query(mid[keep])[0]>3.85)
    indices,keep,length = indices[valid],keep[valid],length[valid]
    if not len(keep):
        return
    here = indices*600+BASE
    raw = np.column_stack((start[keep]-here,stop[keep]-here))
    assert np.min(raw)>-.001 and np.max(raw)<600.001
    m = src[keep]
    joins = np.column_stack((np.where(left[keep]==m,joint[m],0),
                             np.where(right[keep]==m+1,joint[m+1],0)))
    records = np.zeros(len(m),LINE)
    records['coords'] = np.rint(raw*100)
    for axis in range(2):
        at = (left[keep]==m) if not axis else (right[keep]==m+1)
        tangent = join[pos[m]+axis]
        joins[:,axis] = np.where(at&(tangent!=0),tangent,joins[:,axis])
    records['mitre'] = joins
    records['mitre'][snapped[pos[m]]&(left[keep]==m),0] = 127
    records['mitre'][snapped[pos[m]+1]&(right[keep]==m+1),1] = 127
    records['mitre'][terminal[pos[m]]&(left[keep]==m),0] = 126
    records['mitre'][terminal[pos[m]+1]&(right[keep]==m+1),1] = 126
    records['mitre'][fork[pos[m]]&(left[keep]==m),0] = 120
    records['mitre'][fork[pos[m]+1]&(right[keep]==m+1),1] = 120
    tags = meta[idx[part[pos[m]]]]
    k,s,w,h,bearing,ids = tags.T
    if gates is None and (bearing>=256).any():
        raise ValueError("These are pre-Rural extracts. Use a fresh cache with extract.py.")
    records['style'] = np.column_stack((k,np.where(k>=21,bearing,s),
                                        np.where(k>=21,w,h),ids%256))
    data = indices[:,0]+indices[:,1]*COLUMNS, length, mid[keep], records
    return (*data,ids<0) if log_extra else data


def groups(ids):
    order = np.argsort(ids,kind='stable')
    starts = np.r_[0,np.flatnonzero(np.diff(ids[order]))+1]
    ends = np.r_[starts[1:],len(ids)]
    for a,b in zip(starts,ends):
        if b>a:
            yield int(ids[order[a]]),order[a:b]


def bundle(data,contents,grid,stats,paths=None):
    if data is None:
        return
    ids,length,mid,records = data[:4]
    kinds,mat,_,seed = records['style'].T
    tier = grid.ravel()[ids]
    if paths is None:
        # Budget by length and segment count. Retain long contiguous rural
        # ways before the many small links of an urban footway network.
        # The twin wheel track is now a single shader strip, leaving
        # room to carry most of the previously omitted footways. Keep
        # OSM-designated routes together through the remaining dense pages.
        cost = length+3.1
        useful = np.select([(mat&128)!=0,kinds==23,kinds==22,
                            (mat&15)>=2,kinds==25],[0,1,2,3,5],4)
        weight = useful+.002*seed
        limits = (0,5600,8000,11500)
    else:
        ix,dist = sh.STRtree(paths).query_nearest(sh.points(mid),return_distance=True,
                                                      max_distance=110,all_matches=False)
        nearest = np.full(len(ids),120.)
        nearest[ix[0]] = dist
        # Prioritise mapped walls and post-and-rail fences. At long range
        # omit unclassified wire runs unless they adjoin a footpath.
        solid = np.isin(kinds,[14,15,16])
        dense = np.isin(kinds,[12,13])
        attached = np.any(records['mitre']==127,axis=1)
        weight = .002*seed+np.select([attached,solid,dense],[-12.,0.,.65],1.)+np.floor(nearest/17.)
        cost = length*np.select([solid,dense],[1.03,1.84],1.)+1.8
        mask = (nearest<=np.take([0.,83.,120.,120.],tier))|solid|dense|attached
        ids,records,length,cost,weight = (v[mask] for v in (ids,records,length,cost,weight))
        limits = (0,690,1240,2180)
    for page, ix in groups(ids):
        ceiling = limits[grid.ravel()[page]]
        # In dense pages use the same order even if the source records
        # all fit. The renderer may need to stop earlier on a river page
        # with finer survey triangles. Keep named rights of way first.
        if paths is not None or cost[ix].sum()>ceiling*.42:
            ix = ix[np.argsort(weight[ix],kind='stable')]
            ix = ix[np.cumsum(cost[ix])<=ceiling]
        if paths is None:
            ix = ix[:1024-len(contents[page])//POINT.size]
        else:
            ix = ix[:395]
        if len(ix):
            contents[page].extend(records[ix].tobytes())
            stats['trail_m' if paths is None else 'boundary_m'] += length[ix].sum()
            if len(data)==5:
                added = data[4][ix]
                if added.any():
                    stats[f'additional_tier_{grid.ravel()[page]}_m'] += float(length[ix][added].sum())


def exclusions(path):
    raw = np.loadtxt(path)
    r = raw[raw[:,0]>0]
    strips = sh.linestrings(r[:,1:5].reshape(-1,2,2)+[502000,108000])
    keep = list(sh.buffer(strips,.5*r[:,5]+9.))
    keep.append(sh.box(501996,107996,526004,117004))
    return sh.STRtree(keep)


def build(args):
    spec = importlib.util.spec_from_file_location('payload',args.payload)
    payload = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(payload)
    grid = pages(args.priority)
    avoid = exclusions(args.airfields)
    extras = ExtraWays(args.extra)
    contents = defaultdict(bytearray)
    stats = Counter()
    start = time.monotonic()
    for ii,block in enumerate(blocks(grid)):
        objects,clear,trail,ways,fence,boundaries = buckets(args.cache,block)
        trail,ways,clear = extras.append(block,trail,ways,boundaries,clear)
        e,n = block
        hits = avoid.query(sh.box(e-30,n-30,e+12030,n+12030))
        if len(hits):
            blocked = sh.union_all(avoid.geometries[hits])
            objects = objects[~sh.intersects_xy(blocked,*objects[:,:2].T)]
            for g in (ways,boundaries):
                cut = sh.intersects(blocked,g)
                g[cut] = sh.difference(g[cut],blocked)
        objects = deconflict(objects)
        gates = objects[np.isin(objects[:,2],[1,2,3])]
        objects,ids = place(objects,block,grid)
        # Keep the measured crossings first, then other furniture and
        # finally the explicitly marked inferences. Limit dense station areas.
        for page,idx in groups(ids):
            k,m = objects[idx,2:4].T
            ranking = np.select([m>=4,k<=4,k<=8],[3,0,1],2)
            cap = (0,12,16,22)[grid.ravel()[page]]
            page_origin = BASE + 600*np.array([page%660,page//660])
            for j in idx[np.argsort(ranking,kind='stable')[:cap]]:
                x,y,k,mat,w,h,angle,seed,bend,arm = objects[j]
                u,v = np.rint(([x,y]-page_origin)*100).astype(int)
                heading = round(angle*65536/TAU)%65536
                contents[page].extend(POINT.pack(u,v,heading,round(w*100),int(k),int(mat),
                                                  int(h),int(seed),int(bend),int(arm)))
                if bend:
                    stats['finger_arms'] += 1
                stats['inferred' if mat>=4 else f'point_{int(k)}'] += 1
        foot = trail[:,0]!=24
        wall = fence[:,0]!=17
        bounds = gap_barriers(boundaries[wall],clear)
        bundle(segments(bounds,fence[wall],block,grid,gates),contents,grid,stats,ways[foot])
        bundle(segments(ways[foot],trail[foot],block,grid,log_extra=bool(args.extra)),contents,grid,stats)
        if ii%25==0:
            print('block',ii,'pages',len(contents),'seconds',round(time.monotonic()-start,1),flush=True)
    sizes = np.array([len(v)//POINT.size for v in contents.values()])
    print(stats,'records/page p50 p95 max',np.percentile(sizes,[50,95,100]),flush=True)
    assert POINT.size == LINE.itemsize == 14 and sizes.max()<=1024
    payload.write(args.output,contents)


def parser():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('cache',type=Path)
    ap.add_argument('priority',type=Path)
    ap.add_argument('--airfields',type=Path,help='XC/Airfields.tsv from the scenery pack')
    ap.add_argument('--extra',type=Path,action='append',default=[],
                    help='optional additional pre-screened BNG GeoJSON path lines')
    ap.add_argument('--payload',type=Path,default=Path(__file__).resolve().parents[1]/'payload.py')
    out = ap.add_mutually_exclusive_group(required=True)
    out.add_argument('--openings',type=Path,help='generate just the gate clearance table')
    out.add_argument('--output',type=Path,help='write the Footways.bin payload')
    return ap


if __name__=='__main__':
    args = parser().parse_args()
    if args.openings:
        openings(args)
    else:
        if not args.airfields:
            raise SystemExit('--airfields is required for the scenery payload')
        build(args)
