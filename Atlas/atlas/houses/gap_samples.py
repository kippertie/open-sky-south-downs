"""Small numeric debug sample for individual urban courtyards."""
from .frontage import *
from .passages import gaps
def examine(task):
    (x,y),examples=task
    a=list(view(x,y,ROOT/'stage/Houses'))
    pts=sh.STRtree(sh.polygons([p.corners()for p in a]))
    land=Surface(x,y)
    lines=[]
    for e,n in examples:
        items=pts.query(sh.Point(e,n),predicate='dwithin',distance=1.3)
        for k in items:
            t=a[k];x,y,r=t.x,t.y,t.angle
            c,s=cos(r),sin(r)
            info=[]
            for side in range(1):
                length,width=t.l,t.w
                u=np.linspace(-.5*length,.5*length,int(round(length/.47)))[:,None]
                v=np.linspace(-.41,.41,13)*width
                X=x+c*u-s*v-land.x;Y=y+s*u+c*v-land.y
                h=land.grid[Y.astype('i4'),X.astype('i4')]
                st=''.join(str(min(9,round(float(t)/5)))for t in np.median(h,axis=1))
                count=''.join(str(min(9,round(t*.75)))for t in np.sum((h>0)&(h<10),axis=1))
                info.extend([st,count])
                for f in h[:,::2].T:info.append(''.join('.' if z<10 else 'x' if z<16 else 'O' if z<24 else '@' for z in f[::2]))
            lines.append(f'{e} {n} {t.l:.1f} {t.w:.1f} {t.flags} {t.use} {gaps(t,land)}'+'\n'+'\n'.join(info))
    return '\n'.join(lines)
if __name__=='__main__':
    reports=json.loads((ROOT/'logs/after.json').read_bytes())
    batch=defaultdict(list)
    for k,v in reports.items():
        for r in v['now']['examples']:
            if r['gap']>=1.5:batch[cell(*r['cut'])].append(r['cut'])
    with ProcessPoolExecutor(3) as pool:
        print('\n'.join(pool.map(examine,batch.items())))
