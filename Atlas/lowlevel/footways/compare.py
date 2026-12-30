"""Compare the original core inventory and the new page-local OSM records."""
import argparse
from pathlib import Path
import struct
import numpy as np


def south_downs(root):
    # The full Ridge.bin counts foot, bridle and track geometry. GroundEdges
    # stores extra surface *tags*. Adding those lengths would count ways twice.
    blob = (root/'Ridge.bin').read_bytes()
    magic, count, _ = struct.unpack_from('<8sII',blob)
    assert magic == b'RDGE2601'
    offset = 16
    length = 0.
    for _ in range(count):
        kind, _, _, n = struct.unpack_from('<BBHH',blob,offset)
        offset += 6
        if kind in (5,6,7):
            xy = np.frombuffer(blob,'<u4',2*n,offset).reshape(-1,2).astype(float)
            length += np.linalg.norm(np.diff(xy,axis=0),axis=1).sum()
        offset += 8*n
    models = np.loadtxt(root/'TrailDetails.txt',skiprows=1,usecols=(0,),dtype=int)
    return length*1.e-5,np.bincount(models,minlength=6)[1:6]


def regions(folder):
    priority = np.fromfile(folder/'Priority.bin',dtype='u1')
    assert priority.shape == (382800,)
    blob = (folder/'Footways.bin').read_bytes()
    magic, pages, count = struct.unpack_from('<8sII',blob)
    assert magic == b'OSXCLD01' and pages==len(priority)
    directory = np.frombuffer(blob,'<u4',2*count,16).reshape(-1,2)
    ids, sizes = directory.T
    assert (np.diff(ids.astype(int))>0).all() and np.all(priority[ids]>0)
    assert (sizes%14==0).all() and sizes.max()<=14*1024
    i,j = ids%660,ids//660
    x,y = i*600+244000,j*600+79800
    assert not ((x>=502000)&(x<526000)&(y>=108000)&(y<117000)).any()
    records = np.frombuffer(blob,dtype=[('pos','<u2',4),('meta','u1',4),('join','i1',2)],offset=16+8*count)
    assert records.nbytes==sizes.sum()
    level = np.repeat(priority[ids],sizes.astype(int)//14)
    k,mat,_,_ = records['meta'].T
    assert np.isin(k,[*range(1,17),21,22,23,25]).all()
    inferred = (k==1)&((mat&4)!=0)
    extra = (k==4)&(records['join'][:,0]!=0)
    assert ((mat[k>=21]&15)<=12).all()
    xy = records['pos']
    assert (xy[:,:2]<=60000).all() and (xy[k>=11,2:]<=60000).all()
    length = np.linalg.norm(xy[:,2:].astype(float)-xy[:,:2],axis=1)*1.e-5
    for tier in [3,2,1,0]:
        area = np.count_nonzero(priority==tier if tier else priority>0)*.36
        subset = (level==tier) if tier else (level>0)
        items = np.bincount(k[subset&~inferred],minlength=11)
        path = float(length[subset&(k>=21)].sum())
        wire = float(length[subset&(k>=11)&(k<=13)].sum())
        wall = float(length[subset&(k>=14)&(k<=16)].sum())
        print(f'Tier {tier or "all"}  {area:.2f} km2  {path:.1f} km trails  {wire:.1f} km fences  '
              f'{wall:.1f} km walls/screens  {int(inferred[subset].sum())} inferred gates')
        print('  mapped points by type',*items[1:11])
        print(f'  Five core types {sum(items[1:6])} ({sum(items[1:6])/area:.2f}/km2)  trails {path/area:.2f} km/km2')
        active = subset&(k>=21)
        styles = np.bincount(mat[active]&15,weights=length[active],minlength=13)
        by_type = np.bincount(k[active],weights=length[active],minlength=26)
        print('  km by profile',*(f'{n:.2f}' for n in styles))
        print('  km foot, bridle/cycle, track, steps',
              *(f'{by_type[j]:.2f}' for j in (21,22,23,25)))
        print('  Additional guidepost arms',int(extra[subset].sum()))
        print('  km with construction, faint, designated flags',
              *(f'{length[active&((mat&mask)!=0)].sum():.2f}' for mask in (48,64,128)))
    return priority.reshape(580,660)


def source_density(cache, grid):
    # Apply identical OSM filters and line simplification on both sides of
    # the original core, before runway exclusions, page budgets or masks.
    from bake import blocks, layers, segments
    g = grid.copy()
    x,y = 244000+600*np.arange(660),79800+600*np.arange(580)
    g[(y[:,None]>=108000)&(y[:,None]<117000)&(x>=502000)&(x<526000)] = 4
    lengths = np.zeros(5)
    for block in blocks(g):
        meta,geom = layers(cache,*block)
        foot = np.isin(meta[:,0],[21,22,23,25])
        result = segments(geom[foot],meta[foot],block,g)
        if result is not None:
            ids,metres,_,_ = result
            lengths += np.bincount(g.ravel()[ids],weights=metres,minlength=5)*.001
    for i in (4,3,2,1,0):
        area = np.count_nonzero(g==i if i else (g>0)&(g<4))*.36
        km = lengths[i] if i else lengths[1:4].sum()
        name = 'South Downs' if i==4 else f'Tier {i or "all"}'
        print(f'OSM before caps  {name}  {km:.1f} km, {km/area:.2f} km/km2')


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('resources',type=Path)
    parser.add_argument('--detail',type=Path)
    parser.add_argument('--cache',type=Path,help='also count all eligible OSM paths before page budgets')
    args = parser.parse_args()
    path,counts = south_downs(args.resources)
    print(f'South Downs  216 km2  {path:.1f} km trails')
    print('  mapped points by type',*counts)
    print(f'  Five core types {sum(counts)} ({sum(counts)/216:.2f}/km2)  trails {path/216:.2f} km/km2')
    priority = regions(args.detail or args.resources/'XC/Detail')
    if args.cache:
        source_density(args.cache,priority)
