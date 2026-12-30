"""Keep real poses and the original first angle for direct comparisons."""
import json, sys
from pathlib import Path
from chapter import select

def make(root, dest):
    select(root,'outside',dest,'deer-')
    file=root/dest
    shots={s[0]:s for line in file.with_suffix('.txt').read_text().splitlines() if (s:=line.split())}
    rows=json.loads(file.with_suffix('.json').read_bytes())
    for i,row in enumerate(rows):
        code=row['code']
        row['note']=[
            'Dark neck and pale, buff rump. The calf loses its spots during its first summer.',
            'White rump, almost no visible tail and a dark rim on the ear.',
            'Palms on mature bucks. The long tail has a dark central stripe.',
            'Shorter tail, pale hock patches and a summer coat with faint spots.',
            'The rump stands above the shoulders. The dark lines on the face meet below the forehead.',
            'Rounded ears and a short muzzle. Bucks have long upper canines and never grow antlers.'
        ][i]
        row['unit']=['92–136','61–75','74–95','57–95','44–52','50–55'][i]+' cm at the shoulder as adults'
        pictures=row['pictures']
        if i==1:pictures[2][1]='Kid'
        shots[pictures[2][0]][6]=str([181,174,202,152,133,177][i])
        for label,origin,yaw,high,pose,state,turn,day in [
                ('Face',0,1,5,.19,0,.0,264),
                ('Summer markings',1,148,15,.32,3,-.18,199),
                ('Side view',0,-90,3,.16,3,.035,270),
                ('At rest',2,-26,12,.36,2,.29,0),
                ('In velvet',0,58,8,.12,0,.18,[190,38,202,191,201,0][i])]:
            if i==5 and label=='In velvet':continue
            a=shots[pictures[origin][0]].copy()
            a[0]=code+'-'+str(len(pictures)+1)
            a[4:7]=map(str,[pose,state,day or a[6]])
            a[8]=str(turn)
            a[10:]=map(str,[yaw,high,.813])
            shots[a[0]]=a
            pictures.append([a[0],label])
    file.with_suffix('.txt').write_text(''.join(' '.join(s)+'\n' for s in shots.values()))
    file.with_suffix('.json').write_text(json.dumps(rows,ensure_ascii=False,indent=1)+'\n')

if __name__=='__main__':make(Path(sys.argv[1]),sys.argv[2])

