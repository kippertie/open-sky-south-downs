"""Offline integrity checks. Optional argument is a directory of original council data."""
import collections,hashlib,json,math,sys
from pathlib import Path
base=Path(__file__).resolve().parent
manifest=json.loads((base/'ways.sources').read_text())
credits=(base.parents[1]/'sky/Notices/Rights of way.txt').read_text()
if len(sys.argv)>1:
    originals=Path(sys.argv[1])
    assert sorted(p.name for p in originals.glob('??[1-4].json'))==sorted(manifest)
assert len(manifest)==20
for name,(digest,statement) in manifest.items():
    assert 'Open Government Licence' in statement and statement in credits
    assert f'https://www.rowmaps.com/jsons/{name[:2]}/mutated{name[2:]}' in credits
    if len(sys.argv)>1:
        raw=(originals/name).read_bytes()
        assert hashlib.sha256(raw).hexdigest()==digest,name
        assert json.loads(raw)['features'][0]['properties']['Attribution']==statement
length=collections.Counter()
rows=json.loads((base/'ways.geojson').read_text())['features']
assert len(rows)==10873
for f in rows:
    code=f['properties']['source']
    assert code+'.json' in manifest and f['properties']['faint']
    points=f['geometry']['coordinates']
    assert len(points)>1 and all(244000<=x<=640000 and 79800<=y<=427800 for x,y in points)
    length[code]+=sum(math.dist(a,b) for a,b in zip(points,points[1:]))
assert len({s[:2] for s in length})==7 and abs(sum(length.values())-2491160)<30
print(len(rows),'sections',round(sum(length.values())/1000,2),'km')
print({k:round(v/1000,2) for k,v in sorted(length.items())})
