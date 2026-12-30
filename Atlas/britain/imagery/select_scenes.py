import numpy as np,json,sys,collections,pyproj
from pathlib import Path
cache,prior,heights,output=map(Path,sys.argv[1:])
old={f.name.split('-')[0] for loc in ['raw','overview'] for f in (prior/loc).glob('*-TCI.tif')}
dem=np.load(heights,mmap_mode='r')
j,i=np.where(dem[::20,::20]>.1)
x,y=pyproj.Transformer.from_crs(27700,4326,always_xy=True).transform(25+1000*i,25+1000*j)
groups=collections.defaultdict(list)
for path in sorted(cache.glob('20??.json')):
 for name,(w,s,e,n),cloud,blank in json.loads(path.read_text()):
    tile=name[4:9]
    if blank>65:continue
    groups[tile].append((name,cloud,blank,[w,s,e,n]))
choices=[]
for tile,items in sorted(groups.items()):
    best=max(items,key=lambda t:(t[3][2]-t[3][0])*(t[3][3]-t[3][1]))
    w,s,e,n=best[3]
    amount=np.sum((x>=w)&(x<=e)&(y>=s)&(y<=n))
    if amount<10:continue
    def score(a):
        name,cloud,blank,bbox=a
        day=int(name[14:16])*30+int(name[16:18])
        return cloud+blank*.1+abs(231-day)*.042-(1.2 if name in old else 0)
    opts=sorted(items,key=score);selected=[]
    for opt in opts:
        name=opt[0]
        if name[10:18] in [k[10:18] for k in selected]:continue
        selected.append(name)
        if len(selected)==(2 if amount<200 or len([k for k in old if tile in k])>=3 else 3):break
    print(tile,amount,*selected)
    for ix,name in enumerate(selected):
        choices.append((ix,-amount,name))
input_names=[a[2] for a in sorted(choices)]
print('all',len(input_names),'cached',len(old.intersection(input_names)))
output.write_text('\n'.join(name for name in input_names if name not in old)+'\n')
