"""Cross-check fitted gables against individual building type tags.
A mapping inconsistency can also be attached garages sharing a boundary.
"""
from .rowscan import *
from .masses import *
from collections import Counter
def scan(file):
    x,y,p,q=plans(file)
    n=len(q)
    if n<2 or not (q['f13']==5).any():return Counter(),[]
    r=q['f2']*.0001;l=q['f3']*.01;w=q['f4']*.01;flags=q['f6'];k=q['f13']
    d=np.column_stack([np.cos(r),np.sin(r)])
    ends=np.vstack([p-.5*l[:,None]*d,p+.5*l[:,None]*d])
    # Anchor on the specifically tagged detached house. Include the
    # apparent clearance to its neighbour under both eaves.
    sel=np.flatnonzero(np.tile(k==5,2))
    # A coincident pair with exactly zero distance matters too.
    test=cKDTree(ends[sel]).sparse_distance_matrix(cKDTree(ends),3.9,output_type='coo_matrix')
    a,b=sel[test.row],test.col
    i,j=a%n,b%n
    f=d[i]*np.where(a<n,-1,1)[:,None]
    g=d[j]*np.where(b<n,-1,1)[:,None]
    axis=f-g;axis/=np.maximum(.1,np.linalg.norm(axis,axis=1))[:,None]
    diff=ends[b]-ends[a]
    along=(diff*axis).sum(1)
    across=np.abs((diff*np.column_stack([-axis[:,1],axis[:,0]])).sum(1))
    yes=(i!=j)&((f*g).sum(1)<-.985)&(along>-.88)&(along<1.46)&(across<.412*np.minimum(w[i],w[j]))
    yes&=(k[j]!=5)|(a<b)
    given=((flags[i]&np.where(a<n,LEFT,RIGHT))!=0)&((flags[j]&np.where(b<n,LEFT,RIGHT))!=0)
    physical=along<=np.where(given,.15,.39)
    joint=((flags[i]&flags[j])&LINKED)>0
    book=Counter();cases=[]
    for at in np.flatnonzero(yes):
        u=i[at];v=j[at]
        state='join'if physical[at]else 'alley'
        tag='linked' if joint[at]and given[at]else 'inferred' if given[at]else 'free'
        who='both' if k[v]==5 else 'semi' if k[v]in(6,7) else 'neighbour'
        book[f'{state}.{who}.{tag}']+=1
        if not physical[at]:continue
        mid=(ends[a[at]]+ends[b[at]])*.5
        cases.append(dict(tile=file.stem,d=who+'_'+tag,touching=True,x=round(float(mid[0]),2),y=round(float(mid[1]),2),
                         span=round(float(along[at]),3),lengths=[round(float(l[u]),2),round(float(l[v]),2)],
                         kinds=[int(k[u]),int(k[v])],flags=[int(flags[u]),int(flags[v])]))
    return book,cases
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--trial',action='store_true')
    p.add_argument('--name',default='tags')
    a=p.parse_args()
    folder=ROOT/('stage' if a.trial else 'pack')/'Houses'
    total=Counter();examples=[]
    with ProcessPoolExecutor(3)as workers:
        for counts,items in workers.map(scan,sorted(folder.glob('*.roof')),chunksize=5):
            total.update(counts);examples.extend(items)
    for k,n in sorted(total.items()):print(k,n)
    write(ROOT/'logs'/(a.name+'.json'),json.dumps(dict(counts=total,examples=examples)).encode())
if __name__=='__main__':main()
