"""Choose deterministic inspection views of geometry also used in flight.

The shot list stays with the simulator. The public-facing document receives
titles, captions, a reference size, and references to the rendered pictures.
"""
from pathlib import Path
from argparse import ArgumentParser
import json,math,sys

ROOT=Path(__file__).resolve().parents[2]
def read(path):return json.loads(path.read_text())
def write(path,v):path.write_text(json.dumps(v,ensure_ascii=False,indent=1)+'\n')
def dec(v):return ('%.2f'%v).rstrip('0').rstrip('.')
def group(name):return name.lower().replace(' ','-')
class Folio:
    def __init__(self):
        self.items=[]
        self.recipes={}
    def subject(self,code,part,name,note='',unit=''):
        assert code not in {t["code"] for t in self.items}
        self.current=dict(code=code,group=part,name=name,note=note,unit=unit,pictures=[])
        self.items.append(self.current)
    def capture(self,name,role,index,seed,pose,mode,day,extra,turn,studio,bearing,elevation,fill=.815):
        t=self.current
        key=t['code']+'-'+str(len(t['pictures'])+1)
        assert day in range(1,367) and key not in self.recipes
        assert 0<seed<2**32 and 0<=pose<=1.
        self.recipes[key]=[role,index,seed,round(pose,5),mode,day,extra,turn,studio,bearing,elevation,fill]
        t['pictures'].append([key,name])
    def finish(self,path,selected):
        if (Path(__file__).parent/'curate.json').exists():
            changes=read(Path(__file__).parent/'curate.json')
            for key,preset in changes.items():
                if key not in self.recipes:continue
                if preset:
                    for k,v in preset.items():
                        k='role index seed pose mode day extra turn studio bearing elevation fill'.split().index(k)
                        self.recipes[key][k]=v
                else:
                    del self.recipes[key]
                    for t in self.items:t['pictures']=[p for p in t['pictures'] if p[0]!=key]
        items=[t for t in self.items if not selected or t['group'].lower() in selected]
        assert all(t['pictures'] for t in items)
        assert len(items)>0
        include=[key for t in items for key,_ in t['pictures']]
        shots=[' '.join(map(str,[key,*self.recipes[key]])) for key in include]
        path.with_suffix('.txt').write_text('\n'.join(shots)+'\n')
        write(path.with_suffix('.json'),items)
        for section in dict.fromkeys(t['group'] for t in items):
            group=[t for t in items if t['group']==section]
            print(section,len(group),sum(len(t['pictures']) for t in group))
        print('Total',len(items),len(shots))

def birds(f,folder):
    data=read(folder/'birds/expanded/gallery.json')
    poses=data['posture']
    for idx in [14,0,31,17,28,16,12,5,36,25,1,8,*[i for i in range(39) if i not in [14,0,31,17,28,16,12,5,36,25,1,8]]]:
        t=data['variants'][idx]
        assert t['variant']==idx
        f.subject('bird-'+t['id'].lower(),'Birds',t['name'],t['science'],dec(t['wingspanMetres'])+' m ref. span')
        for n,v in enumerate(t['specimens']):
            p=poses.index(v['pose'])
            day=v['ordinal']; title=v['label']
            tall=idx in (12,13)
            if n==0:
                if idx==14:
                    f.capture('Wings raised','bird',14,v['seed'],.238,0,166,0,0,1,-78,13,.84)
                    f.capture('Swimming','pool',0,v['seed'],.18,0,166,0,0,5,-70,9,.755)
                    f.capture('Wings lowered','bird',14,v['seed'],.687,0,166,0,0,1,82,-13,.833)
                    continue
                if p==0:
                    angle,alt=-63,16
                    phase=.193 if idx%2 else .679
                    title='Wings raised' if idx%2 else 'Wings lowered'
                elif p==2:
                    angle,alt=48,23
                    phase=v['cycle'];title='Banking'
                else:
                    angle,alt=-32,31
                    phase=v['cycle'];title='Gliding'
            elif n==1:
                angle,alt=(43,56) if idx%3 else (36,67)
                phase=.14;title='From above'
            elif p==3 and idx in (14,16):
                if idx==14 and n==2:continue
                f.capture('Hen on water' if n==3 and idx==16 else 'Drake on water' if idx==16 else 'Female on water',
                       'pool',3 if n==3 and idx==16 else 2 if idx==16 else 0,v['seed'],.45,0,day,0,0,5,52 if n==3 else -68,14,.756)
                continue
            elif p==3:
                angle,alt=(59 if n==3 else -45),13
                phase=v['cycle']
                if n==2:title='At rest'
            else:
                angle,alt=(-46,32) if n==2 else (64,29)
                if title=='Non-breeding appearance':angle,alt=-69,19;p=0
                phase=.157 if p==0 else v['cycle']
            f.capture(title,'bird',idx,v['seed'],phase,p,day,0,0,0 if p==3 else 1,angle,alt,.796 if p==3 or tall else .824)
        if idx==14:f.capture('Young swan on water','pool',1,2513,.16,0,149,0,0,5,-60,14,.741)
        if idx==15:f.capture('On water','pool',4,719,.35,0,169,0,0,5,64,14,.8)

coats=[
    'Downland sheep','Blackface sheep','White hill sheep','Grey hill sheep','Heath sheep','Speckled sheep','Dark-fleeced sheep','Mule sheep',
    'Angus','Red Poll','Charolais','Hereford','Highland','Belted Galloway','Copper-coated cattle','Shorthorn',
    'Friesian','Red and white dairy cow','Jersey','Ayrshire',
    'Bay horse','Grey horse','Chestnut horse','Black horse','Dun pony','Fell pony','Dapple grey','Piebald horse',
    'Hind','Stag','Domestic goat','Feral goat'
]
def grazing(f):
    highlight=[11,16,12,1,20,9,27,3,31,18]
    for idx in [*highlight,*[i for i in [*range(28),30,31] if i not in highlight]]:
        name=coats[idx]
        ishorse=20<=idx<28
        iscow=8<=idx<20
        young='Calf' if iscow else 'Foal' if ishorse else 'Lamb' if idx<8 else 'Kid'
        where='Hill pasture' if idx in (1,2,3,4,5,12,13,25) else 'Pasture'
        if idx==31:where='Rough grazing'
        family='Sheep' if idx<8 else 'Beef cattle' if idx<16 else 'Dairy cattle' if idx<20 else 'Horses and ponies' if idx<28 else 'Goats'
        f.subject('stock-'+str(idx),'Pasture',name,family+' · '+where.lower())
        hill=2 if where!='Pasture' else 0
        seed=2136 if idx==11 else 371 if idx==16 else 86324+idx*12631
        f.capture('Looking up','stock',idx,seed,.38,0,169,hill,-.14,0,-61 if iscow else -56,10,.804)
        f.capture('Grazing','stock',idx,seed+7382,.73,1,129,hill,.12,0,72 if idx!=16 else -74,12,.821)
        f.capture(young+' in spring','stock',idx,seed+831,.22,0,107,hill+1,-.16,0,-41,14,.754)
        if idx in (11,12,13,16,17,18,0,1,2,3,6,30,31):
            f.capture('Resting','stock',idx,seed+11294,.44,2,182,hill,.18,0,53,16,.775)
        if ishorse:
            f.capture('Walking','stock',idx,seed+45026,.14,3,244,hill,.11,0,77,7,.813)
    for i,name in enumerate(['Red deer','Roe deer','Fallow deer','Sika deer','Muntjac','Chinese water deer']):
        f.subject('deer-'+str(i),'Deer',name,'Woodland edge and open ground')
        doe,stag,young=('Hind','Stag','Calf') if i in (0,3) else ('Doe','Buck','Fawn')
        key=1364+i*13009
        f.capture(stag,'stock',29,key,.37,0,237,i<<2,-.18,0,-62,11,.802)
        f.capture(doe+' in summer','stock',28,key+92,.11,0,189,i<<2,.25,0,50,14,.788)
        f.capture(young,'stock',28,key+789,.23,0,167,(i<<2)+1,-.19,0,-57,10,.757)
        f.capture('Winter coat','stock',28,key+92,.8,1,26,i<<2,-.12,0,-74,12,.804)

def boats(f):
    vessels=read(ROOT/'activity/water/variants.json')
    priority=[0,11,17,21,23,13,22,20,28,5,26]
    for idx in [*priority,*[i for i in range(len(vessels)) if i not in priority]]:
        v=vessels[idx]
        f.subject(v['key'],'Boats',v['label'],v['water'],dec(v['length'])+' m long')
        sail=v['drive']=='sail' or idx in (2,3,16,17,18,19,20,28)
        narrow=idx in (0,6,7,11,12,13,14,15)
        a,b,c=v['seeds']
        f.capture('Under sail' if sail else 'Off the bow','boat',idx,a,.29,-1,174,54 if sail else 0,2.37,2,-54 if narrow else -62,16 if not narrow else 21,.805)
        f.capture('On the other tack' if sail else 'Aft quarter','boat',idx,b,.79,-1,174,-59 if sail else 0,-2.86,2,122 if narrow else 133,23,.806)
        if idx in [0,1,3,5,6,7,8,10,11,12,13,14,15,17,19,20,21,22,23,24,25,26,27,29]:
            f.capture('Deck view','boat',idx,c,.44,-1,194,9 if sail else 0,3.1,2,-104,52,.842)

def places(f,folder):
    subjects=read(folder/'places/new/gallery.json')['subjects']
    for s in subjects:
        idx=s['variant'];machine=idx<32
        part='Machinery' if machine else 'People'
        note='Quarries and industry' if machine else ('Village sport' if idx<42 else 'Games and festivals')
        f.subject(s['id'],part,s['label'],note)
        f.capture('At work' if machine else 'In action','work',idx,s['hero_seed'],s['hero_pose'],0,176,0,0,3 if machine else 4,-47 if machine else -29,19 if machine else 10,.802)
        pose=(s['hero_pose']+(.476 if machine else .323))%1.
        f.capture('From behind' if machine else 'Another pose','work',idx,s['other_seeds'][1],pose,0,175,0,0,3 if machine else 4,122 if machine else 56,24 if machine else 14,.784)

def trails(f,folder):
    for s in read(folder/'trails/gallery.json')['subjects']:
        dog=s['type']=='dog'
        f.subject(s['code'],'Dogs' if dog else 'Trails',s['label'],
                  'Walking companion' if dog else 'Bridleways' if s['type']=='mounted' else 'Footpaths and hill tracks')
        v=s['variant'];start=s['pose'];party=v in [9,10,11]
        f.capture('At a trot' if dog else 'On the trail','trail',v,s['seed'],start,0,172,0,0,4,-60 if dog or party else -28,12 if dog else 9,.80)
        f.capture('In profile' if dog else 'Side view','trail',v,s['alternate_seeds'][0],(start+.297)%1.,0,172,0,0,4,81 if dog else 69,9,.789)
        f.capture('Other markings' if dog else 'From behind','trail',v,s['alternate_seeds'][1],(start+.46)%1.,0,172,0,0,4,36 if dog else -140,14,.787)

def main():
    ap=ArgumentParser()
    ap.add_argument('workspace',type=Path)
    ap.add_argument('output',type=Path)
    ap.add_argument('sections',nargs='*')
    args=ap.parse_args()
    f=Folio()
    birds(f,args.workspace)
    grazing(f)
    boats(f)
    places(f,args.workspace)
    if (args.workspace/"trails/gallery.json").is_file():trails(f,args.workspace)
    from motors import passenger
    passenger(f,args.workspace)
    from riders import bicycles
    bicycles(f)
    from freight import freight
    freight(f)
    f.finish(args.output,[s.lower() for s in args.sections])
if __name__=='__main__':main()
