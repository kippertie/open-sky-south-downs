"""Editorial decisions for the open-gate cut. Frame numbers are at 50 fps."""
from pathlib import Path
import csv, sys, json, dataclasses, re, math, plistlib

HERE=Path(__file__).resolve().parent
BUILD=plistlib.loads((HERE.parents[2]/'sky/Info.plist').read_bytes())['CFBundleVersion']
FPS=50
NAME='Open Sky - Great Britain'
EXTENDED=NAME+' - Revised'
PREVIOUS=HERE.parent/'greatbritain'/'locations.tsv'
ORIGINAL={r['shot']:r['title'] for r in csv.DictReader(PREVIOUS.open(),delimiter='\t')}
TITLES={
 'Lasham':'Lasham from the south-west',
 'Tarmac':'Banking over the airfield',
 'Terrace':'The threshold of Runway 27',
 'TrailerEast':'The windsock and launch point',
 'HangarLawn':'The gliding club from above',
 'ClubHouse':'Lasham clubhouse and terrace',
 'Apron':'Lasham · Gliders and trailers',
 'Behind':'Alongside the tow plane',
 'Release':'Releasing the tow',
 'Levers':'Airbrakes · Following the controls',
 'TurnTrace':'A thermal · Ground track and drift',
 'Skyward':'Looking up to follow a passing aircraft',
 'Jurassic':'Jurassic Coast · May to September',
 'Updraft':'From outside · Amber shows lift, blue shows sink',
 'Haze':'Weather · Haze off and on',
 'ClearSky':'Blue thermals',
 'Towering':'Developing cumulus',
 'Deck':'Above a sheet of stratus',
 'Thunder':'Thundery showers',
 'Task':'Building a cross-country task from Lasham',
 'PassPortTwo':'Passing traffic off the wing',
 'EarsMay':'On the chalk path · May to September',
 'LlynRed':'A bus above Nefyn',
 'SweepDowns':'Along the tree line on the Downs',
 'SweepFan':'Pen y Fan · Above the escarpment',
 'ReachBlack':'Late sun on the Black Mountains',
 'RockFells':'A fellside flypast',
 'SweepFells':'Along the crags at Great Gable',
 'RockGlen':'From the ridge above Glen Coe',
 'RockNevis':'A flypast at Ben Nevis',
 'ReachNevis':'Turning past the summit',
 'ZoomNevis':'Looking into the Highlands',
 'ZoomWight':'A closer look along the cliffs',
 'SweepWight':'Over the Military Road',
 'WaveTennysonW3':'A wave by the Tennyson Monument',
 'Afterglow':'Last flight over the island',
 'Light':'Time-lapse · Cumulus forming over the South Downs',
 'Clouds':'Time-lapse · Over the Downs',
 'Evening':'Time-lapse · Evening over West Wight',
 'Nightfall':'Sunset on the Isle of Wight',
}
# Group flights into phrases. The first number is the source time in
# seconds. An optional second number gives the duration of the insert.
EDIT="""
Daybreak Lasham:0.56:3.6 Tarmac:0.3:2.5 HangarLawn:0.2:2.6 TrailerEast:0.38:2.24 Terrace:0:3.16
Briefing
Aerotow Climb Behind:0.26:2.98 Release:0.4:5.16
Sussex SweepDowns:0.3:3.4 AtlasDowns
Levers:0.36:3.8 TurnTrace:0.24:4.44
HampshireWide PiebaldOver Grain EarsMay Bridle Kingsclere Slindon
PassPortTwo LambournHigh Task Instrument
M25Turn SouthEast AtlasChallockEdge Drax KirkbyOver
Skyward:0.2:3.6 Haze ClearSky Towering Deck Thunder
WalkPenYFan SweepFan BeaconsWide Coaster LlynRed Llyn Steam2 AtlasDenbigh
High RockFells:0:2.6 SweepFells:0.12:3.6 Glen RockGlen:0.12:3.12 WalkLochaber Nevis:0.18:3.04 ZoomNevis:0.2:5 RockNevis ReachNevis:0.1:3.68
Sails:0.22:4.18 Windermere:0.22:3 Kennet Swans CormorantSevern Cowes:0.16:4.16
PilotRidge Updraft ReachBlack Edge
Front Ceiling Towers
CoastPilot Jurassic Durdlestone HorsePurbeckSea Corfe Catherine Brighstone
ZoomWight SweepWight:0.16:3.64 WaveTennysonW3 AtlasTennyson Needles
Light Evening:7:8.2 Afterglow:0.54:6 Nightfall:15.2:2.8
"""
ALIAS={'Nightfall':'Evening'}
FADES={'EarsMay':'EarsLate','Jurassic':'JurassicLate'}

def scan(paths):
    rows={}
    for f in paths:
        if f.is_dir():f=f/'shots.list'
        offset=0
        for row in f.read_text().splitlines():
            if not row.strip() or row.startswith('#'):continue
            fields=row.split()
            n=round(float(fields[12])*FPS)
            assert abs(float(fields[12])*FPS-n)<1e-8
            rows[fields[0]]=(f.parent.name,offset,n,row)
            offset+=n
    return rows

@dataclasses.dataclass(frozen=True)
class Cut:
    label:str
    title:str
    clock:int
    length:int
    reel:str
    first:int
    trim:int
    alternate:int=-1
    @property
    def start(self):return self.clock/FPS
    @property
    def end(self):return (self.clock+self.length)/FPS
    @property
    def source(self):return ALIAS.get(self.label,self.label)

def cut(rows,edit=EDIT):
    playhead=0
    titles={**ORIGINAL,**TITLES}
    result=[]
    for piece in edit.split():
        key,*times=piece.split(':')
        name=ALIAS.get(key,key)
        roll,entry,n,_=rows[name]
        nums=[round(float(t)*FPS) for t in times]
        skip=nums[0] if nums else 0
        length=nums[1] if len(nums)>1 else n-skip
        assert skip>=0 and length>=1 and skip+length<=n,piece
        alt=-1
        if name in FADES:
            altReel,alt,n2,_=rows[FADES[name]]
            assert altReel==roll and n==n2
            alt+=skip
        result.append(Cut(key,titles[key],playhead,length,roll,entry+skip,skip,alt))
        playhead+=length
    assert len(set(item.label for item in result))==len(result)
    return result

def chapters(cuts,path):
    rows=['start_s\tend_s\tshot\ttitle']
    for c in cuts:rows.append(f'{c.start:g}\t{c.end:g}\t{c.label}\t{c.title}')
    path.write_text('\n'.join(rows)+'\n')

def report(cuts):
    print(f'{len(cuts)} chapters, {cuts[-1].end:g} seconds, {cuts[-1].clock+cuts[-1].length} frames')
    for c in cuts:
        if c.label in ('Briefing','Aerotow','Levers','EarsMay','Task','Haze','WalkPenYFan','High','RockGlen','Sails','PilotRidge','CoastPilot','WaveTennysonW3','Evening','Afterglow','Nightfall'):
            print(c.label, c.start,c.end)

if __name__=='__main__':
    report(cut(scan([Path(p) for p in sys.argv[1:]])))

