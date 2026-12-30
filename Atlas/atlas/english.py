"""Create a prioritized, resumable English 5 m sample queue. Source ONS country boundary in BNG."""
import json, shapely as sh, numpy as np,sys,os
from pathlib import Path
def country(file,name):
    return sh.from_geojson(json.dumps(next(f['geometry'] for f in json.load(open(file))['features'] if f['properties']['CTRY24NM']==name)))
def squares():
    return [(x,y) for x in range(100000,688000,12000) for y in range(-4200,975000,12000)]
def main():
    inp=Path(sys.argv[1]); out=Path(sys.argv[2])
    england=country(inp,'England');sh.prepare(england)
    known=set(map(tuple,json.loads(Path("region.json").read_text())))
    hot=sh.MultiPoint([(1000*x,1000*y) for x,y in [(429,86),(450,81),(461,81),(376,80),(394,84),(364,80),(341,92),(326,93),(313,95),(408,82),(595,151),(600,146),(386,208),(399,232),(382,192),(397,216),(354,392),(459,483),(407,383),(418,381),(375,321),(402,351),(460,470),(450,453),(345,290),(325,547),(414,544),(376,515),(333,507),(368,142),(397,468),(512,256),(465,285),(543,263),(522,296),(494,413),(261,102),(182,56),(287,88),(208,72),(288,125),(475,189),(351,165),(255,124),(420,345),(377,125),(454,286),(440,389),(481,322),(486,246)]])
    cand=[]
    for x,y in squares():
        if (x,y) in known:continue
        for u in [x,x+6000]:
            for v in [y,y+6000]:
                if sh.intersects(england,sh.box(u-80,v-80,u+6080,v+6080)):
                    cand.append((int(hot.distance(sh.Point(x+6000,y+6000))),x,y,u,v))
    cand.sort()
    out.write_text(''.join('%s,%s\n'%(u,v) for *_,u,v in cand))
    print(len(cand),'English panels',len({(x,y)for _,x,y,_,_ in cand}),'12 km squares')
if __name__=='__main__':main()
