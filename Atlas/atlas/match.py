"""Associate sites with surveyed aerodrome footprints. Club inputs are planning hints only."""
import os,shapely as sh,pyproj,json,math,collections
from pathlib import Path
from shapely.geometry import Point
def facilities(data):
    for k,(t,g) in data.items():
        if t.get('abandoned')=='yes'or t.get('disused')=='yes':continue
        if t['aeroway'] in ('aerodrome','airstrip'):
            yield k,t,sh.from_geojson(g)
def match():
    f=Path('cache/sites')
    data=json.load(open(f/'osm.json'))
    fields=list(facilities(data));tree=sh.STRtree([g for k,t,g in fields])
    conv=pyproj.Transformer.from_crs(4326,27700,always_xy=True)
    found={}
    entries={r['LPCode']:r for r in json.load(open('cache/launch.json'))}
    for r in json.load(open('cache/launch.json')):
        if r.get('Deleted') or not r.get('Site') or not r['Latitude'] or not 49.8<r['Latitude']<59: continue
        # The public directory currently transposes the location of Ridgewell
        # (37) and Wormingford (38). Match the OSM aerodromes by site.
        k=r['LPCode'];pos=entries[{37:38,38:37}.get(k,k)]
        x,y=conv.transform(pos['Longitude'],pos['Latitude'])
        if not (100000<x<670000 and 3000<y<990000): continue
        p=Point(x,y)
        near=tree.query(p,predicate='dwithin',distance=2100)
        def rank(i):
            g=fields[i][2];t=fields[i][1]
            return g.distance(p)+.15*g.centroid.distance(p)-120*int(g.area>4500)-130*int(t.get('gliding')=='yes')
        k,t,g=min((fields[i]for i in near),key=lambda item:rank(fields.index(item)))if len(near) else (None,{},p)
        if any((k and k==j['osm'])or p.distance(Point(j['bn']))<600 for j in found.values()):continue
        label=t.get('name',r['Site'])
        print(r['LPCode'],r['Site'],'=>',k or '?',label,int(p.distance(g.centroid)),round(g.area/10000,1),'ha',int(g.centroid.x),int(g.centroid.y))
        found[r['Site']]=dict(bn=list(g.centroid.coords[0]),osm=k,label=label,code=r['LPCode'])
    (f/'matches.json').write_text(json.dumps(found,indent=1))
    print('OSM gliding:')
    for k,t,g in fields:
        if ('gliding' in t.get('sport','') or t.get('gliding')=='yes'or 'glid' in t.get('name','').lower())and k not in {j['osm'] for j in found.values()}:
            print(k,t.get('name'),int(g.centroid.x),int(g.centroid.y))
if __name__=='__main__':match()
