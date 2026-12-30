"""Check geospatial context for long residential-looking alignments.
Report whole inspectable samples as well as named examples. Never infer
use solely from the centre of a row in the actual building pass.
"""
from .linear import *
from atlas import landuse
import shapely as sh
from collections import Counter,defaultdict
import sys
def sample(task):
    tag,items=task
    x,y=map(int,tag.split('_'))
    query=landuse.read(x-30,y-30,x+12030,y+12030)
    mid=sh.points([[i['x'],i['y']]for i in items])
    labels=np.empty(len(mid),object)
    labels[:]='other'
    for k in ['farmland','construction','camping','airfield','retail','farmyard','commercial','industrial','residential']:
        if k not in query:continue
        i,_=sh.STRtree(query[k]).query(mid,predicate='intersects')
        labels[i]=k
    return [(i['num'],k)for i,k in zip(items,labels)]
def main(name='linesH'):
    data=json.loads((ROOT/'logs'/(name+'.json')).read_bytes())['examples']
    jobs=defaultdict(list)
    for i,e in enumerate(data):
        if e['kind']or e['mapped'] or e['density']>=33 or e['span']<28 or e['width']<5:continue
        jobs[e['tile']].append(dict(num=i,**e))
    sets=defaultdict(Counter);tags={}
    with ProcessPoolExecutor(3)as pool:
        for items in pool.map(sample,jobs.items(),chunksize=2):
            for i,k in items:
                d=data[i];tags[i]=k
                sets['all'][k]+=1
                if d['width']>11 and d['span']>=50:sets['deep'][k]+=1
                if d['width']>13 and d['span']>=65:sets['verydeep'][k]+=1
                if d['width']<9.3:sets['thin'][k]+=1
                if d['count']>=6:sets['long'][k]+=1
    for label,c in sets.items():print(label,sum(c.values()),c)
    write(ROOT/'logs'/(name+'_context.json'),json.dumps(dict(summary=sets,labels=tags),separators=(',',':')).encode())
if __name__=='__main__':main(*(sys.argv[1:]))
