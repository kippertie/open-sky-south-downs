"""Reproduce all three in-game tours and validate the actual Metal output.

The inspection binary uses the simulator's camera commands, checks both
ends of a pass, then captures its midpoint. No airspace or log is loaded.
Use a private, empty output directory per run so an old capture can
never hide a missing one.
"""
import argparse,csv,re,subprocess,sys,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def cameras():
    have=set()
    for key,script,minimum in [('low','XCInspection',92),('ridge','AtlasFlights',22)]:
        path=ROOT/'sky/src'/(script+'.hpp')
        rows=re.findall(r'^\s*\{(".*")\s*,([^{}]+)\},\s*$',path.read_text(),re.M)
        if len(rows)!=minimum:raise ValueError((path,len(rows)))
        for j,(labels,nums)in enumerate(rows):
            name,caption=next(csv.reader([labels]))
            if not re.fullmatch(r'[a-zA-Z0-9_-]+',name) or name in have:raise ValueError(name)
            have.add(name)
            v=nums.split(',')
            if len(v)==6:v+=['0','12']
            if len(v)!=8:raise ValueError((name,v))
            yield dict(tour='britain' if key=='low'and j>=76 else key,key=name,
                       caption=caption,params=[float(s) for s in v])
def manifest(rows,width=1496):
    for camera in rows:
        a=camera['params']
        yield ' '.join([camera['key'],*('%g'%v if abs(v)<1000 else str(v)for v in a[:6]),
                        str(width),str(int(a[6])),str(a[7]),'T'])+'\n'
def review(rows,folder,width):
    import numpy as np
    stats={}
    for row in rows:
        name=row['key']
        f=folder/(name+'.ppm')
        with f.open('rb')as p:
            if p.readline()!=b'P6\n' or list(map(int,p.readline().split()))!=[width,width*9//16] or p.readline()!=b'255\n':
                raise ValueError('Invalid capture '+name)
            im=np.fromfile(p,dtype='u1').reshape(width*9//16,width,3)
        grey=im.astype('f4').mean(axis=2)
        stats[name]=dict(mean=round(float(grey.mean()),3),rms=round(float(grey.std()),3),
            ground=round(float(grey[width*9//32:].std()),3),
            clip=round(float(((grey<1)|(grey>254)).mean()),6))
        if grey.std()<4 or stats[name]['ground']<3 or stats[name]['clip']>.12:raise ValueError((name,stats[name]))
    return stats
def main():
    p=argparse.ArgumentParser()
    p.add_argument('directory',type=Path)
    p.add_argument('--tour',choices=('britain','low','ridge','all'),default='all')
    p.add_argument('--resources',type=Path)
    p.add_argument('--width',type=int,default=1496)
    p.add_argument('--readback',action='store_true')
    a=p.parse_args()
    if not 360<=a.width<=4096:raise ValueError(a.width)
    rows=[c for c in cameras()if a.tour in ('all',c['tour'])]
    folder=a.directory
    if not a.readback:
        folder.mkdir(parents=True,exist_ok=True)
        if list(folder.glob('*.ppm')):raise ValueError('Choose an empty folder')
        shots=folder/'cameras.txt'
        shots.write_text(''.join(manifest(rows,a.width)))
        if not a.resources:return
        subprocess.run([sys.executable,ROOT/'sky/Tools/Inspect.py',a.resources,shots,folder],check=True)
    checks=review(rows,folder,a.width)
    (folder/'verified.json').write_text(json.dumps(checks,indent=2))
    print('Verified',len(checks),'tour views')
if __name__=='__main__':main()
