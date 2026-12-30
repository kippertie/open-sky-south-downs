"""Add inspections of posture, build, markings and movement."""
import json, sys
from pathlib import Path
from chapter import select
groups={'cattle':r'stock-(8|9|1[0-9])$','horses':r'stock-2[0-7]$','sheep':r'stock-([0-7]|3[01])$'}
def make(root, name, which):
    select(root,'tools',name,groups[which])
    path=root/name
    desc=json.loads(path.with_suffix('.json').read_bytes())
    shots={s[0]:s for line in path.with_suffix('.txt').read_text().splitlines() if (s:=line.split())}
    for entry in desc:
        pictures=entry['pictures']
        first=shots[pictures[0][0]]
        def add(title,cycle,posture,day,turn,azimuth,h,young=False,seed=0):
            s=first.copy()
            s[0]=entry['code']+'-'+str(len(pictures)+1)
            s[3]=str(int(s[3])+seed)
            s[4:9]=map(str,[cycle,posture,day,(int(s[7])&2)+int(young),turn])
            s[10:]=map(str,[azimuth,h,.79])
            pictures.append([s[0],title])
            shots[s[0]]=s
        if len(pictures)==3:
            add('At rest',.33,2,178,-.19,42,16,seed=16)
        add('Face',.47,0,142,0.,0,4)
        if which=='horses':add('Resting',.39,2,182,.23,76,9)
        else:add('Walking',.08,3,182,.093,89,4)
        add('From behind',.81,1,164,.13,-147,18,seed=655)
        if which=='sheep' and int(first[2])<8:add('Summer clip',.32,0,205,-.27,68,12)
    path.with_suffix('.json').write_text(json.dumps(desc,ensure_ascii=False,indent=1)+'\n')
    path.with_suffix('.txt').write_text(''.join(' '.join(s)+'\n' for s in shots.values()))
if __name__=='__main__':make(Path(sys.argv[1]),sys.argv[2],sys.argv[3])

