"""Determine where cultivation should give way to a gliding field.

A mapped runway through one compact agricultural field is evidence of use
of the open ground, not a measurement of runway width. Note whether that
inference is needed at each strip. Use mapped runway dimensions separately.
"""
from . import read
from .. import landuse
import shapely as sh
import numpy as np
from dataclasses import dataclass

def context(x,y,db,pad=214):
    return combine(read(x-pad,y-pad,x+12000+pad,y+12000+pad),db)

def combine(records,db):
    t={k:list(items)for k,items in records.items()}
    t.update(green=[],restore=[],safety=[],runway_area=[],axes=[],register={})
    # The 10 m land-use reference often labels an entire grass airfield as
    # one unspecific agricultural parcel. Only use this inference if one
    # compact field contains a substantial part of an active grass strip.
    g=[]
    for k in (31,32,33,50):
        if k not in db:continue
        g.extend(db[k][0])
    geom=sh.STRtree(g)
    t['restore'].extend(sh.buffer(t['disputed'],3.,quad_segs=2))
    t['green'].extend(t['restore'])
    for r in t['strips']:
        line=r['axis'];width=r['width_m'];kind=r['kind'];p=r['geometry']
        t['register'][r['uid']]=r
        if p is not None:
            t['axes'].append(line)
            t['runway_area'].append(p)
        if kind in ('tarmac','concrete','gravel')and width and width<22.5:
            # Old default 24 m runway assumptions remain visible at the
            # sides of a true, much narrower strip unless removed first.
            t['restore'].append(line.buffer(14.4,quad_segs=3))
        if kind!='grass':continue
        t['safety'].append((p if p is not None else line).buffer(5.0,quad_segs=2))
        if line.length<140:continue
        for i in geom.query(line,predicate='intersects'):
            f=geom.geometries[i]
            if not 4100<f.area<min(1020000,line.length*1050):continue
            inside=f.intersection(line).length
            if inside<max(124,.50*line.length)or f.area>inside*815:continue
            if f.length**2>88*f.area:continue
            shaped=f.simplify(6.8,preserve_topology=True)
            # A radial buffer here leaves a circular crop line across
            # Feshiebridge. For compact parcels use the physical boundary.
            # Leave very broad fields alone outside the mapped grass.
            if f.area>inside*470 and f.area>185000:continue
            t['green'].extend(sh.get_parts(shaped))
    return t
def controls(db,t,usage=None):
    # Layer masks for the final ground and height tile conversions.
    charts={k:[]for k in ('green','grass','hard','restore','runway','structure','forest','safety','yard','port','rail','paved','pond','road','shore','breaker','rock')}
    charts['green'].extend(t['green'])
    charts['green'].extend(t['airfield'])
    # Active gliding-field perimeters are selected by proximity to a
    # recorded runway or a disputed apron. Broad unrelated airport
    # polygons may contain active farms, so retain these as they were.
    nearby=t['axes']+t['disputed']
    if nearby:
        tree=sh.STRtree(nearby)
        for g in db.get(40,([],))[0]:
            if 12000<g.area<4100000 and len(tree.query(g,predicate='intersects')):charts['green'].append(g)
    charts['grass'].extend(t['grass'])
    charts['restore'].extend(t['restore'])
    charts['safety'].extend(t['safety'])
    for k in ('tarmac','concrete'):charts['hard'].extend(t[k])
    for r in t['strips']:
        if r['geometry'] is not None and r['kind'] in ('tarmac','concrete'):
            charts['runway'].append(r['geometry'])
    if usage is not None:
        for key,names in [('yard',('industrial','storage','commercial','retail','farmyard')),
                          ('port',('port',)),('rail',('railway',)),('paved',('paved','road','parking','taxiway')),
                          ('forest',('woodland','scrub','orchard','park','garden')),
                          ('pond',('water',)),('shore',('beach','shingle','sand')),('rock',('bare_rock',))]:
            for s in names:charts[key].extend(usage.get(s,[]))
    # Preserve roads, hard taxiways and rail that cross the old generic
    # apron or a too-wide centreline. Never extend surface into the water.
    if charts['restore']:
        near=sh.STRtree(charts['restore'])
        for k,half in enumerate((0,5.9,4.95,4.3,3.55,3.15,2.82,2.95,1.98,1.54,1.7,1.27,.9,.81,1.13,.78,1.85,3.3,3.2,2.95,0,6.)):
            if not half or k not in db:continue
            g,ids,flags,w=db[k]
            bounded=near.query(g)[0]
            keep=np.unique(bounded[(flags[bounded]&(66 if k==21 else 2))==0])
            if not len(keep):continue
            wide=np.where((w[keep]>.3)&(w[keep]<100),np.clip(w[keep]*.5,.45*half,3*half),half)
            charts['road'].extend(sh.buffer(g[keep],wide,quad_segs=2))
        for k in (42,44,75):
            if k not in db:continue
            surface=db[k][0]
            if k==75:surface=sh.buffer(surface[near.query(surface)[0]],1.52,quad_segs=2)
            charts['road'].extend(surface)
    for slot,key in [(70,'forest'),(71,'structure'),(72,'structure'),(73,'pond'),(46,'pond'),(44,'paved')]:
        if slot in db:charts[key].extend(db[slot][0])
    # A tidal polygon need not overlap a beach polygon. Supply both so
    # the near-field bank sampler can distinguish tides from fresh water.
    for i in (78,79):
        if i in db:charts['breaker'].extend(db[i][0])
    if 49 in db:charts['rock'].extend(db[49][0])
    if 27 in db:charts['rock'].extend(sh.buffer(db[27][0],3.3,quad_segs=1))
    return {k:sh.STRtree(v)for k,v in charts.items()if len(v)}
