// Included within groundfleet::cars. Hardware stays on the same model at
// all camera angles. Only details smaller than the projected pixel are culled.
inline void Car::ellipsoid(V mid,V radius,P c,float material,int n,int rings,double tilt){
    auto xy=[&](V p){
        return V{p.x*std::cos(tilt)-p.z*std::sin(tilt),p.y,p.x*std::sin(tilt)+p.z*std::cos(tilt)};
    };
    auto at=[&](int i,int j,V k){
        double a=2.*M_PI*i/n,b=-M_PI*.5+M_PI*j/rings;
        return xy({std::cos(a)*std::cos(b)*k.x,std::sin(a)*std::cos(b)*k.y,std::sin(b)*k.z});
    };
    V inv{1./radius.x,1./radius.y,1./radius.z};
    for(int i=0;i<n;i++)for(int j=0;j<rings;j++){
        V p=mid+at(i,j,radius),q=mid+at(i+1,j,radius),v=mid+at(i+1,j+1,radius),u=mid+at(i,j+1,radius);
        strip(p,q,v,u,at(i,j,inv).unit(),at(i+1,j,inv).unit(),at(i+1,j+1,inv).unit(),
            at(i,j+1,inv).unit(),c,material);
    }
}
inline void Car::fittings(){
    if(a.has(Spare)){
        V mid{back-.081,0.,edge+.111};
        auto axle=[&](double x,double y,double radius,P c,float kind){
            rod(mid+V{x,0,0},mid+V{y,0,0},radius,c,kind,fine()?20:9,true);
        };
        axle(.119,-.108,r,tyre,blacktop);
        axle(-.105,-.121,r*.908,rubber,blacktop);
        axle(-.12,-.145,r*.564,retro?body:rail,steel);
        if(fine()){
            axle(-.141,-.164,.086,slate,steel);
            for(int i=0;i<7;i++){
                double p=i*(2.*M_PI/7.);
                V hub=mid+V{-.142,.139*std::sin(p),.139*std::cos(p)};
                rod(hub,hub-V{.008,0,0},.034,coal,blacktop,6,true);
            }
        }
    }
    // Shoulder seam, door shuts, wheel-arch overlap, grab handles and
    // repeated fittings. Project trims back to the curved pressings.
    for(double s:{-1.,1.}){
        auto fold=[&](double x,double z){return flank(s,x,z,.012);};
        V view{0,s,0};
        double split=mix(tail,nose,door(0.));
        double backdoor=mix(tail,nose,flatbed?.054:retro?.091:a.has(Wagon|Offroad)?.179:.142);
        double doorFront=nose-(bus?.065:.179);
        bool pair=!a.has(Three|Commercial);
        double centre=(doorFront+split)*.5;
        if(fine()){
            auto lower=[&](double x){return std::max(chine+.154+.016*(x+.496),low(x,.034)+.017);};
            auto seam=[&](double x,double bend,double forward){
                auto path=[&](double u,double v){
                    const double f=clamp01(v*1.59);
                    double w=x+bend*sq(1.-f)+forward*std::sin(M_PI*v);
                    w+=(bus?.011:.008)*(u-.5);
                    return flank(s,w,mix(lower(w),belt(w)-.002,v),.007);
                };
                skin(path,1,10,view,tint(body,.467),blacktop);
            };
            seam(doorFront,-.051,.009);
            if(!a.has(Three))seam(split,.019,-.014);
            seam(a.has(Three)?std::min(split-.086,doorFront-1.002):bus?tail+.106:backdoor,
                a.has(Three)?.027:bus?.01:.178,-.013);
            auto crease=[&](double x,double v){
                double beltGap=mix(rough?.092:.088,.132,clamp01((x-tail)/(nose-tail)));
                double z=mix(belt(x)-beltGap,edge-.118-.09*x/(front-back),retro?.16:.29);
                // A pressed seam dies into the wing before the wheel arch.
                z=std::min(belt(x)-.017,std::max(z,low(x,.034)+.015));
                return flank(s,x,z+.007*v,.004);
            };
            if(!retro&&!blue&&!bus&&a.cut.face!=Design::Stream)
                panel(crease,std::max(base+.206,-ax-.242),0.,std::min(toe-.268,ax+.073),1.,25,1,view,tint(body,.842));
            auto moulding=[&](double x,double v){
                double z=chine+.126+.043*v+((x+.496)*.016);
                return flank(s,x,z,.007+.015*std::sin(v*M_PI));
            };
            panel(moulding,-ax+arch+.014,0.,ax-arch-.014,1.,9,2,view,
                  bus||rough||retro?bump:tint(body,.837),retro?steel:paint);
            auto handle=[&](double x,bool back){
                double z=std::max(belt(x)-.106,low(x,.022)+.051);
                V p=flank(s,x,z);
                if(a.has(Electric)){
                    panel(fold,x-.096,z-.017,x+.081,z+.011,2,1,view,slate,blacktop);
                    return;
                }
                // A small pressed recess with a separate metal pull.
                for(int k=0;k<8;k++){
                    auto q=[&](int j){
                        double v=j*M_PI*.25;
                        return flank(s,x+.083*std::cos(v),z+.028*std::sin(v),.006);
                    };
                    tri(p+V{0,.005*s,0},q(k),q(k+1),tint(body,.642),blacktop);
                }
                double lift=bus?.032:.025;
                V start=p+V{-.072,s*lift,.007},end=p+V{.077,s*lift,.01};
                P tone=bus?coal:retro?tin:tint(body,1.137);
                rod(start,end,bus?.019:.014,tone,retro?steel:paint,4,true);
                for(V t:{start,end})rod(t,t+V{0,-s*lift*1.33,0},.014,tone,paint,4);
                if(!back&&retro)rod(p+V{-.104,0,0},p+V{-.104,s*.014,0},.017,rail,steel,6,true);
            };
            handle((a.has(Three)?std::min(split-.086,doorFront-1.002):split)+.169,false);
            if(pair)handle(std::max(backdoor+.145,-ax+.016),true);
            if(bus)handle(split-.123,true);
            if(rough&&!a.has(Wagon)){
                double l=-ax+arch+.057,h=ax-arch-.046;
                if(large||retro||flatbed||a.cut.face==Design::Slit){
                    // Brackets carry the dark running board. The trim is
                    // only the thin rolled edge, not a bright full tube.
                    for(double x:{l+.196,h-.192})
                        box({x,s*(w-.065),chine-.009},{.047,.097,.039},coal,blacktop);
                    box({(l+h)*.5,s*(w-.014),chine-.038},{(h-l)*.5,.079,.025},rubber,blacktop);
                    side(s*(w+.067),l+.042,h-.052,chine-.052,chine-.038,rail,steel);
                }else{
                    auto strip=[&](double x,double v){return flank(s,x,chine+.058+.016*v,.011);};
                    panel(strip,l,0.,h,1.,4,1,view,slate,blacktop);
                }
            }
            if(s<0&&!bus&&!flatbed){
                // Filler flap or a smaller charging socket.
                double x=std::min(-ax-.084,backdoor-.156);
                x=std::max(base+.097,x);
                if(a.has(Electric))x=std::min(toe-.274,ax+.027);
                double z=belt(x)-.103;
                if(z-low(x,.012)>=.079)for(int i=0;i<14;i++){
                    auto circle=[&](int j,double radius){
                        double t=j*2.*M_PI/14.;
                        return flank(s,x+radius*std::cos(t),z+radius*.849*std::sin(t),.006);
                    };
                    polygon(circle(i,.082),circle(i+1,.082),circle(i+1,.075),circle(i,.075),tint(pane,.53));
                }
            }
        }
        // A swept housing leaves a flat, rear-facing glass. The inboard
        // edge is thicker at the stalk, particularly on the van mirrors.
        double at=std::min(doorFront-.062,centre+(bus?.39:.35));
        double doorZ=belt(at);
        V anchor=flank(s,at,doorZ-.015,-.021);
        V m{at-.071,s*(w+(bus?.124:.067)),doorZ+(bus?.168:rough?.124:.108)};
        rod(anchor,m+V{.043,-s*.052,-.028},bus?.031:.022,soot,blacktop,5);
        double longAxis=bus?.102:rough?.115:.104;
        double shortAxis=bus?.136:rough?.068:.058;
        int n=fine()?10:6;
        auto atRim=[&](int i,double t,double k){
            const double v=2.*M_PI*(i+.5)/n;
            auto offset=[&](double t){return std::copysign(std::pow(std::abs(t),bus?.534:.704),t);};
            double y=longAxis*offset(std::cos(v))*k,z=shortAxis*offset(std::sin(v))*k;
            double sweep=bus?.13:.286;
            return m+V{t-y*sweep,s*y,z+y*.087};
        };
        P finish=bus||a.has(DarkRoof)||expedition()?coal:body;
        V face=m+V{-.058,0.,-.004};
        V front=m+V{.098,-s*.014,.003};
        for(int i=0;i<n;i++){
            V a=atRim(i,-.051,1.),b=atRim(i+1,-.051,1.);
            V p=atRim(i,.029,.955),q=atRim(i+1,.029,.955);
            bool lower=(i*2+1)>=n;
            if(fine()){
                V A=atRim(i,-.056,.852),B=atRim(i+1,-.056,.852);
                polygon(a,A,B,b,coal,blacktop);
                tri(A,face,B,P{104,124,136},glass);
            }else tri(a,face,b,slate,glass);
            polygon(a,b,q,p,lower?rubber:finish,lower?blacktop:paint);
            tri(p,q,front,lower?rubber:finish,lower?blacktop:paint);
        }
        if(fine()&&!bus&&!retro){
            rod(m+V{.087,.011*s,-.012},m+V{.013,.097*s,-.007},.005,tin,lens,4);
        }
    }
}
#include "CarCockpit.hpp"
inline void Car::bed(){
    // The tub starts at the actual C post of the double or single cab.
    // Leave the dark ribbed bed visible from above on the unladen pickups.
    double low=std::max(arch+r+.022,edge-.359);
    double l=tail-back;
    auto rim=[&](double t,double y){
        double x=mix(base,tail,t);
        return V{x-roundEnd(-1.,y)*bevel(-1.)*(1.-t),y*width(x,1.),belt(x)+.031*(1.-t)*(1.-y*y)};
    };
    for(double s:{-1.,1.}){
        panel(rim,0.,s*.879,1.,s,4,2,{0,0,1},rough?rubber:body,blacktop);
        auto inner=[&](double t,double k){
            V t0=rim(t,s*.879);
            return V{t0.x,t0.y,mix(low,t0.z,k)};
        };
        skin(inner,4,1,{0.,-s,0.},rubber,blacktop);
    }
    panel(rim,0.,-.88,.056,.88,2,6,{0,0,1},body);
    panel(rim,.936,-.88,1.,.88,1,6,{0,0,1},rubber,blacktop);
    upper(base-.062,tail,-.867*w,.867*w,low,coal,blacktop);
    end(base+.079,-.863*w,.863*w,low,edge+.041,rubber,blacktop);
    end(tail-.075,-.865*w,.865*w,low,edge+.056,rubber,blacktop);
    if(a.has(Cap)){
        double aw=w*.919,bh=belt(tail)+.006;
        Form::skin({base,tail-.051,aw,bh,.079},{base+.12,tail-.132,rw*.993,hb-.034,.105},body);
        Form::skin({base+.12,tail-.132,rw*.993,hb-.034,.105},
                   {base+.17,tail-.174,rw*.956,hb+.031,.137},body,paint,true);
        for(double sign:{-1.,1.}){
            auto panelAt=[&](double x,double t){
                return V{x,sign*(mix(aw,rw*.993,t)+.009),mix(bh,hb-.034,t)};
            };
            panel(panelAt,base+.298,.19,tail-.284,.835,2,2,{0.,sign,0.},privacy,glass);
            if(fine())panel(panelAt,base+l*.433,.19,base+l*.466,.835,1,2,{0.,sign,0.},rubber,blacktop);
        }
        auto rear=[&](double y,double t){return V{base+.12*t-.009,y,mix(bh,hb-.034,t)};};
        panel(rear,-rw*.796,.147,rw*.796,.861,2,2,{-1,0,0},privacy,glass);
        return;
    }
    if(fine()){
        for(int j=-6;j<=6;j++)box({.5*(base+tail),j*.109,low+.009},{(l-.257)*.5,.014,.011},bump,blacktop);
        for(double s:{-1.,1.})box({-ax,s*(w-.218),low+.044},{.389,.146,.045},rubber,blacktop);
    }
    if(a.has(Trades)){
        double xt=(base+tail)*.5;
        box({xt,-.313,low+.157},{l*.346,.289,.157},bump,steel);
        box({xt,-.313,low+.328},{l*.35,.306,.024},tin,steel);
        if(fine())for(double s:{-1.,1.})box({xt+l*.267*s,-.313,low+.349},{.044,.313,.033},slate,blacktop);
        box({tail-.391,.416,low+.172},{.21,.176,.17},band);
    }
    if(rack)for(double s:{-1.,1.}){
        double x=tail-.247;
        V crest{x-.087,.873*rw*s,hb-.066};
        rod({x,s*.816*w,edge+.042},crest,.049,rail,steel,9,true);
        rod({x-.627,s*.786*w,edge+.079},crest,.043,rail,steel,8,true);
        if(s<0.)rod(crest,{crest.x,-crest.y,crest.z},.048,rail,steel,9,true);
    }
}
inline void Car::work(){
    if(!fine()){
        if(a.has(Forward)){
            box({centre,0,top+.049},{.38*(rf-rr),rw*.727,.057},enamel);
        }
        if(a.has(Awning)&&large)for(double s:{-1.,1.}){
            auto window=[&](double u,double v){return post(s,u,v,.018);};
            panel(window,.117,.31,.389,.804,2,2,{0,s,0},privacy,glass);
        }
        if(van)for(double s:{-1.,1.}){
            auto groove=[&](double u,double t){return flank(s,u,belt(u)+t,.021);};
            panel(groove,tail+.18,-.143,tail+(nose-tail)*.505,-.108,3,1,{0,s,0},slate,blacktop);
        }
        return;
    }
    P cap=a.has(TwoTone)?roofPaint():body;
    for(double s:{-1.,1.}){
        auto ahead=[&](double u,double v){
            return std::clamp(u*door(v)/door(0.),.0,1.);
        };
        auto sideAt=[&](double t,double h){return post(s,ahead(t,h),h,.007);};
        auto off=[&](double t,double h){return post(s,ahead(t,h),h,.013);};
        auto view=V{0,s,0};
        double split=door(0.);
        if(a.has(Panel)){
            // Recess and reveal pressed around the slider. One third of
            // models carry a contrasting sign panel with original graphics.
            auto trim=tint(pane,.893);
            for(double t:{.068,split*.592,split-.041})
                panel(sideAt,t,.109,t+.006,.826,1,5,view,trim);
            for(double t:{.096,.819})
                panel(sideAt,.066,t,split-.036,t+.025,9,1,view,trim);
            if(a.has(Trades|Rack|Electric)){
                ribbon(sideAt,.101,.211,split-.063,.211,split-.139,.72,.101,.72,9,4,view,band);
                for(int k=0;k<3;k++){
                    double x=.133+.047*k;
                    ribbon(off,x,.282,x+.024,.282,x+.087,.648,x+.063,.648,2,3,view,body);
                }
                panel(off,.328,.498,split-.171,.589,5,1,view,body);
                panel(off,.328,.388,split-.208,.414,5,1,view,body);
            }
        }else if(a.has(Awning)&&large){
            ribbon(sideAt,.056,.134,split-.147,.134,split-.23,.305,.056,.239,8,2,view,band);
            panel(sideAt,.128,.389,.398,.871,5,4,view,privacy,glass);
            panel(sideAt,.462,.32,.576,.746,3,3,view,privacy,glass);
            panel(off,.277,.39,.285,.861,1,3,view,tin,steel);
        }
        // Slider shut, sill step and the lower side protector are
        // readable even on unlettered vans and on the shaded side.
        if(!retro){
            double door=mix(tail,nose,split),end=std::max(tail+.312,door-(a.has(Small)?1.01:1.328));
            auto lower=[&](double x,double y){return flank(s,x,y,.018);};
            auto panelEdge=[&](double u,double t){
                double x=end+.013*u;
                return lower(x,mix(std::max(chine+.112,low(x,.046)+.017),belt(x)-.008,t));
            };
            skin(panelEdge,1,6,view,tint(pane,.634),blacktop);
            panel(lower,-ax+arch+.013,chine+.136,ax-arch-.012,chine+.221,9,1,view,slate,blacktop);
            panel(lower,std::max(-ax+arch+.035,end),chine+.074,std::min(ax-arch-.018,door+.251),
                  chine+.113,8,1,view,tin,steel);
            auto slide=[&](double x,double z){return flank(s,x,belt(x)+z,.009);};
            panel(slide,tail+.181,-.126,tail+(nose-tail)*.552,-.097,17,1,view,coal,blacktop);
        }
    }
    if(!a.has(GlassBack)){
        auto seam=[&](double t,double u){return windshield(-1.,u,t,.011);};
        for(double s:{-1.,1.}){
            panel(seam,.119,.767*s,.818,.782*s,5,1,{-1,0,0},tint(cap,.739));
            for(double t:{.117,.818})panel(seam,t,.098*s,t+.017,.778*s,2,4,{-1,0,0},tint(cap,.764));
            for(double t:{.184,.877}){
                auto x=windshield(-1.,.848*s,t,.022);
                box(x,{.029,.065,.034},rubber,blacktop);
            }
            // One continuous light stack on the body below. No second
            // set of lamps on the hinges. The high brake light belongs
            // on the header, close to the centre of the door pair.
            panel(seam,.906,s*.016,.952,s*.294,1,3,{-1,0,0},red,lens);
            if(large){
                auto rib=[&](double u,double t){
                    V p=windshield(-1.,u*s,1.),q=roofAt(0.,u*s);
                    return scaled(p,q,t)+V{-.032*std::sin(M_PI*t)-.01,0.,0.};
                };
                panel(rib,.0,0.,.011,1.,1,4,{-1,0,0},slate,blacktop);
                panel(rib,.751,.0,.765,.86,1,4,{-1,0,0},tint(cap,.754));
            }
        }
    }
    if(a.has(TwoTone)){
        for(double s:{-1.,1.}){
            double x=mix(rr,rf,.651);
            box({x,.454*rw*s,top+.012},{.189,.153,.034},slate,blacktop);
        }
        if(retro){
            double span=rf-rr;
            // Moulded pop-top with chamfered corners, bead and roof vent.
            Rib lower{centre-.383*span,centre+.394*span,rw*.802,top+.008,.081};
            Rib trim{lower.aft+.018,lower.bow-.017,rw*.801,top+.034,.08};
            Rib lid{lower.aft+.076,lower.bow-.152,rw*.739,top+.144,.112};
            Form::skin(lower,trim,slate,blacktop);
            Form::skin(trim,lid,enamel,paint,true);
            box({centre-.573,0.,top+.148},{.242,.224,.009},tin,steel);
            box({centre-.573,0.,top+.163},{.217,.202,.012},ceramic,glass);
            for(double s:{-1.,1.})
                rod({centre-.913,s*.413,top+.149},{centre+.853,s*.413,top+.149},.016,enamel,paint,4,true);
        }
    }
}
inline void Car::racks(){
    if(flatbed)return;
    if(a.has(Awning)){
        double length=.438*(rf-rr);
        box({centre,rw*.973,top+.009},{length,.061,.059},enamel,paint,true);
        if(fine())for(double x:{centre-length,centre+length})
            box({x,rw*.973,top+.009},{.021,.063,.065},slate,blacktop,true);
        return;
    }
    if(a.has(Spare)&&!a.has(Rack))return;
    if(!a.has(Rail|Rack))return;
    double z=top+.068;
    bool laden=a.has(Box|Trades|Bike|Board|Rack);
    for(double s:{-1.,1.}){
        if(!laden){
            // Flush rails follow the curve of the outer edge of the roof
            // and lie on a continuous dark rubber footing.
            V last;
            int n=fine()?7:3;
            for(int i=0;i<=n;i++){
                double t=i/double(n);
                V p=roofAt(.044+.864*t,s*.823,.009+.018*std::sin(t*M_PI));
                if(i)rod(last,p,.019,rough&&a.has(DarkRoof)?slate:rail,steel,5);
                if(fine()&&i){
                    V base{0,0,.032};
                    polygon(p,last,last-base,p-base,rubber,blacktop);
                }
                last=p;
            }
            continue;
        }
        double y=rw*s*.806;
        V p{rr+.102,y,z-.03},q{rf-.144,y,z-.034};
        rod(p,q,.024,rail,steel,5);
        for(V x:{p,q}){
            V foot=roofAt((x.x-rr)/(rf-rr),s*.806,-.014);
            rod(foot,x,.037,slate,blacktop,5,true);
        }
    }
    if(!laden)return;
    double half=std::min(.586,.279*(rf-rr));
    for(double x:{centre-half,centre+half})box({x,0.,z+.023},{.042,rw*.961,.021},slate,blacktop,true);
    z+=.037;
    if(a.has(Box)){
        // A wind-cheating roof box with separate lower shell and lid.
        auto boxAt=[&](double x,double u){
            double lift=std::sin(std::acos(std::clamp(2.*x-1.,-1.,1.)));
            double radius=.38*(.653+.347*lift)*(1.-.17*sq(x));
            return V{centre+(x-.5)*2.13,radius*std::cos(u),z+.069+.078*lift+
                .179*std::sin(u)*lift+(.027-.093*x)*x};
        };
        int n=fine()?15:6;
        panel(boxAt,0.,0.,1.,M_PI,n,fine()?8:3,{0,0,1},P{81,91,99},paint);
        panel(boxAt,0.,M_PI,1.,M_PI*2,n,fine()?5:2,{0,0,-1},coal,blacktop);
        for(int t=0;t<2;t++)if(fine()){
            V mid=boxAt(t,0.);
            box({mid.x,0.,mid.z},{.006,std::abs(mid.y),.011},coal,blacktop);
        }
    }else if(a.has(Board)){
        double length=2.187,deck=.5*(front+back)-.066;
        auto hull=[&](double t,double v){
            double k=std::sin(t*M_PI);
            double end=std::max(.014,std::pow(std::max(0.,k),.552));
            return V{deck+length*(2.*t-1.),.323*end*std::cos(v),
                 z+.167+.171*std::sin(v)*end+.114*sq(2.*t-1.)};
        };
        for(int j=0;j<4;++j){
            double t=(j+.5)*M_PI*.5;
            panel(hull,0.,j*M_PI*.5,1.,(j+1)*M_PI*.5,fine()?22:9,fine()?4:2,
                {0,std::cos(t),std::sin(t)},j<2?P{224,119,32}:chalk);
        }
        ellipsoid({deck-.131,0,z+.323},{.439,.218,.055},coal,blacktop,10,4);
        ellipsoid({deck-.118,0,z+.363},{.388,.182,.021},slate,blacktop,9,4);
        // The hull nests in two cradles. Lashing straps follow the deck
        // and the width of each cross-section instead of cutting through it.
        for(double x:{centre-half,centre+half}){
            double t=.5+(x-deck)/(length*2.);
            for(double s:{-1.,1.})rod({x,s*.29,z},{x,s*.243,z+.081},.042,slate,blacktop,5);
            auto strap=[&](double u,double v){
                double a=std::clamp(u+.004*v,0.,1.);
                return hull(a,v*M_PI)+V{0.,std::cos(v*M_PI)*.006,std::sin(v*M_PI)*.009};
            };
            panel(strap,t-.0036,0.,t+.0036,1.,1,7,{0,0,1},rubber,blacktop);
            for(double s:{-1.,1.}){
                auto p=strap(t,s<0.?1.:0.);
                rod(p,{x,s*.356,z-.012},.019,rubber,blacktop,4);
                if(fine())box({x,s*.327,z+.085},{.02,.023,.029},rail,steel);
            }
        }
    }else if(a.has(Trades)){
        double length=std::min(2.08,.58*(rf-rr));
        for(double s:{-1.,1.})for(int tier=0;tier<(s>0?2:1);tier++){
            double size=length-tier*.294,y=s*.328,high=z+.044+tier*.083;
            for(int edge:{-1,1})box({centre,y+edge*.248*(1.-tier*.155),high},
                    {size,.018,.045},tin,steel,true);
            int n=int(2.*size/.31);
            for(int i=0;i<n;i++){
                double x=centre+size*(2.*(i+.5)/n-1.);
                box({x,y,high},{.018,.24*(1.-tier*.155),.019},rail,steel,true);
            }
            if(fine())for(double x:{centre-size,centre+size})for(double edge:{-1.,1.})
                box({x,y+edge*.248*(1.-tier*.155),high},{.039,.026,.051},gold,paint,true);
        }
        for(double x:{centre-half,centre+half})for(double s:{-1.,1.}){
            double level=z+(s>0?.186:.102);
            box({x,s*.333,level},{.023,.271,.013},band,blacktop,true);
            for(double y:{s*.063,s*.606})
                box({x,y,(level+z)*.5},{.023,.014,(level-z)*.5},band,blacktop,true);
        }
    }else if(a.has(Bike)){
        // Lightweight diamond frame with rack, crank, saddle and drop bars.
        double y=-.03;
        box({centre,y,z+.031},{.883,.057,.031},rail,steel);
        V back{centre-.525,y,z+.397},front{centre+.525,y,z+.397};
        V hub{centre-.064,y,z+.334},saddle{centre-.231,y,z+.943},fork{centre+.361,y,z+.799};
        for(V axle:{back,front}){
            int n=fine()?18:10;
            auto ring=[&](double i){
                double a=i*M_PI*2./n;
                return axle+V{.341*std::sin(a),.0,.341*std::cos(a)};
            };
            for(int k=0;k<n;++k){
                rod(ring(k),ring(k+1),.021,coal,blacktop,4);
                if(fine()&&k%2==0)rod(axle,ring(k),.004,tin,steel,3);
            }
        }
        for(V p:{back,saddle,fork})rod(hub,p,.022,band,paint,5);
        rod(back,saddle,.016,band,paint,5);
        rod(fork,saddle-V{0,0,.141},.021,band,paint,5);
        rod(front,fork+V{-.042,0,.143},.015,coal,blacktop,5);
        V bar=fork+V{0,0,.146};
        rod(bar-V{0,.22,0},bar+V{0,.22,0},.017,rubber,blacktop,5);
        box(saddle,{.118,.047,.031},soot,blacktop,true);
        if(fine()){
            for(V p:{back,front}){
                for(double d:{-1.,1.}){
                    V lower{p.x-.094,y+d*.049,z+.037};
                    rod(lower,p+V{0.,d*.037,-.296},.013,rubber,blacktop,4);
                    box(lower,{.061,.034,.033},slate,blacktop);
                }
            }
            for(double d:{-1.,1.}){
                V brace{centre+.281,y+d*.042,z+.071};
                rod(brace,hub+V{.058,d*.038,.091},.017,slate,steel,5);
            }
        }
    }else if(a.has(Rack)&&bus){
        auto beacon=V{rf-.411,.0,z+.052};
        box(beacon,{.096,.536,.057},amber,lens,true);
        box(beacon-V{0,0,.066},{.086,.53,.022},soot,blacktop,true);
    }else{
        box({centre,0.,z+.061},{(rf-rr)*.44,rw*.856,.026},slate,steel,true);
        for(double s:{-1.,1.}){
            box({centre,rw*s*.838,z+.181},{(rf-rr)*.453,.019,.027},rubber,blacktop,true);
            if(fine())for(int i=-2;i<=2;++i)
                box({centre+i*(rf-rr)*.211,rw*s*.838,z+.121},{.02,.02,.061},rubber,blacktop,true);
        }
        box({centre-.245,0,z+.21},{.482,.486,.14},P{92,97,72},blacktop);
        box({centre+.558,0,z+.173},{.289,.467,.089},pane);
    }
}
inline void Car::patrol(){
    // Battenburg markings land on the metal between the arches. All four
    // profiles have a separate bar and rear chevrons. No force insignia.
    double z=top+.083;
    box({centre+.136,0,z-.027},{.098,rw*.807,.034},slate,blacktop);
    double l=std::min(.223,.35*rw);
    for(double s:{-1.,1.}){
        box({centre+.136,s*(rw*.808-l),z+.026},{.129,l,.049},s>0.?beacon0:beacon1,lens,true);
        V view{0,s,0};
        double start=base+.101,end=toe-.094;
        for(int j=0;j<8;j++)for(int k=0;k<2;k++){
            auto piece=[&](double u,double v){
                double x=mix(start,end,(j+u)/8.);
                double high=belt(x)-.037;
                double z=high-.428+.214*(k+v);
                return flank(s,x,std::max(z,low(x,.017)),.009);
            };
            skin(piece,fine()?6:2,fine()?2:1,view,((j+k)%2)?band:jacket);
        }
        auto back=[&](double y,double t){return endPanel(-1.,s*y,t,.018);};
        for(int i=0;i<4;i++){
            double v=i*.11+.533;
            ribbon(back,0.,v,.636,v-.182,.636,v-.081,0.,v+.101,4,1,{-1.,0.,0.},i%2?red:jacket);
        }
    }
    box({centre+.136,0,z+.029},{.122,rw*.808-2.*l,.046},tin,steel,true);
    if(!fine())return;
    auto mark=[&](double t,double y){return roofAt(t,y,.008);};
    panel(mark,.161,-.609,.476,.609,7,7,{0,0,1},navy);
    auto light=[&](double t,double y){return roofAt(t,y,.017);};
    for(int i=-2;i<=2;i++)
        panel(light,.194,i*.207-.043,.439,i*.207+.053,4,1,{0,0,1},pale);
    for(double s:{-1.,1.}){
        V led=endPanel(1.,s*.304,.608,.045);
        box(led,{.023,.054,.022},s>0?beacon0:beacon1,lens);
    }
}
