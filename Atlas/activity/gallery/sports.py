"""Add detail views and action phases to a selected set of sport figures."""
import sys
import json
from pathlib import Path
from chapter import select
root=Path(sys.argv[1])
book=root/sys.argv[2]
select(root,'outside',book.name,r'(?!trail-|deer-)',face=True)
rows=json.loads(book.with_suffix('.json').read_text())
poses={s.split()[0]:s.split() for s in book.with_suffix('.txt').read_text().splitlines()}
extra={
 'backhold-wrestler':[('hold','The hold',.62,91,5,0),('lock','Clasped hands',.253,-124,28,0)],
 'caber-competitor':[('grip','Hands and shoulder',.429,55,7,1),('lift','Heave',.601,-67,6,1)],
 'tug-of-war':[('pull','Taking the strain',.934,-79,6,0)],
 'bowls-player':[('release','At release',.579,-66,7,0)],
 'cricket-batter':[('stance','Ready',0,23,4,0)],
 'cricket-bowler':[('over','Just before release',.615,-72,6,0)],
 'rugby-carrier':[('grip','Carrying the ball',.93,-31,11,0)],
 'highland-piper':[('bag','Bag and chanter',.83,61,7,0)],
 'tennis-player':[('serve','Serving',.57,-58,4,0)],
 'seated-supporter':[('seat','Side view',.24,83,9,0)],
 'fell-runner':[('stride','Full stride',.836,-84,9,0)],
 'morris-dancer':[('turn','Raised handkerchiefs',.358,-22,6,0)],
}
for row in rows:
    code=row['code']
    if code=='backhold-wrestler':
        row['name']='Cumberland and Westmorland wrestlers'
    for slug,label,t,az,alt,mode in extra.get(code,[]):
        key=code+'-'+slug
        source=poses[code+'-1'].copy()
        source[0]=key
        source[4]=str(t)
        source[5]=str(mode)
        source[10:13]=[str(az),str(alt),'0.809']
        poses[key]=source
        row['pictures'].append([key,label])
book.with_suffix('.txt').write_text(''.join(' '.join(args)+'\n' for args in poses.values()))
book.with_suffix('.json').write_text(json.dumps(rows,ensure_ascii=False,indent=1)+'\n')
print(len(poses),'sport views')

