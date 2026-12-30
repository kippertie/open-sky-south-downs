"""Render the exact same pose across the *production* geometry tiers.
The final camera framing is intentionally fixed to the subject for inspection.
The flight view uses the tier at its normal distance.
"""
import argparse,csv,json
from pathlib import Path

def stages(s):
    group,k=s[1],int(s[2])
    if group=='work' and k>=32:return [3,2,1,0]
    if group=='stock':return [4,3,2,1,0]
    if group in ('boat','motor','lorry','ride','rail') or group=='bird' or (group=='pool' and k<=1):return [3,2,1,0]
    return [2,1,0]

def make(gallery,books,out,complete,display=False):
    index=[]
    with out.with_suffix('.txt').open('w') as views:
        for book in books:
            desc=json.loads((gallery/f'{book}.json').read_text())
            byshot={line.split()[0]:line.split() for line in (gallery/f'{book}.txt').read_text().splitlines() if line.strip()}
            for entry in desc:
                seen=set()
                # One fixed pose for the distance selector. Inspection
                # runs can still request every view separately.
                for key,angle in (entry['pictures'][:1] if display else entry['pictures']):
                    s=byshot[key]
                    identity=s[1:3]
                    if s[1]=='stock':identity.extend((s[5],s[7]))
                    token=tuple(identity)
                    if token in seen and not complete:continue
                    seen.add(token)
                    for tier in stages(s):
                        slug=f"{entry['code']}-distance-{tier}" if display else f'{key}-L{tier}'
                        index.append([slug,book,entry['code'],entry['name'],key,angle,s[1],int(s[2]),tier])
                        print(slug,*s[1:13],tier,file=views)
    with out.with_suffix('.csv').open('w') as f:
        w=csv.writer(f)
        w.writerow('view book code name source angle kind model tier'.split())
        w.writerows(index)
    print(len(index),'views on',len({v[2] for v in index}),'subjects')

if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('folder',type=Path)
    a.add_argument('output',type=Path)
    a.add_argument('books',nargs='+')
    a.add_argument('--all',action='store_true')
    a.add_argument('--display',action='store_true',help='One comparison, with the same pose, per subject')
    args=a.parse_args()
    make(args.folder,args.books,args.output,args.all,args.display)
