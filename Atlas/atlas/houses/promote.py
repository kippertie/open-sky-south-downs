"""Move a verified test fit into the release tree without re-fitting it.

No changes are made until every block matches the current source recipe.
Use national.sh afterwards to rebuild and check the matching indexed finishes.
Old working files are left intact for cross-checks on the test set.
"""
from .batch import *
import hashlib

def promote():
    root=ROOT/'stress/Houses'
    sig=checksum()
    todo=[]
    for t in sorted(full):
        if not valid(t,root,sig):raise ValueError(('unfinished tile',t))
        p=name(*t)+'.roof'
        todo.append((t,root/p,DEST/p))
    verify(root,True)
    changed=total=0
    for t,src,dest in todo:
        if not dest.is_file()or dest.stat().st_size!=src.stat().st_size or src.read_bytes()!=dest.read_bytes():
            write(dest,src.read_bytes());changed+=1
        write(statpath(t,DEST),statpath(t,root).read_bytes())
        total+=src.stat().st_size
    if not all(valid(t,DEST,sig)for t in full):raise RuntimeError('incomplete promotion')
    print('Verified',len(todo),'blocks',sig,'replaced',changed,total,'bytes')
if __name__=='__main__':promote()
