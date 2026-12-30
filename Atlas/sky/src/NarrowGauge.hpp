#pragma once
#include "RailBuilder.hpp"

namespace groundfleet::narrow {
constexpr P boiler{41,47,48},rim{137,135,122},brass{201,154,77},garnet{116,45,38};
constexpr P graphite{70,73,71},ash{61,58,56},oldCream{227,208,168},wood{91,55,43};
constexpr P bronze{143,103,59},black{35,37,35},redOxide{147,48,35},partition{59,79,83};
constexpr double normalWheel=.425,rackWheel=.358,pinion=.301;

inline Finish coat(bool diesel,uint32_t id){
    // The hill railway pairs its wooden saloon with a steam engine and
    // the panoramic saloon with a diesel. The ends always face uphill.
    if(diesel)return {{146,47,40},{168,50,42},{221,210,179}};
    constexpr P stains[]={{31,84,57},{134,52,42},{45,62,64}};
    return {stains[id%3],{207,182,127},{78,56,45}};
}
inline V centre(bool rack,double x){return {x,0.,1.747-(rack?.127:0.)*(x-.23)};}
inline V rise(bool rack){return V{rack?.127:0.,0.,1.}.unit();}
inline V outlet(bool rack){return centre(rack,2.26)+rise(rack)*(rack?1.378:1.573);}
struct Pose{V pin,slider,offset;double phase;};
inline Pose motionAt(bool rack,uint32_t id,double along,double s){
    double phase=std::remainder(along/(rack?pinion:normalWheel)+id%73,2.*M_PI)+(s>0?0.:M_PI*.5);
    V offset=V{std::sin(phase),0.,std::cos(phase)}*(rack?.144:.186);
    // Rack wheels roll freely. The throw on either end of the central
    // pinion shaft works above the rack, clear of the carrying wheels.
    V pin=V{rack?-.351:.017,s*(rack?.691:.636),rack?rackWheel:normalWheel}+offset;
    double span=rack?2.267:1.914,z=rack?.481:.54;
    return {pin,{pin.x+std::sqrt(span*span-(pin.z-z)*(pin.z-z)),pin.y,z},offset,phase};
}
struct Workshop:trains::RailBuilder {
    using RailBuilder::RailBuilder;
    void canopy(double left,double right,double w,double z,P colour,double crown=.168){
        int n=lod==0?2:lod==1?4:lod==2?8:12;
        for(int i=0;i<n;i++){
            double y0=2.*i/n-1.,y1=2.*(i+1)/n-1.;
            double a=z+crown*(1.-y0*y0),b=z+crown*(1.-y1*y1);
            polygon({left,w*y0,a},{right,w*y0,a},{right,w*y1,b},{left,w*y1,b},colour,steel);
            for(double x:{left,right}){
                double from=y0*w,to=y1*w,h=a,g=b;
                if(x<0){std::swap(from,to);std::swap(h,g);}
                polygon({x,from,z-.062},{x,to,z-.062},{x,to,g},{x,from,h},colour,steel);
            }
        }
        for(double s:{-1.,1.}){
            cheek(s*w,left,right,z-.063,z+.004,colour,steel);
            if(lod>=2)rod({left,s*w,z-.01},{right,s*w,z-.01},.032,black,steel);
        }
        if(lod>=2)upper(right,left,-w,w,z-.062,ash,steel);
    }
    void wheelset(double x,double r,bool rack,bool driven=false){
        if(lod<2){
            box({x,0.,r},{r*.817,rack?.508:.443,r},black,blacktop);
            return;
        }
        int n=lod==3?12:8;
        double half=rack?.359:.285;
        for(double s:{1.,-1.}){
            auto disk=[&](double v,double u,double radius,P c,int seg){
                rod({x,s*(half+v),r},{x,s*(half+u),r},radius,c,steel,seg,true);
            };
            disk(0.,.103,r,black,n);
            if(lod==3)disk(.096,.108,r*.925,rim,n);
            disk(.101,.124,r*.836,driven&&!rack?garnet:ash,n);
            disk(.12,.187,r*.26,driven?boiler:graphite,8);
        }
        if(driven&&rack){
            rod({x,-.085,r},{x,.085,r},pinion,graphite,steel,12,true);
            box({x,0.,.145},{.226,.107,.091},boiler,steel);
        }
    }
    void coupling(double x,double w,double z,bool engine){
        double s=x<0?-1:1;
        double reach=engine?.212:.173;
        box({x+s*.073,0.,z},{.076,.126,.075},black,blacktop);
        if(lod<2)return;
        box({x+s*(reach-.025),0.,z},{.038,w,.115},graphite,steel);
        for(double h:{-.323,.323}){
            rod({x,h,z+.061},{x+s*.12,h,.39},.026,black,blacktop);
            rod({x+s*.12,h,.39},{x+s*.125,h+.052,.325},.032,rim,steel);
        }
    }
    void coach(bool rack,bool period){
        double a=rack?7.574:5.655,w=rack?1.146:.982,pivot=rack?5.38:3.84;
        P post=period?(rack?wood:oldCream):P{211,196,164};
        P trim=period?wood:boiler;
        P top=period?graphite:P{169,169,159};
        int panes=rack?(period?9:10):7;
        box({0.,0.,.65},{a,w-.105,.107},boiler,blacktop);
        auto r=[&](double z){return Rib{-a,a,w,z,.076};};
        skin(r(.726),r(1.532),band);
        skin(r(1.532),r(2.61),post);
        skin(r(2.61),r(2.684),trim);
        canopy(-a-.057,a+.057,w+.054,2.73,top,period?.18:.135);
        double pitch=(2.*a-.254)/panes;
        for(double s:{1.,-1.}){
            box({pivot*s,0.,.397},{.84,.541,lod<2?.397:.174},boiler,steel);
            if(lod>=2)for(double v:{-1.,1.})wheelset(pivot*s+v*.591,.273,rack);
            if(lod)coupling(s*a,.209,.657,false);
            if(lod>=2){
                box({pivot*s,.0,.53},{.622,.65,.064},graphite,steel);
                box({0,s*.571,.405},{1.014,.193,.187},ash,blacktop);
                for(double sign:{1.,-1.}){
                    box({pivot*sign,s*.624,.389},{.854,.064,.068},ash,blacktop);
                    for(double v:{-1.,1.})
                        box({pivot*sign+v*.591,s*.641,.314},{.127,.074,.096},graphite,steel);
                }
            }
            if(!lod)cheek(s*(w+.01),-a+.21,a-.21,1.582,2.553,glazing,glass);
            else for(int k=0;k<panes;k++){
                double p=-a+.127+k*pitch;
                bool entry=k==0||k+1==panes;
                double pad=entry?.147:period?.053:.026;
                double left=p+pad,right=p+pitch-pad;
                P c=k%4==1?partition:screen;
                insert(s*(w+.008),left,right,1.577,2.561,period?.048:.088,black,blacktop);
                if(lod>=2){
                    insert(s*(w+.015),left+.045,right-.045,1.621,2.521,period?.029:.043,c,glass);
                    cheek(s*(w+.022),left+.018,right-.016,2.288,2.331,period?trim:graphite,steel);
                    if(period&&!rack)cheek(s*(w+.025),p+pitch*.5-.027,p+pitch*.5+.027,1.591,2.51,trim);
                    if(period){
                        cheek(s*(w+.009),p-.036,p+.035,.789,1.555,trim);
                        insert(s*(w+.014),left+.021,right-.021,.889,1.412,.037,tint(band,.82));
                        insert(s*(w+.019),left+.044,right-.044,.912,1.389,.02,tint(band,1.034));
                    }
                }
                if(entry){
                    double x=p+pitch*.5;
                    box({x,s*w,.614},{pitch*.46,.123,.044},graphite,steel);
                    if(lod>=2)for(double j:{-1.,1.}){
                        double b=x+j*pitch*.47;
                        cheek(s*(w+.022),b-.021,b+.021,.753,2.61,trim);
                        rod({b,s*(w+.063),.822},{b,s*(w+.063),1.692},.021,rim,steel);
                        if(lod==3)for(double z:{.823,1.689})rod({b,s*w,z},{b,s*(w+.061),z},.022,rim,steel);
                    }
                    if(lod>=2)rod({right-.11,s*(w+.051),1.334},{right+.031,s*(w+.051),1.334},.022,brass,steel);
                }
            }
            endPlate(s*(a+.012),-w+.135,w-.135,1.582,2.553,.098,screen,glass);
            if(lod){
                endPlate(s*(a+.022),-.041,.041,1.537,2.571,0.,post);
                cheek(s*(w+.032),-a+.078,a-.078,1.455,1.545,rack&&period?wood:oldCream);
                cheek(s*(w+.014),-a+.079,a-.079,.744,.843,trim);
                if(lod>=2){
                    for(double t:{-1.,1.}){
                        endPlate(s*(a+.029),t*.602-.029,t*.602+.029,1.535,2.586,0.,post);
                        if(rack)rod({s*a,t*.786,1.205},{s*(a+.069),t*.786,1.205},.076,s>0?lumen:red,lens,7,true);
                    }
                    endPlate(s*(a+.033),-w+.163,w-.163,2.263,2.311,0.,post);
                    endPlate(s*(a+.013),-w+.095,w-.095,1.453,1.531,0.,trim);
                }
                if(lod==3){
                    for(int j=1;j<panes;j++){
                        double x=-a+.127+j*pitch;
                        for(int k=0;k<4;k++){
                            double y=w*k*.25,u=w*(k+1)*.25;
                            double dz=period?.18:.135;
                            rod({x,y*s,2.734+dz*(1.-y*y/(w*w))},{x,u*s,2.734+dz*(1.-u*u/(w*w))},.014,tint(top,.856),steel);
                        }
                    }
                }
            }
        }
        if(lod>=2)for(int k=1;k<6;k++){
            double x=(2.*k/6.-1.)*a;
            if(period){
                rod({x,0.,2.875},{x,0.,2.981},.073,ash,steel,6);
                rod({x,0.,2.967},{x,0.,3.008},.132,graphite,steel,8,true);
            }else if(k%2)box({x,0.,2.861},{.433,.418,.064},rim,steel);
        }
    }
    void base(bool rack,bool diesel,double w){
        box({0.,0.,.766},{3.022,w-.067,.098},coal,blacktop);
        box({0.,0.,.562},{2.847,.36,.213},boiler,blacktop);
        for(double s:{-1.,1.}){
            box({s*3.068,0.,.624},{.086,w-.054,.211},redOxide);
            if(lod==1)coupling(s*3.154,.272,.645,true);
            if(lod>1){
                coupling(s*3.154,.272,.645,true);
                box({0.,s*(w-.074),.844},{3.029,.089,.044},graphite,steel);
                double x=diesel?-1.246:-1.617;
                for(int k=0;k<2;k++)box({x,s*(w-.063),.285+k*.264},{.327,.113,.029},rim,steel);
                for(double b:{x-.318,x+.318}){
                    rod({b,s*(w-.154),.278},{b,s*(w-.154),.781},.025,black,steel);
                    if(lod>=2){
                        V a{b,s*(w+.048),.881};
                        rod(a,a+V{0.,0.,1.036},.022,rim,steel);
                        for(double h:{.88,1.918})rod({b,s*(w-.081),h},{b,s*(w+.048),h},.023,rim,steel);
                    }
                }
                if(lod==3)for(double t:{-1.,1.})for(double x:{.539,.899})for(double z:{.498,.747})
                    endPlate(t*3.16,s*x-.023,s*x+.023,z-.019,z+.019,0.,ash,steel);
            }
        }
        if(rack){
            if(diesel)for(double x:{-1.445,1.445})wheelset(x,rackWheel,true,true);
            else{
                wheelset(-1.812,.312,true);
                wheelset(-.351,rackWheel,true,true);
                wheelset(1.445,rackWheel,true,true);
            }
        }else for(double x:{-1.445,.017,1.445})wheelset(x,normalWheel,false,true);
    }
    void lamp(double x,double y,double z,bool lit){
        if(lod<2)return;
        V a{x,y,z};double s=x<0?-1.:1.;
        rod(a,a+V{.127*s,0,0},.095,boiler,steel,lod>=2?8:5,true);
        rod(a+V{.126*s,0,0},a+V{.136*s,0,0},.069,lit?lumen:cherry,lens,lod>=2?8:5,true);
        if(lod==3)box({x+.053*s,y,z+.119},{.058,.021,.034},black,steel);
    }
    void hunslet(double w){
        // High visibility cab. The engine cover narrows between two
        // walkways before sloping down into the radiator crown.
        Rib sill{-1.827,.215,w,.84,.083},top=sill;top.z=2.717;
        skin(sill,top,body);
        canopy(-1.921,.319,w+.065,2.744,graphite,.123);
        for(int i=0;i<2;i++){
            double low=i?.197:-2.842,high=i?2.829:-1.817;
            double width=i?.686:.824,h=i?1.968:1.559;
            Rib skirt{low,high,width,.843,.092},hip=skirt;hip.z=h-.143;
            Rib edge{low+(i?0:.041),high-(i?.056:0.),width-.101,h,.058};
            skin(skirt,hip,body);
            skin(hip,edge,body,paint,true);
            if(!lod)continue;
            for(double s:{1.,-1.}){
                double y=width*s,u=low+.155,v=high-.135;
                cheek(y+s*.012,u-.045,v+.029,.949,1.028,pane);
                if(i){
                    insert(y+s*.008,u,v,1.106,1.719,.025,boiler,steel);
                    if(lod>=2)for(int j=0;j<4;j++){
                        double a=u+j*(v-u)*.25;
                        cheek(y+s*.017,a,a+.022,1.103,1.721,body);
                        for(int k=0;k<(lod==3?8:4);k++){
                            double z=1.132+k*(lod==3?.072:.144);
                            cheek(y+s*.019,a+.041,a+.548,z,z+.03,graphite,steel);
                        }
                    }
                }else if(lod>=2){
                    insert(y+s*.012,u,v,1.071,1.392,.052,tint(body,.74));
                    cheek(y+s*.017,u+.03,v-.03,1.099,1.369,body);
                }
            }
        }
        for(double s:{1.,-1.}){
            double y=w*s;
            insert(y+s*.004,-1.694,.088,1.641,2.588,.112,black,blacktop);
            if(lod)for(double x:{-1.196,-.295})
                insert(y+s*.015,x-.41,x+.41,1.673,2.553,.087,screen,glass);
            endPlate(s<0?-1.833:.222,-.919,.919,1.641,2.596,.121,black,blacktop);
            if(lod){
                for(double k:{-1.,1.}){
                    double x=s<0?-1.847:.238;
                    endPlate(x,k*.453-.41,k*.453+.41,1.681,2.553,.092,screen,glass);
                    if(lod==3)rod({x+s*.008,k*.576,2.53},{x+s*.018,k*.157,2.025},.016,black,steel);
                }
                for(double u:{-1.698,-.789})cheek(y+s*.023,u,u+.018,.929,2.61,graphite,steel);
                cheek(y+s*.027,-1.722,.102,1.423,1.476,pane);
                cheek(y+s*.032,-1.05,-.87,1.532,1.568,black,steel);
                if(lod>=2){
                    box({1.886,s*.808,.963},{.985,.026,.043},graphite,steel);
                    for(double x:{1.435,2.79})rod({x,s*.828,.93},{x,s*.828,1.509},.022,rim,steel);
                    rod({1.435,s*.828,1.509},{2.79,s*.828,1.509},.023,rim,steel);
                }
                lamp(-2.827,.574*s,1.231,false);
                lamp(2.814,.51*s,1.497,true);
            }
        }
        endPlate(2.839,-.342,.342,1.061,1.746,.069,black,blacktop);
        if(lod>=2)for(int i=0;i<7;i++)endPlate(2.848,-.317,.317,1.133+i*.082,1.166+i*.082,0.,graphite,steel);
        endPlate(-2.851,-.669,.669,1.082,1.33,.062,pane);
        rod({.665,.318,1.91},{.665,.318,2.469},.072,ash,steel,8,true);
        if(lod>=2){
            rod({.665,.318,2.271},{.665,.318,2.401},.104,black,steel,7,true);
            rod({.664,.318,2.432},{.785,.318,2.503},.064,boiler,steel,7,true);
            rod({1.836,0.,1.964},{1.836,0.,1.984},.477,black,steel,12,true);
            rod({1.836,0.,1.984},{1.836,0.,1.999},.134,graphite,steel,8,true);
            if(lod==3)for(int k=-4;k<=4;k++){
                double x=k*.091,y=std::sqrt(.218-x*x);
                upper(1.836+x-.015,1.836+x+.015,-y,y,2.,graphite,steel);
            }
        }
    }
    void steamCab(bool rack,double w){
        // Open footplate at the side. Roof and window posts stand on
        // their own instead of a painted black doorway over a solid cab.
        double h=rack?2.794:2.688;
        canopy(-3.018,-.923,w+.064,h,graphite,rack?.128:.18);
        box({-2.899,0.,1.289},{.061,w,.449},body);
        box({-1.073,0.,(h+.807)*.5},{.052,w,(h-.891)*.5},body);
        box({-2.532,0.,1.239},{.337,w,.392},body);
        box({-2.29,0.,.842},{.689,w-.033,.095},black,steel);
        double width=w-.093;
        if(lod){
            box({-2.899,0.,h-.141},{.062,w,.113},body);
            endPlate(-2.969,-.78,.78,1.394,1.421,0.,brass,steel);
            rod({-2.906,0.,1.728},{-2.906,0.,h-.246},.029,ash,steel);
            if(lod>=2){
                rod({-2.914,-.732,1.888},{-2.914,.732,1.888},.037,graphite,steel);
                box({-1.263,0.,1.268},{.179,w*.54,.392},boiler,steel);
                rod({-1.343,0.,1.631},{-1.343,0.,2.194},.04,brass,steel,6,true);
                rod({-1.463,0.,2.147},{-1.465,0.,2.195},.134,garnet,steel,8,true);
            }
        }
        for(double s:{-1.,1.}){
            if(lod){
                box({-2.898,s*(w-.048),h*.5+.74},{.062,.049,h*.5-.833},body);
                endPlate(-2.939,.5*s*width-width*.483,.5*s*width+width*.483,1.732,h-.237,.128,screen,glass);
                endPlate(-1.011,.676*s-.176,.676*s+.176,2.049,h-.136,.124,glazing,glass);
                if(lod>=2){
                    endPlate(-2.978,.5*s*width-width*.434,.5*s*width+width*.434,h-.363,h-.276,.025,partition,glass);
                    rod({-2.97,s*.425,h-.296},{-2.972,s*.068,1.947},.012,black,steel);
                }
            }else if(s>0.)endPlate(-2.946,-width,width,1.697,h-.063,0.,screen,glass);
            double y=(w-.043)*s;
            box({-1.193,y,(h+.824)*.5},{.192,.045,(h-.912)*.5},body);
            box({-1.993,y,h-.147},{.88,.045,.101},body);
            box({-2.176,y,h*.5+.724},{.066,.044,h*.5-.784},body);
            if(lod){
                insert(s*w,-2.861,-2.224,1.593,h-.219,.108,screen,glass);
                for(double x:{-2.15,-1.376}){
                    double b=x<-2.?1.:-1.;
                    tri({x,y+.044*s,h-.212},{x+.173*b,y+.044*s,h-.208},{x,y+.044*s,h-.391},body);
                }
                cheek(s*(w+.007),-2.789,-2.299,.944,.977,brass,steel);
                cheek(s*(w+.007),-2.81,-2.31,1.548,1.572,brass,steel);
                box({-2.913,s*.671,.942},{.1,.042,.154},black,steel);
                if(lod>=2)lamp(-2.95,.694*s,1.137,false);
                rod({-2.791,s*(w+.022),.95},{-2.791,s*(w+.022),1.524},.013,brass,steel);
                rod({-2.309,s*(w+.022),.95},{-2.309,s*(w+.022),1.524},.013,brass,steel);
            }
        }
    }
    void kettle(bool rack,double w){
        auto mid=[&](double x){return centre(rack,x);};
        V up=rise(rack),axis{up.z,0.,-up.x};
        P jacket=rack?boiler:body;
        int n=lod>=3?20:lod==2?14:8;
        rod(mid(-1.085),mid(1.771),.578,jacket,paint,n,true);
        rod(mid(1.758),mid(2.742),.591,black,steel,n,true);
        V end=mid(2.736);
        rod(end,end+axis*.072,.526,graphite,steel,n,true);
        rod(end+axis*.067,end+axis*.128,.469,boiler,steel,n,true);
        V head=mid(2.26),tip=outlet(rack);
        rod(head+up*.499,tip-up*.036,.188,black,steel,n);
        rod(tip-up*.152,tip,.23,boiler,steel,n,true);
        V dome=mid(.271);
        rod(dome+up*.506,dome+up*.868,.241,jacket,paint,n,true);
        if(lod){
            rod(dome+up*.859,dome+up*.928,.206,jacket,paint,n,true);
            rod(dome+up*.924,dome+up*.962,.142,jacket,paint,n,true);
            rod(head+up*.521,head+up*.649,.256,boiler,steel,n,true);
            rod(tip-up*.037,tip+up*.006,.246,graphite,steel,n,true);
            rod(tip+up*.007,tip+up*.011,.154,coal,blacktop,n,true);
            rod(mid(-.535)+up*.502,mid(-.535)+up*.77,.112,brass,steel,8,true);
            if(lod>=2){
                for(double x:{-.793,.636,1.136,1.733})
                    rod(mid(x-.016),mid(x+.016),.593,rack?graphite:brass,steel,n);
                V pin=end+axis*.187;
                rod(end+axis*.109,pin,.082,rim,steel,8,true);
                for(double s:{1.,-1.}){
                    rod(pin,pin+V{0,s*.16,0}-up*.215,.021,rim,steel);
                    rod(end+up*(s*.171)+axis*.146,end+up*(s*.171)+axis*.146+V{0.,.429,0.},.029,graphite,steel);
                    V a=end+up*(s*.231)+axis*.119+V{0.,.37,0.};
                    rod(a,a-up*(s*.147),.036,rim,steel);
                    rod({2.217,s*.658,.806},{2.217,s*.658,1.196},.089,boiler,steel,7);
                    rod({2.217,s*.658,1.196},mid(2.217)+V{0.,s*.443,-.136},.085,boiler,steel,7);
                }
                if(lod==3)for(int i=0;i<12;i++){
                    double angle=(i+.5)*2.*M_PI/12.;
                    V p=end+axis*.069+up*(.495*std::cos(angle))+V{0,.495*std::sin(angle),0};
                    rod(p,p+axis*.036,.022,rim,steel,5,true);
                }
            }
        }
        double y=w-.086;
        for(double s:{1.,-1.}){
            double h=rack?1.943:1.789;
            box({.386,s*(y-.239),(h+.838)*.5},{1.462,.239,(h-.838)*.5},body);
            box({2.362,s*(rack?.691:.636),rack?.481:.54},{.365,.196,.231},boiler,steel);
            if(!lod)continue;
            cheek(s*(y+.007),-.991,1.761,h-.099,h-.072,brass,steel);
            cheek(s*(y+.007),-.991,1.761,.939,.967,brass,steel);
            box({.366,s*(y-.221),h+.009},{1.492,.234,.032},tint(body,.735),paint);
            double cy=s*(rack?.691:.636);
            rod({1.991,cy,rack?.481:.54},{2.793,cy,rack?.481:.54},.214,graphite,steel,n,true);
            rod({2.783,cy,rack?.481:.54},{2.827,cy,rack?.481:.54},.176,ash,steel,n,true);
            lamp(2.764,s*.714,.965,true);
            if(lod>=2){
                insert(s*(y+.013),-.853,-.477,1.263,1.425,.051,black,steel);
                insert(s*(y+.021),-.827,-.504,1.293,1.397,.034,brass,steel);
                rod({-.989,s*(y+.015),.966},{-.989,s*(y+.015),h-.083},.013,brass,steel);
                rod({1.761,s*(y+.015),.966},{1.761,s*(y+.015),h-.083},.013,brass,steel);
                rod({1.207,s*(y-.214),h+.017},{1.207,s*(y-.214),h+.089},.178,boiler,steel,9,true);
                rod({-.851,s*(y-.031),h+.124},{1.667,s*(y-.031),h+.124},.022,boiler,steel);
                for(double x:{-.851,.474,1.666})rod({x,s*(y-.031),h+.014},{x,s*(y-.031),h+.14},.021,rim,steel);
                if(lod==3)for(int j=0;j<17;j++)for(int k=0;k<2;k++)
                    cheek(s*(y+.024),-.926+j*.162,-.905+j*.162,k?h-.052:.864,k?h-.031:.885,rim,steel);
            }
        }
    }
    void distantSteam(bool rack,double w){
        // Keep the light through the cab, separate tanks, boiler, dome
        // and inclined chimney. All are still visible from a high pass.
        double h=rack?2.794:2.688,top=rack?1.943:1.789;
        canopy(-3.018,-.923,w+.064,h,graphite,rack?.128:.18);
        box({-2.556,0.,(h+.737)*.5},{.411,w,(h-.819)*.5},body);
        box({-1.199,0.,(h+.737)*.5},{.193,w,(h-.819)*.5},body);
        for(double s:{1.,-1.}){
            cheek(s*(w+.008),-2.84,-2.235,1.617,h-.189,screen,glass);
            box({.389,s*(w-.327),(top+.838)*.5},{1.462,.244,(top-.838)*.5},body);
            box({2.362,s*(rack?.691:.636),rack?.481:.54},{.386,.196,.231},boiler,steel);
            if(lod){
                cheek(s*(w-.072),-.981,1.756,top-.124,top-.072,brass,steel);
                box({-1.762,s*(w-.044),h-.151},{.452,.044,.112},body);
                box({rack?.64:.011,s*(rack?.678:.611),.474},{rack?1.032:1.523,.043,.048},rim,steel);
            }
        }
        int n=lod?8:6;
        V up=rise(rack);
        rod(centre(rack,-1.052),centre(rack,1.77),.591,rack?boiler:body,paint,n,true);
        rod(centre(rack,1.749),centre(rack,2.824),.604,black,steel,n,true);
        rod(centre(rack,2.26)+up*.471,outlet(rack),.209,black,steel,6,true);
        rod(centre(rack,.271)+up*.456,centre(rack,.271)+up*.924,.248,rack?boiler:body,paint,6,true);
        endPlate(-2.978,-w+.128,w-.128,1.753,h-.18,.0,screen,glass);
    }
    void engine(bool rack,bool diesel){
        double w=rack?1.038:.962;
        base(rack,diesel,w);
        if(diesel){hunslet(w);return;}
        if(lod<2){distantSteam(rack,w);return;}
        steamCab(rack,w);
        kettle(rack,w);
    }
};
struct Collection {
    Mesh forms[6][4];
    Collection(){
        for(int i=0;i<6;i++)for(int l=0;l<4;l++){
            Workshop x(l);
            if(i==1||i>=4)x.coach(i>=4,i!=5);
            else x.engine(i>=2,i==3);
            x.parts.shrink_to_fit();forms[i][l]=std::move(x.parts);
        }
    }
};
inline const Collection& stock(){static const Collection c;return c;}
inline void motion(Mesh& out,Placement a,uint32_t id,double along,bool rack,const Finish& colour,double dimension,bool close){
    Form parts(1);
    double r=rack?rackWheel:normalWheel;
    for(double s:{-1.,1.}){
        auto pose=motionAt(rack,id,along,s);
        double y=s*(rack?.578:.514);
        double back=rack?-.351:-1.445;
        parts.rod(V{back,y,r}+pose.offset,V{1.445,y,r}+pose.offset,.044,rail,steel);
        parts.rod(pose.pin,pose.slider,.047,tin,steel);
        parts.box(pose.slider,{.089,.068,.067},graphite,steel);
        parts.rod(pose.slider,{2.202,pose.pin.y,pose.slider.z},.038,rail,steel,6);
        for(double x:{back,.017,1.445}){
            if(rack&&x==.017)continue;
            V q{x,y,r};
            parts.rod(q,q+pose.offset,.05,garnet,paint,5);
            parts.rod(q+pose.offset,q+pose.offset+V{0.,s*.14,0.},.056,rim,steel,6,true);
            if(close){
                double turn=rack?along/r:pose.phase;
                for(int i=0;i<9;i++){
                    double b=turn+i*(2.*M_PI/9.);
                    V a{x,s*(rack?.488:.414),r};
                    parts.rod(a,a+V{std::sin(b),0.,std::cos(b)}*(r*.819),.017,boiler,steel);
                }
            }
        }
    }
    a.add(out,parts.parts,colour,dimension);
}
} // namespace groundfleet::narrow
