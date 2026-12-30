"""Point features from Geofabrik OpenStreetMap extracts. © OpenStreetMap contributors, ODbL."""
from pathlib import Path
import osmium,csv,sys,numpy as np,pyproj,json,time
from concurrent.futures import ProcessPoolExecutor
from collections import Counter
nodes={'highway':{'street_lamp':1,'bus_stop':2,'traffic_signals':3,'crossing':4,'mini_roundabout':5,'give_way':6,'stop':7,'speed_camera':8},
       'amenity':{'post_box':9},'railway':{'level_crossing':10},'traffic_calming':{'island':11,'hump':12,'table':12}}
def gather(f):
    items=[]
    filt=osmium.filter.TagFilter(*[(k,s) for k,v in nodes.items() for s in v])
    for node in osmium.FileProcessor(str(f),osmium.osm.NODE).with_filter(filt):
        for k,v in nodes.items():
            key=v.get(node.tags.get(k))
            if not key:continue
            if key==4:
                if node.tags.get('crossing') in ('unmarked','no','uncontrolled') and node.tags.get('crossing:markings')!='zebra':continue
                if node.tags.get('crossing')=='traffic_signals':key=3
                elif node.tags.get('crossing')!='zebra' and node.tags.get('crossing:markings')!='zebra' and node.tags.get('crossing_ref')!='zebra':continue
            items.append([node.id,node.location.lon,node.location.lat,key]);break
    print(f.name,len(items),flush=True)
    return items
if __name__=='__main__':
    directory=Path(sys.argv[1]);blocks=Path(sys.argv[2]);priority=Path(sys.argv[3]);output=Path(sys.argv[4])
    selected={((int(r['e'])-460000)//12000*12000+460000,(int(r['n'])-91800)//12000*12000+91800) for r in csv.DictReader(priority.open())}
    files=sorted(directory/(p.name[4:]+'.osm.pbf') for p in blocks.glob('osm_*') if any((p/f'{x}_{y}.z').exists() for x,y in selected))
    items={}
    with ProcessPoolExecutor(3) as pool:
        for batch in pool.map(gather,files):
            for ident,x,y,c in batch:items[ident]=(x,y,c)
    rows=np.array(list(items.values()))
    t=pyproj.Transformer.from_crs(4326,27700,always_xy=True)
    rows[:,0],rows[:,1]=t.transform(rows[:,0],rows[:,1])
    print(Counter(rows[:,2]))
    np.save(output,rows)
