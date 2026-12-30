"""Matched side, frontal, underside and in-flight views, plus the original comparison angle."""
from chapter import select
from pathlib import Path
import json,sys

def specimens(root,key,study=False):
    table='nature'
    select(root,table,key,r'bird-')
    path=root/key
    items=json.loads(path.with_suffix('.json').read_bytes())
    shots={a[0]:a for row in path.with_suffix('.txt').read_text().splitlines() if (a:=row.split())}
    for i,item in enumerate(items):
        pics=item['pictures']
        first=shots[pics[0][0]]
        subj=int(first[2])
        if subj==21:item['unit']='0.28 m ref. span'
        def pose(name,phase,mode,az,h,fill=.795,seed=None):
            s=first.copy()
            s[0]=item['code']+'-'+str(len(pics)+1)
            if seed is not None:s[3]=str(seed)
            s[4]=str(phase);s[5]=str(mode)
            s[9:]=map(str,[0 if mode==3 else 1,az,h,fill])
            pics.append([s[0],name])
            shots[s[0]]=s
        if study:pics.clear()
        pose('In profile',.058,1,-83,4,.841)
        pose('Underwing',.152,1,147,-53,.83)
        pose('Head on',.291,0,5,6,.857)
        if subj in (0,1,2,3,4,5,6,7,8,9,10,11,15,16,19,24,31,33,38):
            pose('Climbing',.711,4,-31,18)
        if study:
            pose('Rest',.39,3,69,7)
            pose('From above',.862,1,171,72)
        if not study and subj in (16,25,27,28,29,30):pose('On the turn',.419,2,21,41,.813,seed=258)
    path.with_suffix('.json').write_text(json.dumps(items,ensure_ascii=False,indent=1)+'\n')
    path.with_suffix('.txt').write_text(''.join(' '.join(shots[v])+'\n' for item in items for v,label in item['pictures']))
if __name__=='__main__':specimens(Path(sys.argv[1]),sys.argv[2],'--study' in sys.argv)

