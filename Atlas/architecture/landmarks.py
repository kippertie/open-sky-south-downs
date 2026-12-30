"""British National Grid cathedral plans calibrated to EA returns and OSM.
The offsets below describe visible masses, not floor plans. +u points
along the nave towards the east end. +v points towards the north aisle.
"""
import math
BELFRY,SPIRE,LANTERN,NAVE,SCREEN,KEEP,ROUND,COOLER,HALL,CHAPTER,CLOISTER,CUPOLA=range(1,13)
STATIC,REPLACE,STONE,MAJOR,SURVEY,AISLED,ROSE=1,2,4,8,16,32,64
GREY,HONEY,RED,PALE,BRICK=range(5)
NAMES=('','belfry','spire','lantern','nave','screen','keep','round','cooler','hall','chapter','cloister','cupola')
IDS={'salisbury':'w149498084','lincoln':'w747923968','ely':'w4311103','lichfield':'w58528625',
     'gloucester':'w88313379','winchester':'w41766672','worcester':'w224967203','wells':'w74360068',
     'bath':'w39333604','hereford':'w36393775','exeter':'w28230540','tewkesbury':'w99860149',
     'redcliffe':'w15718953','coventry':'w25327971','stalbans':'w4099626','guildford':'w25219142',
     'kings':'w164848633','peterborough':'w27065040',
     'christchurch':'w931780662','university':'w60903337','tom':'w146574165',
     'magdalen':'w77881357','radcliffe':'w4884600','leicester':'w176058029',
     'grantham':'w128994102','derby':'w33205712','bristol':'w48937931',
     'stjohns':'w158913949','trinity':'w13858373','allsaints':'w93900071',
     'warwick':'r553839','blenheim':'r303066','broadway':'w743282901','faringdon':'w556971744',
     'mathern':'w132150410'}
class Plan:
    def __init__(self,add,label,x,y,a,palette,resolution='EA1'):
        self.add=add;self.uid=IDS[label];self.label=label
        self.x=x;self.y=y;self.a=a;self.palette=palette;self.resolution=resolution
    def part(self,kind,u,v,l,w,h,top,rotation=0.,flags=0):
        c=math.cos(self.a);s=math.sin(self.a)
        self.add(self.uid,self.x+c*u-s*v,self.y+s*u+c*v,self.a+rotation,l,w,h,top,kind,
                 STATIC|REPLACE|MAJOR|SURVEY|flags,self.palette,self.resolution+' '+self.label)
    def nave(self,u,v,l,w,h,top,flags=0):self.part(NAVE,u,v,l,w,h,top,0.,flags)
    def cross(self,u,v,l,w,h,top,flags=0):self.part(NAVE,u,v,l,w,h,top,math.pi/2,flags)
    def tower(self,u,v,w,h,top):self.part(BELFRY,u,v,w,w,h,top)
    def spire(self,u,v,w,h,top):self.part(SPIRE,u,v,w,w,h,top,0.,STONE)
    def screen(self,u,v,l,w,h,top):self.part(SCREEN,u,v,l,w,h,top)

def plans(add):
    p=Plan(add,'salisbury',414298.5,129532.5,-.00988,PALE)
    p.nave(-5.5,.2,122,26,12.6,17.5)       # aisles / clerestory
    p.nave(-7.1,.1,119,13.4,25.5,35.6,AISLED)
    p.cross(.1,.8,64,14.6,25.6,35.2)
    p.cross(29.8,.2,43,13.5,25.,34.7)       # eastern transept
    p.nave(62,.1,26,16.8,12.8,18.4)
    p.cross(-39.1,20,15,7.8,11.,17.6)
    p.screen(-66.5,.1,5.5,31,30.4,38.6)
    p.screen(50.1,.1,4.3,12,30.7,39.5)
    p.spire(0,0,14.7,68.,123.)
    # The OS outline includes the cloister. Retain its inner court and
    # the octagonal chapter house, which fall outside the nave polygon.
    def gallery(x,y,X,Y,w,h,top):
        add(p.uid,414300+(x+X)/2,129530+(y+Y)/2,math.atan2(Y-y,X-x),math.hypot(X-x,Y-y),w,h,top,
            CLOISTER,STATIC|REPLACE|MAJOR|SURVEY,PALE,'EA1/5 Salisbury cloister')
    gallery(-64.,-11.,-66.6,-76.,8.1,6.,8.)
    gallery(-14.,-19.,-15.8,-77.,8.2,6.2,8.5)
    gallery(-66.,-25.,-13.,-25.5,8.2,6.3,8.7)
    gallery(-67.,-74.6,-15.,-76.4,7.1,5.6,7.4)
    gallery(-15.,-51.,-.4,-52.,6.,7.2,9.8)
    gallery(35.,-20.,34.,-35.,8.9,7.6,10.1)
    add(p.uid,414307.3,129478.3,-.033,22.,22.,17.4,18.55,CHAPTER,STATIC|REPLACE|MAJOR|SURVEY,PALE,'EA1 Salisbury chapter house')
    p=Plan(add,'lincoln',497796,371807.3,-.06971,HONEY)
    p.nave(2.,0,151.,28.5,12.8,18.5)
    p.nave(-33.4,.6,78.7,13.9,25.6,36.7,AISLED)
    p.nave(41.6,.1,75.,14.3,24.3,34.5,AISLED)
    p.cross(.5,0,75.,15.2,24.1,34.6,ROSE)
    p.cross(36.8,0,58.,12.2,23.8,34.3)
    p.nave(-59.,0,25.,42.,13.1,17.8)
    p.screen(-73.5,.2,5.3,48.2,28.3,36.7)
    for d in (-1,1):p.tower(-67.4,.7+d*10.8,11.8,55.6,62.8)
    p.tower(0,0,16.2,69.7,83.)
    p=Plan(add,'ely',554120.5,280255,-.20058,HONEY)
    p.nave(-6.5,.45,136,26.4,13.8,17.4)
    p.nave(-6.9,.5,136,13.6,22.9,32.3,AISLED)
    p.cross(.1,1,55.,14.6,19.8,26.3)
    p.nave(-86.,.3,17.4,11.3,12.7,17.)
    p.cross(-79.,-12.,17.,12.8,19.,25.)
    p.tower(-80.7,0,16.,60.5,65.5)
    p.part(LANTERN,.2,.6,27.,27.,34.8,51.8)
    p=Plan(add,'lichfield',411558.5,309765.5,.53188,RED)
    p.nave(1.,-.5,99.,24.,10.,14.)
    p.nave(8.2,.1,113.2,10.9,17.8,23.8)
    p.cross(.1,.6,50.7,12.8,18.3,23.7)
    p.part(CHAPTER,30.3,21.2,15.2,15.2,13.2,14.7)
    p.cross(19.8,17.2,14.6,8.8,11.3,12.6)
    p.nave(11.,19.9,11.,7.,7.3,9.)
    p.cross(8.1,-16.5,12.8,5.8,9.1,11.6)
    p.nave(19.2,-15.3,10.9,8.6,10.3,12.2)
    p.nave(57.7,.15,19.,11.,16.9,23.)
    p.screen(-49.,-.6,3.8,26.,22.3,28.)
    for d in (-1,1):p.spire(-45.7,-.4+d*8.5,8.6,32.,57.)
    p.spire(0,0,11.,35.,76.8)
    p=Plan(add,'winchester',448222.,129268.,-.30247,PALE,'EA1/5')
    p.nave(-3.3,.1,153.,28.4,14.1,18.6)
    p.nave(-16.4,.2,129.,13.2,23.8,32.3,AISLED)
    p.cross(10.5,-2.6,71.,27.9,12.2,17.1)
    p.cross(10.6,-2.7,72.,13.3,20.7,28.6)
    p.nave(65.,.1,36.,12.,15.4,19.1)
    p.screen(-79.9,.1,3.8,28.6,26.1,33.4)
    p.tower(10.85,.1,16.2,42.2,44.)
    p=Plan(add,'tewkesbury',389068.,232443.,.48286,HONEY,'EA1/5')
    p.nave(-3.9,.4,90.,23.4,10.7,14.8)
    p.nave(-8.4,-.3,82.,12.5,16.5,20.7)
    p.cross(9.8,-.6,40.,13.4,14.1,18.8)
    p.nave(32.,-1.,26.,29.,8.4,11.7)
    p.nave(18.,15.1,21.,8.4,10.3,13.)
    p.screen(-49.2,-.1,3.2,24.,19.6,25.7)
    p.cross(-33.2,14.7,7.5,8.1,10.9,14.9)
    p.tower(9.85,-1.9,14.,40.5,45.)
    p=Plan(add,'bath',375123.,164768.,.12852,HONEY,'EA1/5')
    p.nave(.1,1.1,68.,25.5,10.6,14.5)
    p.nave(-.3,1.3,68.6,11.2,19.7,24.5)
    p.cross(6.5,1.,41.8,9.3,18.6,23.4)
    p.part(BELFRY,6.5,1.2,10.1,11.6,39.6,49.)
    p=Plan(add,'gloucester',383114.,218781.,-.19969,HONEY,'EA1/5')
    p.nave(-5.,.3,99.4,27.,12.6,16.2)
    p.nave(-21.,-.2,68.,13.,19.5,23.7)
    p.nave(28.1,.5,33.2,13.8,23.6,28.9)
    p.cross(8.1,.1,44.,13.,20.9,26.4)
    p.nave(56.1,.4,27.,10.7,13.7,17.9)
    p.cross(-46.,-16.,8.8,7.4,10.7,14.1)
    p.tower(8.75,-.15,15.2,53.4,69.)
    # The north cloister and its narrow chapter house retain a central court.
    for u in (-42.7,-1.3):p.part(CLOISTER,u,36.7,45.,6.,5.8,7.8,math.pi/2)
    p.part(CLOISTER,-22.,17.,41.7,6.2,6.5,9.)
    p.part(CLOISTER,-21.9,56.9,41.,6.1,5.,6.8)
    p.nave(13.1,32.6,25.,11.2,10.6,13.9)
    p=Plan(add,'wells',355142.,145886.,.07188,HONEY,'EA1/5')
    p.nave(-4.,-.3,99.,23.,10.8,14.1)
    p.nave(-4.1,.1,99.5,11.8,21.3,27.8,AISLED)
    p.cross(2.5,-.1,41.1,13.7,21.8,28.)
    p.cross(42.,-.1,33.8,8.7,9.1,12.6)
    p.nave(54.,-.2,24.6,12.7,12.8,16.3)
    p.screen(-53.,-.2,5.9,40.8,20.7,27.6)
    for d in (-1,1):p.tower(-49.2,-1.1+d*15.2,11.,37.25,38.75)
    p.tower(3.65,-1.1,14.,45.7,51.5)
    p.cross(-27.,15.4,9.8,8.7,10.3,14.1)
    p.part(CHAPTER,24.6,29.,22.5,22.5,18.8,21.7)
    p.nave(10.3,19.1,14.1,7.2,10.8,15.3)
    p=Plan(add,'worcester',385002.,254521.,.00112,HONEY,'EA1/5')
    p.nave(-.2,.7,122.,24.3,12.7,16.8)
    p.nave(-.4,.1,122.8,12.7,21.2,26.9,AISLED)
    p.cross(.1,.1,42.3,13.6,19.8,25.7)
    p.cross(37.4,.2,40.6,11.5,20.5,26.7)
    p.cross(-32.2,17.4,9.6,8.,7.2,9.9)
    p.tower(1.,-1.,14.4,50.5,60.)
    p.part(CLOISTER,-41.7,-34.,42.,6.1,5.9,8.8,1.61)
    p.part(CLOISTER,-8.7,-34.,41.,6.3,5.6,7.3,1.61)
    p.part(CLOISTER,-26.,-15.4,33.,5.8,5.8,8.3)
    p.nave(-24.,-56.,45.,15.,11.5,16.9)
    p.part(CHAPTER,3.5,-30.2,19.,19.,13.5,17.9)
    p=Plan(add,'stalbans',514517.,207055.,-.41786,PALE,'EA5')
    p.nave(-6.,-.6,139.,24.4,11.5,15.6)
    p.nave(-7.1,.1,140.8,11.9,21.5,26.9)
    p.cross(19.4,.1,56.1,13.9,21.2,26.8)
    p.nave(71.,-.7,27.,11.3,12.,16.4)
    p.screen(-75.4,-.3,4.3,27.,19.8,27.7)
    p.tower(20.3,-.2,15.6,42.,44.2)
    p=Plan(add,'guildford',498521.,150046.,-.0256,BRICK,'EA5')
    p.nave(-25.7,.45,58.,20.1,15.,19.1)
    p.nave(23.,-.12,57.,26.4,9.6,13.9)
    p.nave(-9.1,.23,92.,12.3,19.7,23.8)
    p.nave(46.5,.4,22.,11.,7.9,10.8)
    p.cross(2.,.1,30.4,11.9,13.,16.4)
    p.tower(2.6,-1.,13.7,47.5,52.2)
    p=Plan(add,'redcliffe',359125.,172313.,-.16086,HONEY,'EA5')
    p.nave(-3.8,.2,61.,21.6,11.,14.3)
    p.nave(-4.7,.1,60.2,10.1,16.2,19.6)
    p.cross(3.5,-.9,38.5,12.2,15.4,19.6)
    p.nave(31.,-.9,16.,9.5,9.2,12.9)
    p.spire(-28.5,8.,10.6,34.8,84.)
    # The old Coventry crossing no longer has a roof. Restrict the
    # Gothic model to the surviving, separately mapped western spire.
    p=Plan(add,'coventry',433562.5,278994.,-.03977,PALE,'EA5')
    p.spire(0,0,11.2,45.,90.)
    p=Plan(add,'christchurch',451549.,205977.,.029,HONEY,'EA5')
    p.nave(-3.,-3.4,48.,20.3,9.9,13.7)
    p.nave(-1.1,-2.8,54.,9.8,13.8,17.8)
    p.cross(-1.7,-.3,36.9,11.3,13.1,17.8)
    p.nave(10.,12.4,22.,9.8,8.6,11.3)
    p.spire(-1.5,-2.1,9.,23.,43.9)
    p=Plan(add,'university',451608.,206272.,.22974,HONEY,'EA5')
    p.nave(-1.2,-3.6,51.,17.8,9.4,12.3)
    p.nave(-.2,-3.8,51.4,9.1,13.7,16.)
    p.nave(4.9,8.2,39.,10.3,8.4,10.5)
    p.spire(2.3,7.9,8.6,27.7,54.86)
    p=Plan(add,'magdalen',452087.09,206160.11,-.69,HONEY,'EA5')
    p.tower(0,0,9.75,35.3,43.89)
    p=Plan(add,'tom',451419.48,205984.33,.086,HONEY,'EA5')
    p.part(CUPOLA,0,0,10.7,10.2,21.6,45.75)
    p=Plan(add,'radcliffe',451592.65,206345.57,.025,HONEY,'EA5')
    p.part(CUPOLA,0,0,31.4,31.4,20.2,42.7)
    p=Plan(add,'peterborough',519408.,298645.,.02705,HONEY,'EA5')
    p.nave(1.5,.5,131.,25.7,12.1,15.6)
    p.nave(-2.,.2,123.,13.5,22.5,29.3,AISLED)
    p.cross(17.6,-.1,58.,14.6,22.4,28.5)
    p.nave(61.,.3,17.,24.8,9.5,12.8)
    p.part(SCREEN,-67.1,1.5,5.9,44.5,28.3,36.9,0.,ROSE)
    p.tower(-58.8,13.4,11.1,34.9,39.2)
    p.tower(-58.7,-10.8,11.2,29.5,31.1)
    p.tower(17.1,.6,15.2,39.4,43.59)
    p=Plan(add,'leicester',458497.,304455.,.45077,PALE,'EA5')
    p.nave(-4.2,1.3,40.9,26.,7.2,10.4)
    p.nave(-6.3,2.7,36.1,10.3,10.8,14.2)
    p.nave(18.3,-2.9,13.3,22.6,6.4,9.1)
    p.cross(4.3,1.6,26.,8.9,9.5,12.8)
    p.spire(4.4,3.3,9.4,32.5,67.06)
    p=Plan(add,'bristol',358356.,172690.,.07313,HONEY,'EA5')
    p.nave(-4.3,-.45,80.6,24.6,14.,17.4)
    p.nave(1.7,-.5,92.4,11.7,16.1,19.6)
    p.cross(1.9,-.2,36.9,12.7,14.9,18.9)
    p.nave(32.1,-15.1,8.8,9.6,10.9,14.3)
    p.tower(-1.3,-.8,12.7,35.6,38.9)
    for sign in (-1,1):p.tower(-39.4,-.25+sign*8.5,8.6,30.4,34.2)
    p=Plan(add,'derby',435236.,336508.,.13145,PALE,'EA5')
    p.nave(-1.6,1.,45.8,25.1,12.9,16.1)
    p.nave(21.,-.6,11.2,28.1,9.3,13.2)
    p.tower(-29.1,1.,10.2,54.2,64.62)
    p=Plan(add,'grantham',491491.,336144.,.31903,HONEY,'EA5')
    p.nave(.1,-1.2,60.5,26.2,9.3,13.3)
    p.nave(3.3,-1.4,54.4,9.5,12.,14.7)
    p.cross(-4.8,-.5,39.4,7.7,10.5,13.2)
    p.spire(-26.,-1.7,11.,31.8,85.95)
    p=Plan(add,'hereford',350998.,239790.,-.05633,GREY,'EA1/5')
    p.nave(-6.8,-.3,86.6,24.9,10.5,14.3)
    p.nave(-11.5,-.6,77.1,11.7,17.8,23.6)
    p.cross(1.,-.1,45.,14.6,17.,22.2)
    p.cross(29.2,-1.,34.5,11.4,10.5,15.4)
    p.cross(-21.6,17.1,13.6,6.7,8.4,11.8)
    p.nave(44.3,-.2,19.6,10.9,15.1,19.6)
    p.tower(.1,-1.2,16.1,41.2,47.6)
    # The Norman towers are the transepts, with one uninterrupted nave.
    p=Plan(add,'exeter',292110.,92548.,-.13944,HONEY,'EA1/5')
    p.nave(-2.3,-.4,108.1,23.6,11.3,15.7)
    p.nave(-6.85,-.1,99.7,12.9,21.9,28.5,AISLED)
    p.nave(52.,-.4,26.5,12.4,11.4,14.9)
    p.screen(-55.4,-.2,3.7,26.4,17.9,23.)
    p.cross(-26.6,13.7,7.3,7.1,10.6,14.)
    p.cross(-51.2,14.1,7.5,7.6,11.,14.6)
    for d in (-1,1):
        p.cross(20.,-.3+15.2*d,9.5,7.6,12.7,15.8)
        p.tower(-5.65,.65+17.25*d,12.9,37.3 if d<0 else 36.5,44.2)
    # The west tower at Mathern lies in the Welsh supplement. The OS
    # roof truncates its north aisle, so use the detailed mapped outline.
    p=Plan(add,'mathern',352308.,190881.,.29744,GREY,'DMW5')
    p.nave(6.,-.1,15.9,15.4,4.3,6.55)
    p.nave(11.8,.1,27.6,7.,6.,8.45)
    p.nave(17.1,-5.,7.9,3.45,4.1,5.5)
    p.cross(3.1,-9.1,4.4,4.15,3.1,4.65)
    p.tower(-4.48,.55,6.2,18.7,20.25)
    p.part(ROUND,-1.78,3.96,2.5,2.5,19.6,20.38)
    p=Plan(add,'kings',544731.,258395.,.13551,PALE,'EA5')
    p.nave(1.,-.1,75.,23.,9.3,11.4)
    p.nave(-.3,.1,93.2,16.1,26.5,29.,STONE)
    for u in (-47.1,46.5):
        for v in (-8.,8.2):p.spire(u,v,3.55,36.5,44.5)
    p=Plan(add,'stjohns',544798.,258786.,-.4618,PALE,'EA5')
    p.nave(3.4,-.1,55.9,13.3,16.,22.7,STONE)
    p.cross(-19.,-.2,24.2,11.5,12.5,16.8)
    p.tower(-17.9,-.1,13.5,39.5,45.)
    p=Plan(add,'trinity',544779.,258692.,-.01193,HONEY,'EA5')
    p.nave(-.2,-.3,65.3,11.8,13.2,16.4,STONE)
    p=Plan(add,'allsaints',545177.,258792.,-.22861,PALE,'EA5')
    p.nave(-1.7,-1.,34.1,15.3,8.3,13.5)
    p.spire(14.5,2.9,7.9,23.,53.)
    estates(add)

def estates(add):
    # OSM outlines resolve the turrets on Broadway Hill and the tiny
    # footprint on Folly Hill. Both tips stand above their 5 m returns.
    p=Plan(add,'broadway',411366.,236212.,0.,HONEY,'OSM + EA5')
    p.part(ROUND,.36,.11,8.7,8.7,16.2,16.9,flags=STONE)
    for u,v in ((-4.9,.13),(3.21,-4.37),(3.11,4.99)):
        p.part(ROUND,u,v,2.74,2.74,19.25,20.,flags=STONE)
    p=Plan(add,'faringdon',429739.66,195654.12,.019,RED,'OSM + EA5')
    p.part(KEEP,0,0,4.58,4.85,30.55,31.7,flags=STONE)

    # Warwick. The towers follow the uneven bank down to the river.
    # EA ground here represents the bank, not the foot of the inner
    # caisson. Recover the surveyed skyline rather than adding a second
    # cliff's height beneath Caesar's Tower.
    p=Plan(add,'warwick',428400.,264675.,0.,GREY,'EA5')
    def run(x,y,X,Y,w,top,kind=KEEP):
        p.part(kind,(x+X)/2.,(y+Y)/2.,math.hypot(Y-y,X-x),w,top-.74,top,math.atan2(Y-y,X-x))
    for q in ((4,66,-29,42,2.7,10.4),(-29,43,-35,48,3.4,6.9),
              (-35,48,-49,33,2.9,6.7),(-49,33,-41,27,3.2,6.3),
              (-41,28,-58,8,2.55,7.),(-58,9,-65,-14,2.6,5.5),
              (-65,-13,-73,-35,2.8,4.3),(-73,-35,-62,-36,2.8,4.3),
              (-62,-35,-56,-47,2.7,5.6),(-56,-47,-32,-52,2.5,8.6),
              (-32,-52,-12,-56,3.6,9.4),(6,66,41,48,3.,12.3),
              (39,47,66,27,10.6,9.),(66,25,57,5,3.3,10.7)):
        run(*q)
    for u,v,diameter,top in ((3.77,66.25,12.7,29.),(66.2,22.8,10.6,26.4),
                             (68.2,25.6,5.7,26.8),(68.4,20.8,5.5,26.3),
                             (-35.2,50.4,7.9,7.),(-50.25,33.4,7.5,6.5)):
        p.part(ROUND,u,v,diameter,diameter,top-.89,top)
    run(34,43,42,50,14.,19.8)
    run(40,49,51,62,7.9,10.2)
    run(-34,-52,-26,-54,7.9,11.6)
    run(-12,-59,52,5,14.3,13.3,HALL)
    run(-3,-26,21,-2,8.4,14.4,HALL)
    run(0,-33,27,-6,12.1,16.2,HALL)
    run(-13,-57,-3,-47,13.9,17.,HALL)
    run(40,5,57,8,8.4,12.7,HALL)

    # The palace grid is rotated 31.86 degrees from east. The two
    # light wells in the main block and both service courts stay open.
    p=Plan(add,'blenheim',444100.,216100.,.556,HONEY,'EA5')
    def hall(u,v,l,w,h,cap=.84,flags=0):
        p.part(HALL,u,v,l,w,h,h+cap,flags=STONE|flags)
    hall(-4.5,-58.9,99.,12.4,15.4)
    hall(-4.7,-41.4,39.,14.3,18.7)
    hall(-4.75,-53.1,39.,10.4,18.15)
    hall(-4.75,-64.3,17.5,13.5,19.25,4.25,AISLED)
    hall(-4.6,-38.1,17.5,24.5,24.3,3.2,AISLED)
    for sign in (-1,1):
        u=-4.55+sign*42.35
        hall(u,-39.,14.8,54.,16.1)
        hall(-4.55+sign*26.,-35.6,21.9,11.3,14.9)
        hall(u,-17.8,13.2,14.2,22.3,2.2,ROSE)
        hall(u,-62.3,13.4,12.3,21.45,2.35,ROSE)
        hall(-4.55+sign*46.8,3.8,6.1,30.2,9.5)
    for q in ((-67.3,39.1,18.1,62.3,11.9),(-94.,64.2,43.,12.1,6.1),
              (-111.4,54.8,13.1,25.9,6.2),(-95.,20.,37.,7.1,5.1),
              (-116.4,30.1,10.1,10.2,6.3),(-70.,39.,8.8,12.3,16.8),
              (52.7,40.9,10.8,62.4,10.9),(85.2,17.5,82.8,15.1,7.2),
              (85.2,65.3,81.,14.8,6.2),(120.7,41.8,11.4,46.,7.8),
              (54.3,40.7,13.7,10.8,15.1),(119.5,40.8,12.1,10.6,14.3)):
        hall(*q)

def windsor(add):
    # The long castle wings follow the OS outlines. Heights are sampled
    # from the local EA composite, independently of the flanking towers.
    # Coordinates relative to E497000 N177000 keep the courtyard legible.
    def wing(x,y,X,Y,w,h,top,kind=HALL,uid='w23580556'):
        add(uid,497000+(x+X)/2.,177000+(y+Y)/2.,math.atan2(Y-y,X-x),math.hypot(X-x,Y-y),w,h,top,
            kind,STATIC|REPLACE|SURVEY,GREY if kind==HALL else PALE,'EA5 Windsor')
    for q in (
        (31,-3,46,-17,6,8.2,9.),(46,-17,70,-25,15,14.4,15.3),
        (63,-25,165,-31,18.6,15.9,16.8),(159,-28,170,-14,21.,14.6,15.5),
        (166,-31,184,69,19.5,15.8,16.7),(176,55,182,83,25.,19.,20.),
        (62,79,175,71,44.,17.7,18.8),(92,80,145,76,19.,22.8,23.8),
        (13,90,67,95,10.,13.2,14.),(19,92,20,54,12.,13.3,14.),
        (20,51,37,60,11.,14.4,15.3),(13,40,24,62,7.,11.,11.7),
        (-260,-3,-248,-5,11.,12.,12.9),(-260,-3,-234,-48,10.,11.1,12.),(-235,-48,-202,-84,7.,7.7,8.4),
        (-233,-46,-196,-26,7.7,7.4,8.1),(-202,-84,-155,-74,10.,10.6,11.4),
        (-156,-75,-106,-45,9.5,8.4,9.2),(-109,-47,-65,-12,8.6,8.1,8.8),
        (-67,-11,-44,-25,11.,9.5,10.2),(-228,27,-179,47,7.,10.3,11.),
        (-176,50,-79,68,11.,11.7,12.4),(-83,68,-79,30,12.,9.3,10.),
        (-157,50,-151,31,8.2,9.7,10.4),(-150,32,-79,45,10.,9.7,10.4),
        (-84,58,-72,58,7.,7.6,8.3),
        (-136,54,-126,14,8.7,7.8,8.5),(-107,56,-102,20,8.,7.6,8.3)):
        wing(*q)
    wing(-197,-9,-126,8,22.,11.6,14.,NAVE,'w1162821758')
    wing(-198,-9,-127,8,11.4,16.7,19.7,NAVE,'w1162821758')
    wing(-158,-17,-165,14,10.,14.7,17.5,NAVE,'w1162821758')
    wing(-192,-18,-156,-12,6.8,8.8,11.5,NAVE,'w1162821758')
    wing(-124,8,-97,14,10.5,11.6,14.4,NAVE,'w131189024')

def station(x,y):
    # Centre and base diameter come from the surviving mapped footprints.
    # Limit this layer to reviewed power stations, never reconstruct from
    # an old survey print where the current map has removed a shell.
    for name,e,n,r,h in (('Willington',431090,328930,300.,91.44),('Ratcliffe',449900,329940,360.,110.),
                         ('Drax',466343,427080,800.,114.),('West Burton',478880,385380,220.,106.68)):
        if math.hypot(x-e,y-n)<r:return name,h
