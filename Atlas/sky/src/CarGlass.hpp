// Cabin and roof. All pieces meet on the same two tumblehome curves.
inline V Car::post(double sign,double u,double t,double offset)const{
    double x=mix(tail,nose,u),y=mix(rr,rf,u);
    double roll=std::sin(M_PI*t);
    double line=(a.has(Bubble)?.059:retro||bus?.021:.042)*std::sin(M_PI*u);
    double rise=(retro||bus?.013:.024)*(1.-.57*std::abs(2.*u-1.));
    return {mix(x,y,t)+(2.*u-1.)*(bus?.015:retro?.021:.033)*roll,
            sign*(mix(width(x,1.),rw,t)+rise*roll+offset),
            mix(belt(x),rv+line,t)};
}
inline V Car::windshield(double sign,double y,double v,double offset)const{
    bool front=sign>0;
    V outer=post(1.,front?1.:0.,v);
    const double glassBend=retro?.01:bus?.017:.027;
    const double lead=(1.-v)*cowlLead(sign)+glassBend*std::sin(v*M_PI);
    const double rise=mix(scuttleRise(sign)*transverse(y,sign),.033*(1.-y*y),v);
    return {outer.x+sign*(lead*(1.-y*y)+offset),y*outer.y,outer.z+rise};
}
inline V Car::roofAt(double along,double y,double raised)const{
    auto p=post(1.,along,1.);
    double shape=std::sin(along*M_PI);
    double height=large?hb+.025*shape:p.z;
    double ends=large?.176*sq(along*along*along)-.057*sq((1.-along)*(1.-along)):.0;
    double peak=top-hb-.033-(large?.025:a.has(Bubble)?.059:retro||bus?.021:.042);
    double bend=shape*(.77+.23*shape);
    return {p.x-ends,p.y*y*(large?.937:1.),height+.033*(1.-y*y)+
        peak*(1.-std::pow(y,6.))*bend+raised};
}
inline double Car::door(double t)const{
    // In a van the front door tapers at the A post. On a hatch the B
    // post slopes gently forward, independently of the rear hatch angle.
    double x=awning+(bus?-.023:retro?.008:.054)*t;
    double l=post(1.,0.,t).x,h=post(1.,1.,t).x;
    return std::clamp((x-l)/(h-l),.204,bus?.894:.775);
}
inline void Car::cabin(){
    if(cabrio)return;
    for(double s:{-1.,1.}){
        if(oldGlass()){quarterLights(s);continue;}
        V view{0,s,0};
        int n=fine()?8:3;
        double v0=bus?.068:flatbed?.093:rough?.128:a.has(Boot)?.105:.113;
        double v1=bus?.883:rough?.894:.902;
        auto light=[&](double t,double h){
            if(bus||flatbed||retro)return h;
            // A shallow kick towards the C post. Carry the complete
            // lower trim line around the upsweep of the rear window.
            double rear=1.-curve((t-.057)/.222);
            double drop=curve(h/v0)*(1.-curve((h-v0)/.62));
            return h+rear*drop*(a.has(Wagon)?.032:rough?.123:.079);
        };
        auto face=[&](double t,double h){return post(s,t,light(t,h));};
        double d0=door(v0),d1=door(v1);
        double al=bus?.032:retro?.029:.045;
        double cf=bus?.033:retro?.047:a.has(Boot)?.071:tiny?.094:rough?.108:.096;
        double ct=bus?.041:retro?.064:a.has(Boot)?.189:swift?.217:a.has(Wagon)?.127:.171;
        if(flatbed){cf=.046;ct=.079;}
        double pillar=(bus?.036:.059)/(nose-tail);
        P toptrim=a.has(DarkRoof|TwoTone)?roofPaint():body;
        P upper=bus&&a.has(TwoTone)?roofPaint():body;
        P casing=retro?tin:seal;
        // Surround, side lights and B pillar are adjoining regions of a
        // sheet. No overlay of a second large plane in front of the glass.
        panel(face,0.,0.,1.,v0,n,1,view,upper);
        panel(face,0.,v1,1.,1.,n,1,view,toptrim);
        ribbon(face,1.-al,v0,1.,v0,1.,v1,1.-al*1.147,v1,2,fine()?4:1,view,toptrim);
        ribbon(face,d0+pillar,v0,1.-al,v0,1.-al*1.147,v1,d1+pillar,v1,
            fine()?5:2,fine()?4:1,view,glazing,glass);
        if(bus&&(van||a.has(Crew)||!a.has(GlassBack))){
            double u0=a.has(Crew)?.366:d0-pillar;
            double u1=a.has(Crew)?.357:d1-pillar;
            ribbon(face,0.,v0,u0,v0,u1,v1,0.,v1,n,fine()?4:1,view,upper);
            if(a.has(Crew)){
                ribbon(face,u0,v0,d0-pillar,v0,d1-pillar,v1,u1,v1,4,3,view,privacy,glass);
            }
        }else{
            ribbon(face,0.,v0,cf,v0,ct,v1,0.,v1,fine()?4:2,fine()?4:1,view,upper);
            ribbon(face,cf,v0,d0-pillar,v0,d1-pillar,v1,ct,v1,fine()?6:2,fine()?4:1,view,
                   retro?glazing:privacy,glass);
        }
        ribbon(face,d0-pillar,v0,d0+pillar,v0,d1+pillar,v1,d1-pillar,v1,1,fine()?4:1,
            view,retro||flatbed?body:bus?upper:ceramic,retro||bus?paint:blacktop);
        if(large){
            auto extension=[&](double t,double u){
                V p=post(s,t,1.);
                V target=roofAt(t,s);
                return V{mix(p.x,target.x,u),mix(s*rw,target.y,u)+s*.024*std::sin(M_PI*u),mix(p.z,target.z,u)};
            };
            skin(extension,n,fine()?3:1,view,upper);
        }
        if(!fine())continue;
        auto sealLine=[&](double u,double v){return post(s,u,light(u,v),.006);};
        double begin=bus&&!a.has(GlassBack|Crew)?d0:cf;
        double beginT=bus&&!a.has(GlassBack|Crew)?d1:ct;
        panel(sealLine,begin,v0-.028,1.-al+.012,v0+.009,n,1,view,casing,blacktop);
        panel(sealLine,beginT,v1-.019,1.-al,v1+.009,n,1,view,casing,blacktop);
        if(!retro&&!bus&&!a.has(DarkRoof))panel(sealLine,begin,v0-.035,1.-al,v0-.022,n,1,view,rail,steel);
        ribbon(sealLine,1.-al-.011,v0,1.-al+.007,v0,1.-al*1.147+.006,v1,1.-al*1.147-.013,v1,
            1,5,view,casing,blacktop);
        if(bus&&!a.has(GlassBack|Crew))continue;
        double shift=retro?.023:.051;
        if(!a.has(Three|Crew|Tub)&&!van){
            if(bus){
                for(int k=1;k<3;k++){
                    double t=k/3.;
                    ribbon(sealLine,d0*t-.022,v0,d0*t+.022,v0,d1*t+.022,v1,d1*t-.022,v1,
                        1,4,view,ceramic,blacktop);
                }
            }else if(a.has(Wagon|Offroad)||a.length>4.4){
                double s0=mix(cf,d0,.249),s1=std::max(ct+.026,mix(ct,d1,.132));
                ribbon(sealLine,s0-.019,v0,s0+.018,v0,s1+.027,v1,s1-.025,v1,1,4,view,
                       retro?upper:ceramic,retro?paint:blacktop);
            }
        }
        // Little quarterlight in the long sloping corner ahead of a mirror.
        if((a.nose-a.toe)>.658)ribbon(sealLine,1.-al-shift*1.49,.067,1.-al-shift*1.27,.067,
            1.-al-.005,.602,1.-al-.016,.612,1,3,view,seal,blacktop);
    }
}
inline void Car::screens(){
    for(double s:{-1.,1.}){
        bool front=s>0.;
        if(!front&&cabrio)continue;
        auto paneAt=[&](double u,double v){return windshield(s,u,v);};
        bool blank=!front&&bus&&!a.has(GlassBack);
        size_t firstPane=parts.size();
        P cap=a.has(TwoTone)&&bus?roofPaint():body;
        V view{s,0.,0.};
        double edge=bus?.908:front?.933:.902;
        double left=front?(oldGlass()?.096:.076):flatbed?.176:.139;
        double high=bus?.889:oldGlass()?.895:.914;
        int n=fine()?10:4;
        if(blank){
            panel(paneAt,-1.,0.,1.,1.,n,fine()?5:2,view,cap);
        }else{
            panel(paneAt,-1.,0.,1.,left,n,1,view,cap);
            panel(paneAt,-1.,high,1.,1.,n,1,view,cabrio?ceramic:roofPaint());
            for(double side:{-1.,1.})
                panel(paneAt,edge*side,left,side,high,fine()?2:1,fine()?4:1,view,
                    a.has(DarkRoof)?roofPaint():cap);
            panel(paneAt,-edge,left,edge,high,n,fine()?4:2,view,front?screen:privacy,glass);
            passengerGlass(firstPane,front?elements::frontGlass():elements::backGlass());
        }
        if(large){
            auto extra=[&](double y,double t){
                auto b=paneAt(y,1.),p=roofAt(front?1.:0.,y);
                return scaled(b,p,t)+V{s*.032*std::sin(M_PI*t),y*.024*std::sin(M_PI*t),0.};
            };
            panel(extra,-1.,0.,1.,1.,n,fine()?4:1,view,cap);
        }
        if(!fine())continue;
        auto trim=[&](double u,double v){return windshield(s,u,v,.008);};
        if(!front&&bus&&!a.has(Forward))panel(trim,-.011,0.,.011,1.,1,5,view,seal,blacktop);
        if(blank)continue;
        panel(trim,-edge,left-.016,edge,left+.035,n,1,view,ceramic,blacktop);
        panel(trim,-edge,high-.027,edge,high+.015,n,1,view,ceramic,blacktop);
        for(double side:{-1.,1.})panel(trim,(edge-.023)*side,left,(edge+.008)*side,high,
            1,5,view,ceramic,blacktop);
        if(!front){
            if(!oldGlass())panel(trim,-.271,high-.034,.271,high+.007,4,1,view,cherry,lens);
            if(!a.has(Boot|Tub|Old|Commercial))ribbon(trim,-.14,left+.066,.582,left+.077,
                        .57,left+.108,-.136,left+.097,5,1,view,soot,blacktop);
        }else for(int j=0;j<2;j++){
            double start=-.031-.78*j;
            ribbon(trim,start,.178,start+.707,.101,start+.717,.123,start,.207,6,1,view,soot,blacktop);
            ribbon(trim,start+.27,.09,start+.479,.128,start+.469,.145,start+.24,.094,3,1,view,rubber,blacktop);
        }
    }
}
inline void Car::roof(){
    if(cabrio)return;
    bool sky=a.has(Sky);
    auto panelAt=[&](double x,double y){return roofAt(x,y);};
    auto zone=[&](double x,double z,double y,double v,P c,float k,int nx,int ny){
        panel(panelAt,x,z,y,v,nx,ny,{0,0,1},c,k);
    };
    if(!sky)zone(0.,-1.,1.,1.,roofPaint(),paint,fine()?8:3,fine()?10:5);
    else{
        zone(.127,-.854,.968,.854,ceramic,glass,fine()?8:3,fine()?10:4);
        zone(0.,-1.,.127,1.,roofPaint(),paint,2,fine()?10:4);
        zone(.968,-1.,1.,1.,roofPaint(),paint,1,fine()?10:4);
        for(double s:{-1.,1.})zone(.127,.854*s,.968,s,roofPaint(),paint,fine()?8:3,2);
    }
    if(!fine())return;
    for(double s:{-1.,1.}){
        auto seam=[&](double x,double y){return roofAt(x,y,.004);};
        panel(seam,.018,.908*s,.99,.94*s,9,1,{0,0,1},tint(pane,.745),blacktop);
    }
    if(!bus&&!flatbed&&!retro){
        auto foot=roofAt(.125,0.,-.006);
        if(a.has(Sky)||swift||a.cut.face==Design::Slot||rough){
            for(double s:{-1.,1.}){
                V x=foot+V{-.06,s*.035,.004},y=foot+V{.11,s*.021,.014},z=foot+V{-.023,0,.085};
                tri(x,y,z,roofPaint(),paint);
                tri(x,foot+V{-.06,0,.012},z,pane,paint);
            }
        }else{
            rod(foot,foot+V{-.109,0,.131},.005,rubber,blacktop,5);
            rod(foot,foot+V{-.022,0,.031},.021,slate,blacktop,6,true);
        }
    }
    if(!a.has(Boot|Tub|Old)&&!bus){
        // Short lip over the tailgate with a separate high brake lamp.
        auto lip=[&](double t,double u){
            V x=roofAt(.016,u);
            return x+V{-(swift?.206:rough?.182:.151)*t,-u*.008*t,t*(swift?.032:.011)};
        };
        panel(lip,0.,-.96,1.,.96,1,10,{0.,0.,1.},roofPaint());
        // Close the spoiler ends and underside into the tailgate glass.
        auto below=[&](double x,double y){
            return lip(x,y)-V{0.,0.,.021+.032*(1.-x)};
        };
        panel(below,0.,-.96,1.,.96,1,8,{0,0,-1},tint(roofPaint(),.63));
        for(double s:{-.96,.96})
            polygon(lip(0.,s),lip(1.,s),below(1.,s),below(0.,s),tint(roofPaint(),.91));
        for(int i=-5;i<5;i++){
            V x=lip(1.,i*.192),y=lip(1.,(i+1)*.192);
            polygon(x,y,y-V{0,0,.021},x-V{0,0,.021},std::abs(i+.5)<1.6?red:pane,paint);
        }
    }
}

