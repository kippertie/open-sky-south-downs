"""Build draped hill figures and individual megalith envelopes for Open Sky XC."""
from dataclasses import dataclass
from pathlib import Path
import argparse
import json
import math

import numpy as np
import pyproj
import shapely as sh
from shapely import affinity
from selection import FIGURES, GIANT, WELSH, INITIALS, AVEBURY, STONEHENGE, WALKS, ROPES


class Survey:
    def __init__(self, path):
        raw = json.loads(Path(path).read_text())
        project = pyproj.Transformer.from_crs(4326,27700,always_xy=True)
        self.lines = {}
        for key,nodes in raw["ways"].items():
            ll = np.array(nodes,dtype=float)*1e-7
            self.lines[int(key)] = sh.LineString(np.column_stack(project.transform(*ll.T)))
        self.roles = {int(k):v for k,v in raw["relations"].items()}

    def way(self, way):
        line = self.lines[way]
        if not line.is_ring:
            raise ValueError(f'Unexpected open or invalid polygon w{way}')
        return sh.Polygon(line)

    def multi(self, relation):
        rings = [(self.way(w), role) for w,role in self.roles[relation]]
        outer = [p for p,role in rings if role=='outer']
        holes = [[] for _ in outer]
        for p,role in rings:
            if role=='inner':
                # Several relations have islands inside holes, including the
                # lettering inside the Australian outline. Preserve those.
                _,i = min((q.area,i) for i,q in enumerate(outer)
                          if q.area>p.area and q.covers(p.representative_point()))
                holes[i].append(p)
        return sh.union_all([q.difference(sh.union_all(h)) if h else q
                             for q,h in zip(outer,holes)])

    def strokes(self, relation):
        parts = []
        for way,_ in self.roles[relation]:
            line = self.lines[way]
            # The poppy centre is a closed area. The larger YMCA contour,
            # letters and dates are strokes with estimated cut widths.
            if way==1220058903:
                parts.append(self.way(way))
            else:
                radius = {136177863:.59,1220058904:.49,1220055270:.41,1220055269:.41}.get(way,.31)
                parts.append(line.buffer(radius,join_style='mitre',mitre_limit=1.6,cap_style='flat'))
        return sh.union_all(parts)

    def figure(self, key):
        idx = int(key[1:])
        if key=='w320874580':
            return sh.union_all([self.way(w) for w in GIANT])
        if key=='r6283456':
            return sh.union_all([self.multi(idx)]+[self.way(w) for w in INITIALS])
        if key=='r3428467':
            return sh.union_all([self.multi(idx),self.multi(3431196)]+[self.way(w) for w in WELSH])
        if key in ('r16631518','r16631588'):
            return self.strokes(idx)
        if key.startswith('r'):
            return self.multi(idx)
        g = self.way(idx)
        if idx==136177857:
            # Two Rising Sun hillside carvings. Fit the mapped Lamb Down
            # pattern to the axis and extent of the Australian one at Fovant.
            motif = affinity.rotate(self.multi(13977151),49.3,origin='centroid')
            frame = affinity.rotate(g,-12.8,origin='centroid')
            x,y,r,t = motif.bounds
            a,b,c,d = frame.bounds
            motif = affinity.scale(motif,-(c-a)/(r-x),-(d-b)/(t-y),origin='center')
            motif = affinity.translate(motif,(a+c-x-r)*.5,(b+d-y-t)*.5)
            return affinity.rotate(motif,12.8,origin=g.centroid)
        if idx in (136180039,136177858,136177859,136177861,136177855,136177864):
            # Incomplete badge polygons mark the outer envelope. Use only a
            # pale inward border. Avoid filling the entire area in white.
            width = 1.2 if idx in (136180039,136177859) else 1.48
            return g.difference(g.buffer(-width,join_style='mitre',mitre_limit=1.8))
        return g


@dataclass
class Figure:
    name: str
    shape: object
    x: int
    y: int
    points: list
    faces: list


def surfaces(survey):
    for county,items in FIGURES.items():
        for key,name in items.items():
            g = survey.figure(key)
            yield key,name,g
    # Access route to the circle, including the grass return path and the
    # short hard-surfaced section over the Avenue. Widths are inferred.
    paved = sh.union_all([survey.lines[w].buffer(1.14,quad_segs=2) for w in WALKS[:-1]])
    grass = survey.lines[WALKS[-1]].buffer(1.35,quad_segs=2).difference(paved)
    yield 'visitor','Stonehenge visitor path',paved
    yield 'grass','Stonehenge grass path',grass


def figures(survey):
    for key,name,g in surfaces(survey):
        if g.is_empty or not g.is_valid:
            raise ValueError(f'{key}: {sh.is_valid_reason(g)}')
        x,y = map(round,g.centroid.coords[0])
        shape = affinity.translate(g,-x,-y)
        # Up to 6 cm simplification, tightening on finely resolved cuts.
        # Integer centimetres avoid platform float noise and help detect
        # any breaks between triangles during the constrained Delaunay.
        tol = .055 if name!='Cerne Abbas Giant' else .04
        q = sh.set_precision(shape.simplify(tol),grid_size=.01)
        if abs(q.area-g.area)>.02*g.area:
            q = sh.set_precision(shape,grid_size=.01)
        if q.is_empty or not q.is_valid or abs(q.area-g.area)>.025*g.area:
            raise ValueError(f'{key}: changed area {g.area:.2f} -> {q.area:.2f}')
        tris = sh.get_parts(sh.constrained_delaunay_triangles(q))
        if abs(sh.area(tris).sum()-q.area)>1.e-5:
            raise ValueError(f'{key}: triangulation failed')
        points,faces = {},[]
        for t in tris:
            a = np.rint(np.array(t.exterior.coords[:3])*100).astype('i4')
            if np.max(np.abs(a))>32767:
                raise ValueError('offset overflow')
            faces.append(tuple(points.setdefault(tuple(map(int,xy)),len(points)) for xy in a))
        yield Figure(name,g,x,y,list(points),faces)


@dataclass
class Stone:
    x: float
    y: float
    heading: float  # clockwise, from east, along long side
    width: float
    depth: float
    top: float
    kind: str
    foot: float = 0.0
    level: int = 0


class Scan:
    def __init__(self, root, name):
        if root.is_file():
            with np.load(root,allow_pickle=False) as data:
                self.x,self.y = data[name+'_centre']
                self.h = np.asarray(data[name],float)
        else:
            self.read_tiffs(root,name)
        if not np.isfinite(self.h).all() or np.max(np.abs(self.h))>70.:
            raise ValueError('Missing or invalid returns in '+name)

    def read_tiffs(self,root,name):
        import rasterio
        with rasterio.open(root/(name+'-first.tif')) as a,rasterio.open(root/(name+'-dtm.tif')) as b:
            if (a.crs!=b.crs or a.crs.to_epsg()!=27700 or a.transform!=b.transform or
                (a.transform.a,a.transform.e)!=(1.,-1.) or a.shape!=b.shape):
                raise ValueError('Expected matching 1 m BNG DSM and DTM')
            self.x,self.y = a.bounds.left+.5,a.bounds.top-.5
            self.h = np.asarray(a.read(1),float)-np.asarray(b.read(1),float)

    def peaks(self, poly, radius):
        x,y,r,t = poly.bounds
        ix = np.arange(math.floor(x-self.x-radius),math.ceil(r-self.x+radius)+1)
        iy = np.arange(math.floor(self.y-t-radius),math.ceil(self.y-y+radius)+1)
        if ix.min()<0 or iy.min()<0 or ix.max()>=self.h.shape[1] or iy.max()>=self.h.shape[0]:
            raise ValueError('Mapped object outside scan')
        X,Y = np.meshgrid(ix,iy)
        ok = sh.dwithin(poly,sh.points(X+self.x,self.y-Y),radius)
        return self.h[Y[ok],X[ok]],np.array([X[ok]+self.x,self.y-Y[ok]]).T


def archive(folder,target):
    if not folder.is_dir() or target.suffix!='.npz':
        raise ValueError('Archive requires TIFF input and a .npz output name')
    data = {'attribution': '© Environment Agency copyright and/or database right 2022. '
            'All rights reserved. Contains OS data © Crown copyright and database right 2026. '
            'Contains public sector information licensed under the Open Government Licence v3.0.'}
    for site in ('stonehenge','avebury'):
        scan = Scan(folder,site)
        data[site] = scan.h.astype('f4')
        data[site+'_centre'] = [scan.x,scan.y]
        for band in ('first','dtm'):
            data[site+'_'+band] = (folder/f'{site}-{band}.json').read_text()
    np.savez_compressed(target,**data)


def frame(poly):
    corners = np.array(poly.minimum_rotated_rectangle.exterior.coords)
    edges = np.diff(corners,axis=0)
    lengths = np.hypot(*edges.T)
    dx,dy = edges[lengths.argmax()]
    heading = (-math.atan2(dy,dx))%math.pi
    return corners[:4].mean(axis=0), heading, lengths.max(), lengths.min()


def stonehenge(survey, folder):
    scan = Scan(folder,"stonehenge")
    # Local map registration, estimated by a quarter-metre translation grid
    # against the ensemble of 1 m peaks. No displacement of terrain pages.
    shapes = {i:affinity.translate(survey.way(i),1.25,-.75) for i in STONEHENGE}
    arc = {99207724:4,99207730:2,99207732:2,99207727:2}
    inner = {99207713,99207723,99207728}
    out,levels = [],[]
    # Centre and radius fitted to the mapped outer sarsens. The four
    # three-way unions are resolved on that radius, not as stone walls.
    cx,cy,radius = 412246.33,142194.49,15.47
    levels.append((cx,cy))
    peaks = [scan.peaks(shapes[i],.6)[0].max() for i in arc]
    if not all(4.2<h<5.2 for h in peaks):
        raise ValueError('Review outer lintel heights')
    top = np.median(peaks)
    foot = top-.86
    for way,count in arc.items():
        poly = shapes[way]
        x,y = np.asarray(poly.exterior.coords).T
        bearings = np.unwrap(np.arctan2(x-cx,y-cy))
        mid = .5*(bearings.min()+bearings.max())
        step = math.pi/15
        for j in range(count):
            a = mid+(j-.5*(count-1))*step
            out.append(Stone(cx+radius*math.sin(a),cy+radius*math.cos(a),
                             a,2.12+.08*(j%2),1.37,foot+.1,"Cut",0,1))
            if j+1<count:
                b = a+step*.5
                arm = radius*math.cos(.5*step)
                out.append(Stone(cx+arm*math.sin(b),cy+arm*math.cos(b),
                                 b,2*radius*math.sin(step*.5)+.18,1.20,top,"Lintel",foot,1))

    for way,g in shapes.items():
        if way in arc:
            continue
        pos,angle,width,depth = frame(g)
        z,_ = scan.peaks(g,1.25 if way in (377365047,377367000) else .55)
        height = float(z.max(initial=0))
        if way in inner:
            if not 5.65<height<7:
                raise ValueError('Review inner lintel heights')
            levels.append(pos)
            group = len(levels)
            bottom = height-1.04
            length = width*.89
            offset = .25*(length+.36)
            direction = np.array([math.cos(angle),-math.sin(angle)])
            for sign in (-1.,1.):
                x,y = pos+direction*offset*sign
                out.append(Stone(x,y,angle,length-2*offset,1.60,bottom+.1,"Cut",0,group))
            out.append(Stone(*pos,angle,length+.16,1.50,height,"Lintel",bottom,group))
            continue
        if height<.22:
            continue
        if way in (99207718,99207745):
            kind = "Tenon"  # solitary inner uprights
            width,depth = width*.89,depth*.82
        elif height>2.45 and width>1.7 and way!=133262440:
            kind = "Cut"
            angle = math.atan2(pos[0]-cx,pos[1]-cy)
            width,depth = width*.88,min(1.55,depth*.77)
        elif way==133262440:
            kind = "Sarsen"  # Heel Stone
            width,depth = width*.92,depth*.9
        else:
            kind = "Low" if height<1.45 and width>=2.25 else "Small"
            width,depth = width*.94,depth*.88
        out.append(Stone(*pos,angle,width,depth,height,kind))
    if len([s for s in out if s.kind=='Lintel'])!=9:
        raise ValueError('Unexpected number of lintels')
    return out,levels


def avebury(survey, folder):
    scan = Scan(folder,"avebury")
    stones = []
    for way in AVEBURY:
        g = affinity.translate(survey.way(way),-.50,.75)
        z,coords = scan.peaks(g,1.05)
        h = z.max(initial=0)
        # Keep only returns supported by an actual rise at the mapped site.
        # Reject tall neighbouring trees and unresolved low marker outlines.
        if h<.45 or h>5.25:
            continue
        pos,angle,width,depth = frame(g)
        evidence = coords[z>=max(.4,.35*h)]
        # In some aerial footprints grass/shadow exaggerates the stone's
        # width. Limit this with the spatial support of the first returns.
        centre = np.mean(evidence,axis=0)
        pos += np.clip(centre-pos,-1.5,1.5)*.58
        c,s = math.cos(angle),math.sin(angle)
        along,across = np.ptp((evidence-centre) @ np.array([[c,s],[-s,c]]),axis=0)
        width = min(width*.92,max(1.4,along+1.45))
        depth = min(depth*.81,max(1.1,across+1.1))
        kind = 'Sarsen' if h>1.1 else 'Low'
        stones.append(Stone(*pos,angle,width,depth,h,kind))
    return stones


def lines(items, width=115):
    row = '    '
    for item in items:
        if len(row)+len(item)>width:
            yield row
            row = '    '
        row += item
    if row.strip():
        yield row


def emit(marks, henge, ring, levels, survey):
    tables,points,faces = [],[],[]
    tables.append('inline constexpr Mark marks[]={')
    for j,m in enumerate(marks):
        cover = 'Paving' if j==len(marks)-2 else 'Grass' if j==len(marks)-1 else 'Chalk'
        tables.append(f'    {{{m.x},{m.y},{len(points)},{len(faces)},{len(m.faces)},{cover}}}, // {m.name}')
        points.extend(f'{x},{y},' for x,y in m.points)
        faces.extend(f'{a},{b},{c},' for a,b,c in m.faces)
    if max(len(points),len(faces))>=65536:
        raise ValueError('16 bit index overflow')
    tables.extend(['};','inline constexpr int16_t xy[]={',*lines(points),'};',
                   'inline constexpr uint16_t indices[]={',*lines(faces),'};',
                   'inline constexpr V levels[]={'])
    for x,y in levels:
        tables.append(f'    {{{x-502000:.2f},{y-108000:.2f},0}},')
    tables.append('};')
    rail = []
    for way in ROPES:
        for i,(x,y) in enumerate(survey.lines[way].coords):
            rail.append(f'{{{round((x-412246)*100)},{round((y-142194)*100)},{int(i==0)}}},')
    tables.extend(['inline constexpr Tie fence[]={',*lines(rail),'};'])
    for site,stones in [('stonehenge',henge),('avebury',ring)]:
        tables.append(f'inline constexpr Block {site}[]={{')
        for s in stones:
            values = [s.x,s.y,math.degrees(s.heading)*.1,s.width,s.depth,s.foot,s.top]
            values = [round(v*100) for v in values]
            if max(map(abs,values[2:]))>=32767 or not values[6]>values[5]>=0:
                raise ValueError(str(s))
            values = ','.join(map(str,values))
            tables.append(f'    {{{values},{s.level},{s.kind}}},')
        tables.append('};')
    source = Path(__file__).with_name('landmarks.hpp.in').read_text()
    return source.replace('/* DATA */','\n'.join(tables))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('selection',type=Path,help='OSM selection JSON from selection.py')
    parser.add_argument('scans',type=Path,help='Elevation archive (.npz) or directory with DTM and DSM files')
    parser.add_argument('out',type=Path,help='XCLandmarks.hpp')
    parser.add_argument('--archive',type=Path,help='Save an offline .npz of first returns minus terrain')
    args = parser.parse_args()
    if args.archive:
        archive(args.scans,args.archive)
    survey = Survey(args.selection)
    marks = list(figures(survey))
    henge,levels = stonehenge(survey,args.scans)
    ring = avebury(survey,args.scans)
    generated = emit(marks,henge,ring,levels,survey)
    args.out.write_text(generated)
    print(f'{len(marks)-2} figures, {sum(m.shape.area for m in marks[:-2]):.0f} square metres of pale surfaces, 2 path surfaces')
    print(f'{len(henge)} Stonehenge pieces, {len(ring)} at Avebury, {len(generated)} header characters')


if __name__=='__main__':
    main()
