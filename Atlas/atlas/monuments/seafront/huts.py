"""Gabled huts on measured individual footprints. A wet or very steep
base never promotes a position to a structure. Attachments, shades and
the state of each front are illustrative. See NOTES.md for local cues."""
from .survey import *
from .stairs import Flights
from ..members import beam
from ..rail.structures import oriented
from ..region import verify
from random import Random
from dataclasses import asdict
import argparse

FACES=[(118,159,182),(97,143,156),(180,112,114),(186,157,123),
       (112,144,130),(182,190,172),(168,186,189),(120,147,178),
       (185,184,154),(183,162,161),(145,159,151),(125,150,141)]
DOORS=[(71,105,145),(156,82,76),(82,142,152),(214,183,88),(137,179,157),
       (209,166,162),(69,122,114),(136,160,198),(198,134,92),(87,117,166),
       (163,142,175),(92,161,164),(137,181,194),(199,194,174),(142,58,65)]
PALE=(222,218,202);IRON=(73,79,76)
def shelter(m,h,flights):
    # x is along the row. The close face is on negative y.
    p=oriented((h.x,h.y),h.r)
    x,y=.5*h.l,.5*h.w
    key=Random(h.key)
    local=Random(int(h.x/75)*47671+int(h.y/68)*73)
    hove=h.hove
    spit=h.spit
    upper=tone((119,162,142)if hove else key.choice(FACES),.945+.104*key.random())
    base=(150,66,60) if hove else tone(upper,.86+.111*key.random())
    roof=tone((108,152,131),.957+.086*key.random()) if hove else tone(local.choice(
            [(96,102,99),(104,102,95),(113,127,118),(126,132,128),(87,91,95)]),.872+.209*key.random())
    if spit:
        upper=tone(key.choice([(214,211,195),(165,196,194),(173,192,207),(100,156,166),
                  (186,170,165),(219,202,149),(173,177,167),(153,93,83),(109,142,137)]),.93+.135*key.random())
        base=tone(upper,.92)
        roof=tone(key.choice([(91,96,98),(129,136,126),(95,102,96),(139,147,143),(104,113,106)]),.88+.143*key.random())
    roofmat=RENDER if hove else TAR if key.random()<.78 else ZINC
    trim=tone(PALE,.916+.099*key.random())
    if not hove and key.random()<.13:trim=tone(upper,.735)
    floor=h.deck
    top=floor+h.height
    rise=.461 if hove else min(.79,.33+x*.186+.131*key.random())
    if spit:rise=min(h.height-2.32,.86*x)
    eave=top-rise
    z0=floor+(.89 if hove else .19+.28*key.random())
    plinth=(113,104,87)
    # On backed beaches the hut deck is level and the blocks below
    # it follow the falling ground. Leave the opening beneath the floor.
    elevated=h.raised and h.deck-h.low>.73
    support=floor-.192 if elevated else h.low-.326
    if elevated:
        # A shaded recess, support posts and a floor beam make the
        # opening under a hut legible on a sloping or terraced beach.
        m.face([z(p(i,j),floor-.156)for i,j in [(-x,y),(x,y),(x,-y),(-x,-y)]],tone(plinth,.58),BOARDS)
        for side in (-1,1):
            i=side*(x-.087)
            a=p(i,-y-.025);b=p(i,y-.11)
            beam(m,z(a,floor-.195),z(b,floor-.195),.145,plinth,.193,LOCAL,BOARDS)
            if floor-h.low>.84:
                join=p(i,-y+min(1.44,y*.786))
                beam(m,z(a,h.low+.112),z(join,floor-.197),.089,tone(plinth,.77),.105,CLOSE,BOARDS)
        if floor-h.low>1.141:
            beam(m,z(p(.087-x,-y+.137),h.low+.066),z(p(x-.087,-y+.137),floor-.199),
                 .079,tone(plinth,.73),.097,CLOSE,BOARDS)
    l=floor-.141
    for sign in (-1,1):
        s=sign
        a,b=p(-x*s,-y*s),p(x*s,-y*s)
        m.wall(a,b,support,floor,tone(plinth,.61),BOARDS)
        m.wall(a,b,floor,z0,base,SHIPLAP,LOCAL,3.)
        m.wall(a,b,z0,eave,upper,SHIPLAP,LOCAL,3.)
        m.face([z(a,eave),z(b,eave),z(p(0,-y*s),top)],upper,SHIPLAP,LOCAL,2.94)
        a,b=p(x*s,-y*s),p(x*s,y*s)
        m.wall(a,b,support,floor,plinth,BOARDS)
        m.wall(a,b,floor,z0,base,SHIPLAP,LOCAL,3.)
        m.wall(a,b,z0,eave,upper,SHIPLAP,LOCAL,3.)
        if h.raised:
            for u in (-x+.087,x-.087):
                k=p(u,-s*(y+.035))
                beam(m,z(k,h.low-.39),z(k,floor+.047),.167,tone(plinth,.81),.132,LOCAL)
    # Keep a slim gap between the recorded boxes. Each hut has its
    # own two fascia boards, a ridge strip and a short entrance canopy.
    for s in (-1,1):
        a=(x+.034)*s
        f=y+.112
        pts=[z(p(a,-f),eave),z(p(0,-f),top),z(p(0,f),top),z(p(a,f),eave)]
        m.face(pts[::-1]if s>0 else pts,roof,roofmat,LOCAL,3.25)
        m.wall(p(a,-f*s),p(a,s*f),eave-.115,eave+.012,trim,RENDER,CLOSE)
        for d in [-1,1]:
            i,j=(a,0)if d*s>0 else (0,a)
            q,r=(eave,top)if i else(top,eave)
            m.wall(p(i,d*f),p(j,d*f),(q-.142,r-.142),(q+.014,r+.014),trim,RENDER,CLOSE)
    if h.l>2.15:beam(m,z(p(0,-y-.13),top+.018),z(p(0,y+.136),top+.018),.086,tone(roof,1.19),.068,CLOSE)
    # Painted double leaves, or a door and shuttered window on wider
    # huts. Stripes are individual full height boards, never sign text.
    span=min(.827,x-.132)
    single=(not hove and x>1.34 and key.random()<(.816 if spit else .427))
    offset=-.49*x if single else 0
    if single:span=min(.494,.38*x)
    a,b=offset-span,offset+span
    l=floor+.046;u=min(floor+1.901,eave-.064)
    def strip(i,j,v,lo,hi,c,tile=RENDER):
        m.wall(p(i,-y-v),p(j,-y-v),lo,hi,c,tile,CLOSE,2.8,ao=False)
    strip(-x,x,.033,l-.127,l+.019,tone(base,.75))
    for t in (-x,x-.071,a-.077,b):
        strip(t,t+.071,.043,l,eave-.055,trim)
    strip(a-.078,b+.078,.061,u,u+.088,trim)
    colour=key.choice(DOORS)
    count=key.choice([4,6,8])if key.random()<( .212 if hove else .141)else 1
    for i in range(count):
        lo=a+i*(b-a)/count;hi=lo+(b-a)/count
        strip(lo,hi,.058,l,u,colour if not i%2 else trim,BOARDS)
    if spit:
        # A small gable light looks over the dunes, some closed shutters
        # and a mixture of paired and single glazed fronts at beach level.
        pane=(111,139,146)
        if single and key.random()<.85:
            strip(a+.055,b-.055,.083,l+.884,u-.102,trim)
            m.pane(p(a+.106,-y-.106),p(b-.106,-y-.106),l+.955,u-.155,pane,CASEMENT)
        elif not single and key.random()<.67:
            for i,j in ((a+.115,-.072),(.072,b-.115)):
                strip(i-.045,j+.045,.092,l+.636,u-.11,trim)
                m.pane(p(i,-y-.121),p(j,-y-.121),l+.694,u-.176,pane,CASEMENT)
        if rise>.85 and key.random()<.87:
            width=.197*x
            for sign in (-1,1):
                c=p(-sign*(width+.058),-sign*(y+.047));d=p(sign*(width+.058),-sign*(y+.047))
                m.wall(c,d,eave+.094,eave+rise*.505,trim,RENDER,CLOSE)
                c=p(-sign*width,-sign*(y+.082));d=p(sign*width,-sign*(y+.082))
                m.pane(c,d,eave+.161,eave+rise*.505-.063,pane,CASEMENT)
        # On the rear path a mix of shuttered, service-door and glazed
        # elevations. Keep the narrow gable and leave the ridge alone.
        pattern=key.random()
        def rear(i,j,v,lo,hi,c,mat=RENDER):
            m.wall(p(j,y+v),p(i,y+v),lo,hi,c,mat,CLOSE,2.6,ao=False)
        for sign in [-1,1]:
            end=sign*(x-.066)
            rear(end-.044,end+.044,.041,l-.048,eave-.019,trim)
        def light(c,w,sill,head,closed=False):
            rear(c-w-.076,c+w+.076,.052,sill-.081,head+.067,trim)
            if closed:
                rear(c-w,c+w,.087,sill,head,colour,BOARDS)
                for k in [sill+.123,head-.105]:
                    rear(c-w+.04,c+w-.04,.139,k,k+.066,tone(colour,.89))
                rear(c-.026,c+.026,.154,sill,head,tone(colour,.68))
            else:
                glass=tone(pane,.772+.235*key.random())
                m.pane(p(c+w,y+.09),p(c-w,y+.09),sill,head,glass,CASEMENT if key.random()<.73 else SASH)
                if key.random()<.463 and x-abs(c)-w>.41:
                    for s in (-1,1):
                        d=c+s*(w+.197)
                        rear(d-.119,d+.119,.086,sill-.03,head+.014,colour,BOARDS)
            rear(c-w-.107,c+w+.107,.167,sill-.081,sill+.008,tone(trim,.917))
        if pattern<.216 and x>1.51:
            for panel in (-1,1):
                light(panel*.434*x,.285*x,l+.832,l+1.752,pattern<.027)
        elif pattern<.47 and x>1.495:
            side=key.choice([-1,1])
            c=.475*x*side
            rear(c-.566,c+.566,.058,l-.018,u+.055,trim)
            rear(c-.486,c+.486,.101,l,u,colour,BOARDS)
            if key.random()<.61:
                m.pane(p(c+.37,y+.142),p(c-.37,y+.142),l+1.04,u-.111,pane,CASEMENT)
            rear(c+.319,c+.422,.158,l+.868,l+.941,IRON)
            light(-c,x*.314,l+.923,l+1.728,key.random()<.164)
        else:
            wid=(.333+.308*key.random())*x
            sill=l+.659+.318*key.random()
            top_light=l+1.695+.113*key.random()
            light((key.random()-.5)*.302*x,wid,sill,top_light,pattern>.867)
    if not single:strip(-.019,.019,.098,l,u,tone(colour,.55))
    if single:
        w=x*.363;c=x*.464
        strip(c-w-.055,c+w+.055,.054,l+.89,l+1.712,trim)
        m.pane(p(c-w,-y-.089),p(c+w,-y-.089),l+.948,l+1.657,(96,123,133),CASEMENT)
        strip(c-w-.11,c+w+.11,.137,l+.87,l+.969,tone(trim,.89))
    else:
        for sign in (-1,1):
            for z1 in (l+.348,u-.256):
                w=span*sign
                strip(min(w,w*.74),max(w,w*.74),.105,z1,z1+.048,IRON)
    at=b-.14 if single else 0.
    strip(at-.073,at+.087,.119,l+.84,l+.907,IRON)
    # One simple slab catches the doorstep and gives the collision
    # model the same small footprint as the rendered hut.
    if h.raised and flights.add(m,h,p,offset,span,plinth,trim):
        pass
    elif h.raised or key.random()<.29:
        a=min(x-.045,.873);depth=.301 if h.raised else .169
        f=floor-.102
        m.face([z(p(-a,-y-depth),f),z(p(a,-y-depth),f),z(p(a,-y),f),z(p(-a,-y),f)],plinth,BOARDS,CLOSE)
        strip(-a,a,depth,f-.101,f,plinth)
    m.mask(h.x,h.y,h.r,2*x,2*y,h.low-.36,top-.112,ALL)
def bake(final=False,cached=False):
    if cached and final:raise ValueError('Production requires fresh terrain samples')
    if cached:
        data=[Hut(**r)for r in json.loads((SRC/'roofs/holiday/fronts.json').read_bytes())]
        stats=Counter(fit=len(data),hove=sum(h.hove for h in data))
    else:data,stats=collect(final)
    if final:
        from .overlap import separate
        data=separate(data,stats)
        (SRC/'roofs/holiday/fronts_final.json').write_text(json.dumps([asdict(h)for h in data]))
        stats['fit']=len(data);stats['hove']=sum(h.hove for h in data)
    m=Model()
    flights=Flights(data,stats,cached)
    for h in data:shelter(m,h,flights)
    flights.audit()
    dest=SRC/'monuments'/('huts'if final else 'huts_trial')
    m.save(dest)
    stats['raised']=sum(v.raised for v in data)
    stats['sandbank']=sum(v.spit for v in data)
    stats['beach_huts']=sum(not v.spit for v in data)
    report=dict(geometry=verify(dest/'Index.bin'),counts=dict(stats),final=final)
    print(report)
    (dest/'report.json').write_text(json.dumps(report,indent=2))
if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('--final',action='store_true');args.add_argument('--cached',action='store_true')
    q=args.parse_args();bake(q.final,q.cached)
