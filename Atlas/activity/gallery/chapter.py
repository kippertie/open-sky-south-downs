"""Select whole subjects for independent comparison with an earlier gallery."""
import argparse
import json
import re
import shutil
from pathlib import Path

def select(root, previous, name, pick, *, reuse=False, face=False):
    if previous==name or not all(re.fullmatch(r'[A-Za-z0-9_-]+',x) for x in (previous,name)):
        raise ValueError('Choose a different gallery chapter name')
    old,book=root/previous,root/name
    rows=json.loads(old.with_suffix('.json').read_bytes())
    rows=[r for r in rows if re.match(pick,r['code'])]
    if not rows:raise ValueError('No matches')
    args={k:v for k,*v in (s.split() for s in old.with_suffix('.txt').read_text().splitlines() if s.strip())}
    if reuse and face:raise ValueError('Extra views need a new render')
    book.mkdir(exist_ok=True)
    shots=[]
    for r in rows:
        if face:
            code=r['code']
            key=code+'-front'
            if key in args:raise ValueError(key)
            pose=args[r['pictures'][0][0]].copy()
            pose[9:12]=['0','4','0.829']
            args[key]=pose
            r['pictures'].append([key,'Head on'])
        for key,label in r['pictures']:
            shots.append(' '.join([key,*args[key]]))
            if reuse:
                shutil.copyfile(old/(key+'.webp'),book/(key+'.webp'))
    book.with_suffix('.json').write_text(json.dumps(rows,ensure_ascii=False,indent=1)+'\n')
    book.with_suffix('.txt').write_text('\n'.join(shots)+'\n')
    if not reuse:book.with_suffix('.previous').write_text(previous+'\n')
    print(name,len(rows),'subjects,',len(shots),'angles')

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('root',type=Path)
    cli.add_argument('previous')
    cli.add_argument('name')
    cli.add_argument('pick')
    cli.add_argument('--reuse',action='store_true')
    cli.add_argument('--face',action='store_true')
    a=cli.parse_args()
    select(a.root,a.previous,a.name,a.pick,reuse=a.reuse,face=a.face)

