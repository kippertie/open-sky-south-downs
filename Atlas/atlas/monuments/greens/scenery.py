"""Small-scale village and civic landmarks. Heights and unrecorded aspects
are scenery estimates. No inscriptions, dedications or personal details.
The small profiles at the top are ground-registered by layout.py.
"""
import argparse
from .layout import *
from ..fabric import frustum,low_box,quad,LEAD,DARK,WHITE,STONE,ASHLAR
from ..members import beam,circle
from ..region import verify
OAK=(112,84,59)
OAK2=(81,61,46)
IRON=(51,61,56)
MOSS=(104,115,96)
BRONZE=(99,89,66)
CAP=(104,99,94)
GRIT=(154,149,138)
BATH=(197,180,147)
CHALK=(199,195,183)
TERRA=(144,91,67)
class Site:
    def __init__(self,m,s):
        self.m=m;self.s=s;self.c=s['pt'];self.a=s['axis'];self.z=s['z'];self.base=s['low']-.36
        self.u=cos(self.a);self.v=sin(self.a);self.seed=s['seed']
        self.k=s['kind'];self.uid=s['uid'];self.ht=s['ht']
        pale=370000<self.c[0]<462000 and 139000<self.c[1]<250000
        self.stone=tone({'limestone':BATH,'granite':GRIT,'sandstone':(177,143,115),'marble':CHALK,
            'purbeck_stone':STONE,'portland_stone':CHALK}.get(s['material'],BATH if pale else STONE),
            .89+(self.seed%16)*.011)
        self.paint=(IRON,(50,77,61),(113,59,51),(44,65,69))[self.seed>>5&3]
    def xy(self,i=0,j=0):return self.c[0]+self.u*i-self.v*j,self.c[1]+self.u*j+self.v*i
    def point(self,i,j,h):return z(self.xy(i,j),self.z+h)
    def mask(self,l,w,h,flags=TREE|SOLID,dx=0,dy=0,at=None):
        self.m.mask(*self.xy(dx,dy),self.a,l,w,self.base if at is None else self.z+at,self.z+h,flags)
    def bar(self,p,q,width,col,d=None,lod=CLOSE,cap=False,tile=RENDER,end=1.):
        beam(self.m,self.point(*p),self.point(*q),width,col,d,lod,tile,cap,end=end)
    def box(self,i,j,l,w,b,h,col,top=None,tile=FLINT,lid=FLINT,lod=LOCAL):
        low_box(self.m,quad(self.xy(i,j),self.a,l,w),self.z+b,self.z+h,col,top,tile,lid,lod)
    def drum(self,r,b,h,s,col,top=None,n=8,tile=FLINT,lod=LOCAL,offset=0.,centre=None):
        frustum(self.m,self.c if centre is None else centre,r,b+self.z,h+self.z,s,col,top,tile,lod,n,self.a+tau/(2*n)+offset,False)
    def lower(self):return self.base-self.z
    def pump(self,i=0,j=0,wood=False):
        c=OAK if wood else self.paint
        self.box(i,j,.64,.56,self.lower(),.09,self.stone,GRIT)
        if wood:
            self.box(i,j,.35,.32,.03,1.42,OAK,OAK2,BOARDS,BOARDS)
            self.box(i,j,.4,.36,1.36,1.45,OAK2,OAK,BOARDS,BOARDS)
        else:
            xy=self.xy(i,j)
            self.drum(.144,.05,1.2,.108,c,c,7,RENDER,centre=xy)
            self.drum(.175,1.17,1.33,.084,c,c,7,RENDER,centre=xy)
            self.drum(.16,.08,.2,.159,c,c,7,RENDER,CLOSE,centre=xy)
        self.bar((i,j,.84),(i,j-.45,.84),.084,IRON)
        self.bar((i,j-.45,.87),(i,j-.45,.68),.084,IRON,cap=True)
        self.bar((i+.06,j,1.12),(i+.55,j,1.27),.058,IRON)
        self.bar((i+.55,j,1.27),(i+.77,j,.77),.052,IRON,cap=True)
        self.mask(.44,.46,1.4,dx=i,dy=j)
    def stocks(self):
        for q in (-1,1):
            self.box(.94*q,0,.165,.19,self.lower(),1.08,OAK2,OAK,BOARDS,BOARDS)
            self.box(.85*q,.47,.13,.18,self.lower(),.42,OAK2,None,BOARDS)
        for h in (.21,.47):
            self.box(0,0,1.88,.135,h,h+.19,OAK2,OAK,BOARDS,BOARDS)
        self.box(0,.47,1.95,.36,.4,.49,OAK2,OAK,BOARDS,BOARDS)
        for q in (-.62,-.31,.31,.62):
            self.bar((q,-.085,.43),(q,.085,.43),.122,IRON,cap=True)
        self.mask(2.1,.8,1.,dy=.24)
    def pole(self):
        h=clip(self.ht or 8+self.seed%5,3.,21.)
        self.drum(.145,self.lower(),h,.073,WHITE,WHITE,6,RENDER)
        for t in (.4,.7,.88,.98):
            self.drum(.162-.071*t,h*t-.13,h*t+.03,.157-.071*t,(136,43,31),None,6,RENDER,CLOSE)
        self.drum(.185,h-.07,h+.25,.042,(163,134,53),None,6,RENDER)
        self.bar((-.83,0,h-.52),(.83,0,h-.52),.065,WHITE,cap=True)
        self.mask(.26,.26,h+.2)
    def ring(self,h,r,col):
        pts=[(r*cos(i*tau/12),0,h+r*sin(i*tau/12))for i in range(12)]
        for p,q in zip(pts,pts[1:]+pts[:1]):self.bar(p,q,.085,col,.087,CLOSE)
    def bank(self):
        # East Meon. The high street, stream and opposite lane fall in a
        # single ten-metre grid interval. Coursed retaining stone on the
        # road side and two rails mark the river edge beside the cross.
        self.box(0,.53,4.95,3.62,self.lower()-.38,.132,GRIT,STONE)
        step=1.89
        for k in range(-6,9):
            i0=k*step;i1=(k+1)*step
            self.box(i0+.5*step,2.17,step+.015,.42,-1.56,.184,GRIT,STONE)
            self.box(i0+.5*step,2.17,step+.021,.52,.154,.248,STONE,CHALK)
            self.mask(step,.44,.23,dx=i0+step*.5,dy=2.17)
            self.bar((i0,2.17,.21),(i0,2.17,1.18),.069,WHITE,lod=LOCAL,cap=True)
            for h in (.697,1.091):
                self.bar((i0,2.17,h),(i1,2.17,h),.061,WHITE,lod=CLOSE)
        self.bar((9*step,2.17,.21),(9*step,2.17,1.18),.069,WHITE,lod=LOCAL,cap=True)
    def enclosure(self):
        # Cotswold memorials with a low wall, leaving an approach at front.
        r=4.25 if self.uid=='w32397540'else 2.16
        self.box(0,0,r*1.9,r*1.9,self.lower(),.117,tone(self.stone,.78),GRIT)
        for sign in (-1,1):
            self.box(sign*r,0,.245,r*2,self.lower(),.48,self.stone,CHALK)
            self.mask(.235,2*r,.48,dx=sign*r)
            self.box(.5*sign*(r+.811),-r,r-.81,.245,self.lower(),.47,self.stone,CHALK)
            self.box(.81*sign,-r,.39,.39,self.lower(),.84,self.stone,CHALK)
            self.mask(r-.7,.26,.47,dx=.5*sign*(r+.81),dy=-r)
        self.box(0,r,2*r,.268,self.lower(),.48,self.stone,CHALK)
        self.mask(r*2,.27,.48,dy=r)
        self.mask(2*r-.37,2*r-.37,.19,TREE)
    def sign(self,form,outline):
        step,n,d,h=outline
        if self.ht:h=clip(self.ht,1.54,18.)
        fancy=self.uid in SPECIAL
        g=self.stone
        # Steps have broad lighter treads, sheltered darker vertical risers.
        cap=tone(g,1.08);shade=tone(g,.82)
        tread=clip(h*.048,.115,.21)
        width=clip(h*.147,.28,1.)
        width=width*(1.15 if form in ('east','lantern','gabled','burford','pillar_cross') else 1.)
        r=width+step*tread*1.18
        if form=='corfe':r=1.59
        if self.s['w']and not fancy:r=clip((self.s['w']+self.s['l'])*.235,.38,2.1)
        if form=='corfe':
            self.box(0,0,2.78,2.73,self.lower(),.068,GRIT,STONE)
            self.pump(1.31,-.02,True)
        if self.uid=='n3306047717':
            self.drum(2.17,self.lower(),.105,2.15,GRIT,STONE,8)
        bottom=.082 if self.uid=='n3306047717' else .015
        if form=='east':
            self.bank();bottom=.131
        if self.uid in ('w32397540','n5709766520'):
            self.enclosure();bottom=.114
        self.mask(1.48*r,1.48*r,bottom+step*tread+.02)
        for j in range(step):
            size=r*(1.-.48*j/step)
            self.drum(size,self.lower() if j==0 else bottom-.035,bottom+tread,size*.988,shade,g,n)
            bottom+=tread
        socket=clip(h*.105,.17,.8)
        if form in ('gabled','burford','lantern','pillar_cross','coping'):socket*=1.32
        socket=min(socket,r*.68)
        lo=bottom;hi=lo+h*(.247 if form in ('burford','gabled','pillar_cross') else .164)
        self.drum(socket*1.28,lo-.015,lo+.115,socket*1.12,shade,cap,n,lod=CLOSE)
        self.drum(socket*1.05,lo,hi,socket,g,g,n)
        self.drum(socket*1.16,hi-.057,hi+.111,socket*.84,g,cap,n)
        plaque=BRONZE if form=='east'or self.seed%3==0 else tone(g,.74)
        if self.k=='war_memorial'and hi-lo>.36:
            half=socket*cos(tau/(2*n))
            self.m.pane(self.xy(-socket*.49,-half-.035),self.xy(socket*.49,-half-.035),
                        self.z+lo+.164,self.z+hi-.102,plaque,RENDER)
        # The taper and the head are independent of the base form.
        tall=form in ('obelisk','column','pillar','stele','cenotaph','coping','pillar_cross')
        slab=form in ('stele','cenotaph')
        crown=clip(h*(.1 if tall else .235),.38,1.19)
        shaft=h-crown
        small=.58 if tall else .48
        b=clip(socket*small,.117,.63)
        top=b*(.88 if form in ('pillar','column','stele') else .68)
        if slab:
            self.box(0,0,b*2.4,b*1.13,hi,shaft,g,cap)
        else:self.drum(b*1.18,hi,shaft,top,g,g,d)
        self.mask(b*1.65,b*1.65,h)
        if form=='obelisk':
            self.drum(top,shaft,h,.022,cap,None,4);return
        self.drum(top*1.39,shaft-.115,shaft+.068,top*1.57,shade,cap,d)
        if tall:
            self.drum(top*1.18,shaft,h-.09,top,g,g,8 if form=='coping'else d)
            self.drum(top*1.34,h-.11,h,top*1.12,g,cap,d)
            if form=='pillar_cross':
                self.box(0,-top*.84,.068,.051,shaft,h-.045,shade,None,RENDER,lod=CLOSE)
                self.bar((-.128,-top*.84,h-.18),(.128,-top*.84,h-.18),.06,shade)
            return
        if form in ('lantern','burford','gabled'):
            bulb=clip(crown*.29,.228,.38)
            t=h-(.52 if form!='lantern' else .26)
            self.drum(bulb,shaft,t,bulb*.95,g,cap,4 if form=='gabled' else 8)
            self.drum(bulb*1.21,t-.12,t+.043,bulb*1.16,shade,cap,4 if form=='gabled' else 8)
            if form=='gabled':
                for q in (-1,1):
                    self.m.face([self.point(*p)for p in ((-.49,-q*.4,t),(.49,-q*.4,t),(.49,0,t+.34),(-.49,0,t+.34))][::q],cap,FLINT,CLOSE)
                self.bar((0,0,t+.21),(0,0,h+.14),.079,g)
                self.bar((-.16,0,h-.038),(.16,0,h-.038),.074,g)
                return
            self.drum(bulb*1.1,t,h-.19,.066,cap,None,8)
            for d0 in range(8):
                a=self.a+tau*d0/8
                p=(self.c[0]+.95*bulb*cos(a),self.c[1]+.95*bulb*sin(a))
                beam(self.m,z(p,self.z+shaft),z(p,self.z+t-.07),.072,cap,lod=CLOSE)
            if form=='lantern':
                self.drum(.12,h-.2,h,.045,g,cap,8)
                return
            shaft=h-.41;crown=.41
        arm=clip(crown*.382,.158,.58)
        thick=clip(crown*.198,.075,.236)
        level=h-.35*crown
        self.box(0,0,thick,thick*.91,shaft,h,g,cap)
        self.bar((-arm,0,level),(arm,0,level),thick*.84,g,thick*.89,LOCAL,True,FLINT)
        if form in ('celtic_cross','wheel'):self.ring(level,.71*arm,g)
        if form=='corfe':
            for v in (-1,1):
                self.box(v*arm,0,.101,.204,level-.145,level+.145,cap,g,lod=CLOSE)
            self.drum(.156,h-.119,h+.057,.076,cap,g,8,lod=CLOSE)
            self.drum(.239,shaft-.258,shaft-.185,.209,g,cap,8,lod=CLOSE)
    def monument(self):
        if self.uid in SPECIAL:
            form,step,n,d,h,_=SPECIAL[self.uid]
            return self.sign(form,(step,n,d,h))
        shape=self.s['shape'];id=self.seed
        if shape in ('cairn','stone','standing_stone'):
            height=clip(self.ht or .81+(id%23)*.064,.42,7)
            r=clip(height*(.8 if shape=='cairn' else .395),.29,2.3)
            g=tone(self.stone,.76)
            if shape=='cairn':
                for i in range(4):
                    self.drum(r*(1.02-.231*i),self.lower()if not i else height*i*.25-.042,
                              height*(i+1)*.25,r*(.85-.249*i),tone(g,1-.07*(i%3)),g,7,offset=i*.36)
            else:
                self.drum(r,self.lower(),height*.81,r*.77,g,None,5)
                self.drum(r*.77,height*.81,height,r*.39,g,g,5)
            self.mask(r*1.3,r*1.3,height);return
        if shape=='market_cross' or self.k=='market_cross':
            return self.sign('lantern' if id%5==0 else 'latin',(3,4,8,3.8+id%9*.17))
        if self.k=='wayside_cross':return self.sign('latin',(1,4,4,1.9+id%12*.079))
        if not shape:shape=('latin','latin','pillar','obelisk','cenotaph','wheel')[id%6]
        h=2.65+(id>>8)%13*.125 if self.k=='war_memorial' else 2.19+(id>>11)%12*.146
        if shape in ('obelisk','column'):h*=1.42
        return self.sign(shape,(1+(id>>9)%3,4 if id&1 else 8,4 if shape in ('obelisk','pillar')or id&2 else 8,h))
    def gate(self):
        # Timber roof carried on two short masonry side walls. Preserve an
        # actual passage for the footpath. Only the roof intersects above.
        l=self.s['l'];w=self.s['w']
        span=clip(l or 3.6,2.4,6.4)
        reach=clip(w or 2.56,1.75,4.3)
        h=clip(self.ht or 2.24+.322*span,2.94,5.75)
        peak=h-clip(.286*span,.8,1.67)
        x=span*.5-.32;y=reach*.5-.23
        slate=self.s['cap']in ('slate','lead')or (not self.s['cap']and self.seed%3)
        g=self.stone;t=SLATE if slate else CLAY;col=CAP if slate else TERRA
        for a in (-1,1):
            i=x*a
            self.box(i,0,.38,2*y,self.lower(),.71,g,GRIT)
            self.box(i,0,.45,2*y+.09,.67,.78,GRIT,g)
            self.mask(.37,2*y,peak,dx=i)
            for b in (-1,1):
                j=y*b
                self.box(i,j,.174,.17,.75,peak+.13,OAK2,None,BOARDS)
                self.bar((i,j,peak-.47),(i*.52,j,peak),.108,OAK2)
                self.bar((i,j,peak-.49),(i,j*.39,peak),.106,OAK2)
            self.bar((i,-y-.17,peak),(i,y+.17,peak),.164,OAK2,.21,LOCAL,True)
            self.bar((-x,a*y,peak),(x,a*y,peak),.19,OAK,.14,LOCAL)
            self.bar((0,a*y,peak),(0,a*y,h),.134,OAK2,lod=LOCAL)
            self.bar((i,a*y,peak),(0,a*y,h),.145,OAK,lod=LOCAL)
            self.bar((.46*i,a*y,peak),(.46*i,a*y,.5*(h+peak)),.112,OAK2)
            # Tiles and a darker soffit. A glazed or enclosed gable would
            # obscure the path when seen against the porch of a church.
            R=span*.5;T=reach*.5;below=peak-.16
            quad0=[(R*a,-T,below),(R*a,T,below),(0,T,h),(0,-T,h)][::a]
            self.m.face([self.point(*p)for p in quad0],col,t,LOCAL,2.7)
            self.m.face([self.point(i0,j0,k-.071)for i0,j0,k in reversed(quad0)],OAK2,BOARDS,CLOSE)
            for b in (-1,1):self.bar((R*a,T*b,below),(0,T*b,h),.106,OAK2,.117,CLOSE,True)
            # Two low leaves with diagonal braces.
            self.bar((0,0,.39),(i,0,.39),.065,OAK2)
            self.bar((0,0,.96),(i,0,.96),.074,OAK2)
            self.bar((0,0,.96),(i,0,.39),.064,OAK)
            for q in range(5):
                j=i*(q+.15)/5
                self.bar((j,0,.29),(j,0,1.04),.067,OAK,cap=True)
        self.bar((0,-T,h),(0,T,h),.139,col,.117,LOCAL,True,t)
        self.mask(span,reach,h,TREE|ROOF|SOLID,at=peak-.09)
    def bandstand(self):
        r=clip((self.s['w']+self.s['l'])*.25 if self.s['area'] else 4.4,1.85,9.1)
        h=clip(self.ht or 3.25+r*.64,3.43,11.)
        deck=clip(h*.14,.43,1.24);edge=h-clip(.52*r,1.23,4.)
        col=self.paint;trim=(209,202,181)if self.seed&1 else (178,156,110)
        colour=MOSS if self.s['cap']=='copper'or self.seed%6==1 else (82,82,84)
        g=self.stone
        self.drum(r*.877,self.lower(),deck-.07,r*.872,tone(g,.86),None)
        self.drum(r*.91,deck-.082,deck,r*.91,g,CAP)
        self.mask(r*1.6,r*1.6,h,TREE|ROOF)
        self.mask(r*1.49,r*1.49,deck,SOLID)
        self.mask(r*1.73,r*1.73,h,SOLID,at=edge)
        self.drum(r,edge,h-.42,r*.157,colour,LEAD,8,ZINC)
        self.drum(.194*r,h-.45,h-.27,.154*r,col,trim,8,RENDER)
        self.drum(.157*r,h-.27,h+.17,.048,colour,LEAD,8,ZINC)
        self.drum(.067,h+.14,h+.64,.053,trim,trim,6,RENDER,CLOSE)
        self.drum(r*.997,edge-.216,edge+.049,r*1.014,col,trim,8,RENDER)
        self.drum(r,edge-.242,edge-.16,r,trim,None,8,RENDER,CLOSE)
        outer=circle(self.c,r,8,self.a+tau/16)
        self.m.face([z(p,self.z+edge-.18)for p in reversed(outer)],tone(trim,.81),BOARDS,CLOSE)
        v=circle(self.c,.805*r,8,self.a+tau/16)
        for i,p in enumerate(v):
            q=v[(i+1)%8]
            def at(u,a=0.):return z(between(p,q,u),self.z+a)
            beam(self.m,at(0,deck),at(0,edge-.12),.148,col)
            self.m.segment(p,between(p,q,.038),.164,self.z+deck,self.z+edge,SOLID)
            beam(self.m,at(0,edge-.89),at(.235,edge-.14),.085,trim,lod=CLOSE)
            beam(self.m,at(1,edge-.89),at(.765,edge-.14),.085,trim,lod=CLOSE)
            beam(self.m,z(outer[i],self.z+edge),at(0,edge-.32),.12,col,lod=CLOSE)
            beam(self.m,z(outer[i],self.z+edge),z(self.c,self.z+h-.088),.08,tone(col,1.21),lod=CLOSE)
            if i==7:continue
            for a in (.23,.93):beam(self.m,at(0,deck+a),at(1,deck+a),.077,col,lod=CLOSE)
            for j in range(4):
                beam(self.m,at(j*.25,deck+.23),at((j+1)*.25,deck+.93),.05,col,lod=CLOSE)
                beam(self.m,at((j+1)*.25,deck+.23),at(j*.25,deck+.93),.05,col,lod=CLOSE)
        for i in range(4):
            self.box(.81*r+.245*i,0,.396,r*.55,self.lower(),deck*(.91-.229*i),tone(g,.86),g,lod=CLOSE)
    def fountain(self):
        # Mapped pools only. Shallow stone bowl, water, nozzle and basin,
        # modelled as still water without painted spray.
        r=clip(.243*(self.s['w']+self.s['l']),.84,6.0)
        g=self.stone
        self.drum(r,self.lower(),.41,r,g,g,12)
        self.drum(.92*r,.414,.463,.91*r,(100,125,126),(79,111,114),12,RENDER)
        self.drum(r*1.012,.37,.55,r*1.027,g,None,12)
        outer=circle(self.c,r*1.027,12,self.a+tau/24)
        inner=circle(self.c,r*.899,12,self.a+tau/24)
        h=self.z+.55
        for i in range(12):
            j=(i+1)%12
            self.m.face([z(p,h)for p in [outer[i],outer[j],inner[j],inner[i]]],tone(g,1.13),FLINT)
            self.m.wall(inner[j],inner[i],h-.1,h,g,FLINT,CLOSE)
        wh=clip(r*.41,.41,1.2)
        self.drum(.19,.41,.42+wh,.132,g,g,8)
        self.drum(.206,.36+wh,.67+wh,wh*.69,g,CHALK,10)
        self.drum(.078,.66+wh,.854+wh,.063,MOSS,BRONZE,7,RENDER,CLOSE)
        self.mask(1.82*r,1.82*r,.56)
    def emit(self):
        entry={'stocks':self.stocks,'village_pump':self.pump,'bandstand':self.bandstand,
               'lychgate':self.gate,'maypole':self.pole,'fountain':self.fountain}
        return entry.get(self.k,self.monument)()
def run(final=False,cache=None):
    records=json.loads((OUT/(cache+'.json')).read_bytes())if cache else anchors('full'if final else 'pilot')
    assert len(records)==len(set(s['uid']for s in records))
    m=Model();counts=Counter()
    for i,s in enumerate(records):
        try:Site(m,s).emit()
        except Exception:
            print('Geometry error',s);raise
        counts[s['kind']]+=1
        if i%2000==1999:print('Built',i+1,'triangles',m.tris)
    m.save(OUT)
    stats=verify(OUT/'Index.bin')
    (OUT/'exclude.json').write_text(json.dumps(sorted(s['uid']for s in records)))
    missing=sorted(set(SPECIAL).difference(s['uid']for s in records))
    (OUT/'audit.json').write_text(json.dumps(dict(final=final,special_missing=missing,counts=counts,stats=stats),indent=1))
    print('Sites',counts,'missing profiles',missing,stats)
    if final:assert not missing
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--cache');p.add_argument('--final',action='store_true')
    a=p.parse_args()
    if a.final and a.cache:p.error('Final registration requires complete current terrain')
    run(a.final,a.cache)
