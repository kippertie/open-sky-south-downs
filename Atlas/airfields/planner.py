"""Build simulator position lists from the OSM aeroway survey. EN metres relative to flight origin."""
from pathlib import Path
import json,collections,shapely as sh,math,numpy as np,re
work=Path(__file__).resolve().parents[1]
area=sh.union_all([sh.box(x,y,x+12000,y+12000) for x,y in json.loads((work/'extent.json').read_text())])
extra=area.difference(sh.union_all([sh.box(460000,91800,568000,132000),sh.box(460000,132000,488800,152400)]))
data=json.load(open(work/'airfields/records.json'))
places={}; details=[];paint=[];seen={}
strips=[];importance={}
for t,wkb in data.values():
    if t['aeroway']!='runway':continue
    g=sh.from_geojson(wkb)
    if g.geom_type=='LineString' and not g.is_ring and 330<=g.length<=4300:
        strips.append(g)
lookup=sh.STRtree(strips)
for key,(t,wkb) in data.items():
    if t.get('abandoned')=='yes' or t.get('disused')=='yes':continue
    g=sh.from_geojson(wkb);p=g.centroid;x=p.x-502000;y=p.y-108000
    if not extra.contains(p):continue
    k=t['aeroway']
    if k in ('airstrip','aerodrome') and 'name' in t:
        name=' '.join(t['name'].split()).strip()
        if len(name.encode())>=96 or not name:continue
        if name in places and math.dist(places[name][:2],(x,y))<2500:continue
        position=g if g.geom_type=='Polygon' else p
        candidates=[strips[k] for k in lookup.query(position,predicate='dwithin',distance=100. if g.geom_type=='Polygon' else 550.)]
        heading=-1
        if candidates:
            centre=max(candidates,key=lambda q:q.length)
            heading=round(math.degrees(math.atan2(*(np.array(centre.coords[-1])-centre.coords[0])))%180,1)
        gliding=t.get('sport')=='gliding' or t.get('gliding')=='yes' or any(word in name.lower() for word in ('gliding','gransden lodge','aston down','rivar hill','bicester aerodrome','husbands bosworth','shobdon','saltby','upavon','keevil'))
        importance[name]=(heading,1 if gliding else 2 if t.get('icao') else 3)
        places[name]=(round(x),round(y),t.get('icao','') or t.get('iata',''))
    if k=='windsock' and g.geom_type=='Point' and not any(math.dist((x,y),q)<4 for q in seen):
        details.append((0,round(x,2),round(y,2),0,0,0,0));seen[x,y]=True
    if k!='runway' or g.geom_type!='LineString' or g.is_ring or not extra.contains(g.buffer(75)):continue
    if g.length<340 or g.length>4200 or t.get('markings')=='no':continue
    surface=t.get('surface','')
    if surface not in ('asphalt','paved','concrete','grass'):continue
    a,b=map(np.array,(g.coords[0],g.coords[-1]))
    if g.length>math.dist(a,b)*1.001:continue
    try:width=float(t.get('width','').lower().split('m')[0])
    except ValueError:width=24 if surface!='grass' else 22
    if not 8<width<76:continue
    if surface=='grass' and 'ref' not in t:continue
    if any(g.hausdorff_distance(q)<8 for q in paint):continue
    paint.append(g)
    ref=re.match(r'^([0-3]?[0-9])[RLC]?[/\\-]([0-3]?[0-9])',t.get('ref','').strip(),re.I)
    number=0
    if ref and (int(ref[1])-int(ref[2]))%36==18:
        az=math.degrees(math.atan2(*(b-a)))%360
        n=min((int(ref[1]),int(ref[2])),key=lambda n:abs((az-10*n+180)%360-180))
        if 1<=n<=36 and abs((az-10*n+180)%360-180)<12:number=n
    details.append((1 if surface=='grass' else 2,*(round(v,2) for v in np.r_[a,b]-[502000,108000]*2),round(width,2),number))
out=work/'pack/XC'
with (out/'Aerodromes.tsv').open('w') as f:
    for name,(x,y,code) in sorted(places.items()):print(x,y,name,code if re.fullmatch('[A-Z0-9]{3,6}',code) else '',*importance[name],file=f,sep='\t')
with (out/'Airfields.tsv').open('w') as f:
    for row in sorted(details):print(*row,file=f,sep='\t')
print(len(places),'named',collections.Counter(row[0] for row in details),sum(q[-1]>0 for q in details),'with numbers')
