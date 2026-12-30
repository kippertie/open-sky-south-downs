#pragma once
#include "CarBody.hpp"
#include "FreightSize.hpp"
#include "SculptedForm.hpp"
#include "CommercialRims.hpp"
namespace groundfleet::road {
using namespace county::flow;
constexpr P ink{19,26,30},lamp{250,226,187};
// Relief and contrasting colours are preserved when selecting a coarser
// form. Pairs represent fleet colours, not any real operator's branding.
inline Finish colours(Model model,uint32_t id,double time,int style=0){
    if(cars::light(model))return cars::finish(cars::get(model,style),id,time);
    constexpr P freight[]={{49,83,112},{178,42,26},{222,224,219},{30,101,80},{214,145,39},{103,111,111},
       {219,222,224},{214,217,214},{111,52,82},{223,205,148},{89,131,161},{185,59,28}};
    constexpr P coach[]={{177,30,29},{21,96,125},{232,230,214},{65,64,115},{46,114,103},{206,202,195},
        {96,59,101},{215,193,88},{204,214,211},{178,46,45},{80,118,84},{182,187,194}};
    constexpr P sash[]={{237,209,124},{191,226,221},{51,116,135},{205,77,67},{234,233,196},{43,83,145},
        {203,212,216},{30,40,44},{49,129,97},{220,213,195},{225,200,161},{103,66,121}};
    P stripe=freight[toss(id+787)%std::size(freight)];
    double phase=time*2.*M_PI*1.13+id%71;
    if(model==Pump)return {red,jacket,navy,std::sin(phase)};
    if(model==Ambulance)return {P{224,231,75},kelly,jacket,std::sin(phase)};
    if(model==Coach||model==ServiceBus||model==DoubleDecker){
        int j=toss(id+2)%std::size(coach);
        if(model==DoubleDecker&&id%3==0)return {{176,34,30},{216,55,39},{91,30,35}};
        return {coach[j],sash[j],tint(coach[j],.68)};
    }
    if(model==Rigid&&style==refuse){
        return id%2?Finish{{236,236,226},{25,117,71},{58,88,91}}:Finish{{214,155,48},{209,215,209},{61,98,83}};
    }
    if(model==Rigid||model==Semi||model==Delivery){
        P colour=freight[toss(id+111)%std::size(freight)];
        if(id%5==2||(model==Delivery&&id%3))colour=P{224,225,218};
        if(model==Rigid&&style==concrete)stripe=id%3==1?P{176,45,27}:P{51,115,156};
        return {colour,(id%8==3)?colour:stripe,id%3==0?stripe:tint(colour,.84)};
    }
    return {pale,stripe,tint(pale,.79)};
}
struct Vehicle:SculptedForm{
    using SculptedForm::SculptedForm;
    static constexpr P hubTone{101,108,109},rimPaint{54,59,62};
    CommercialRims* hubs=nullptr;
    #include "TruckWheels.hpp"
    void blueBar(double x,double z,double half=.715){
        if(lod>=1)box({x,0,z+.069},{.146,half,.047},coal,blacktop);
        for(int s:{-1,1})box({x,s*half*.65,z+.154},{.145,.369*half,.076},s<0?beacon0:beacon1,lens);
        if(lod>=2)box({x,0,z+.139},{.14,.26*half,.054},tin,steel);
    }
    void safety(double back,double nose,double width,double base,double height,int n,bool fire){
        double dx=(nose-back)/n;
        for(double sign:{1.,-1.})for(int j=0;j<n;j++){
            double lo=back+j*dx,hi=lo+dx;
            P a=fire?jacket:band,b=fire?red:jacket;
            if(lod==0){side(sign*width,back,nose,base,base+height,a);break;}
            side(sign*width,lo,hi,base,base+height*.5,(j%2)?b:a);
            side(sign*width,lo,hi,base+height*.5,base+height,(j%2)?a:b);
        }
        if(lod>=2)for(int j=0;j<4;j++)for(int sign:{-1,1}){
            double y=sign*(width-.09),z=base+height*.25*j-.064;
            polygon({back-.014,0,z+.38},{back-.014,y,z},{back-.014,y,z+.25*height},{back-.014,0,z+.38+.25*height},j%2?cherry:jacket);
        }
    }
    void chassis(double back,double nose,double w,double floor=.70){
        box({(back+nose)*.5,0.,floor-.11},{(nose-back)*.5,w,.172},coal,blacktop);
        if(lod<2)return;
        box({back+.124,0.,floor-.23},{.102,w+.19,.07},rail,steel);
        for(double s:{1.,-1.}){
            box({(back+nose)*.5,s*(w-.01),floor-.276},{.44*(nose-back),.064,.076},rubber,blacktop);
        }
    }
    #include "CabGlazing.hpp"
    #include "ForwardCab.hpp"
    #include "FreightWork.hpp"
    #include "ChassisCab.hpp"

    void unit(int style){
        auto layout=dimensions(Semi,style);
        chassis(layout.back+.072,layout.front-.179,.779,.873);
        forwardCab(layout,Semi,style);
        for(auto& axle:layout){
            commercialWheel(axle,&axle==&layout.first(),&axle==&layout.first()?layout.w:0.);
            if(&axle!=&layout.first())arch(axle,1.207,.493,1.185,coal,false);
        }
        if(lod>=1){
            for(double s:{-1.,1.}){
                P metal=style&1?rail:body;
                box({.112,s*1.033,.734},{.412,.168,.362},metal,style&1?steel:paint);
                box({-1.583,s*.987,1.123},{1.273,.229,.039},rubber,blacktop);
                if(lod>=2){
                    for(double x:{-.147,.294})box({x,s*1.202,.73},{.027,.012,.359},hubTone,steel);
                    side(1.222*s,.041,.192,.841,.907,amber,lens);
                }
            }
            box({-1.81,0.,1.105},{.45,.51,.078},coal,blacktop);
            if(lod==3)for(int j=0;j<3;j++)
                rod({.557,-.37+.37*j,1.538},{-.771,-.379+.37*j,1.158},.034,j==0?red:coal,blacktop,5);
        }
    }
    void tail(double x,double w,double floor,bool trailer,bool hazard=false){
        if(lod<1)return;
        box({x+.097,0.,floor-.14},{.092,w,.127},bumper(),steel);
        if(!hazard){
            box({x+.198,0.,.516},{.069,w-.069,.112},rail,steel);
            for(double k:{-.69,.69})box({x+.206,k,.739},{.066,.066,.243},rubber,blacktop);
        }
        for(double s:{1.,-1.}){
            end(x-.008,s*(w-.47),s*(w-.104),floor-.216,floor-.086,cherry,lens);
            if(lod>=2){
                end(x-.014,s*(w-.168),s*(w-.057),floor-.222,floor-.081,amber,lens);
                if(trailer)tri({x-.011,s*.62,floor-.25},{x-.011,s*.74,floor-.029},
                              {x-.011,s*.498,floor-.029},cherry,lens);
            }
        }
        end(x-.016,-.241,.241,floor-.21,floor-.099,plate);
    }
    static P bumper(){return P{65,69,71};}
    void twinDoors(double x,double w,double low,double high,bool cold=false){
        if(lod<1)return;
        double face=x-.019;
        end(face,-.017,.017,low,high,coal,blacktop);
        if(lod>=2){
            end(face,-w,w,high-.08,high,cherry,lens);
            for(double s:{-1.,1.}){
                end(face,s*w,s*(w-.065),low,high,cherry,lens);
                for(double y:{.15,.76}){
                    if(lod<3&&y>.5)continue;
                    rod({face-.021,s*y,low+.02},{face-.021,s*y,high-.081},.027,rail,steel,5);
                    box({face-.039,s*(y+.118),low+.43},{.027,.131,.042},tin,steel);
                }
                if(lod>=3){
                    for(int j=0;j<4;j++)
                        box({face-.011,s*(w-.137),low+.22+j*(high-low-.44)/3},{.035,.079,.039},rail,steel);
                    if(cold)end(face-.009,s*.89,s*.47,high-.412,high-.13,navy);
                }
            }
        }
    }
    // The roof is a pale membrane on curtainsiders. The pleats, short
    // tensioning straps and side guard stay below the lower lip.
    void crate(double left,double right,double w,double floor,double roof,int style,bool lorry){
        bool cloth=style<=1,cold=style==2,intermodal=style==3;
        double mid=(right+left)*.5,len=right-left;
        P sidePaint=cold?chalk:band;
        box({mid,0.,(floor+roof)*.5},{len*.5,w,(roof-floor)*.5},sidePaint,paint,lod==3);
        if(!intermodal)upper(left+.023,right-.025,-w+.024,w-.024,roof+.017,
            cold?chalk:cloth?P{208,208,201}:tin);
        if(lod<1)return;
        twinDoors(left,w,floor,roof,cold);
        for(double s:{1.,-1.}){
            double y=s*(w+.015);
            side(y,left,right,floor,floor+.105,rail,steel);
            side(y,left,right,roof-.09,roof,tin,steel);
            side(y,left+.041,left+.114,floor,roof,tin,steel);
            if(!intermodal){
                double height=roof-floor;
                // A geometric stripe laid on the trailer curtains.
                double start=left+.06*len,rise=height*.455;
                P stripe=cold?band:style==1?P{217,190,93}:pale;
                P detail=cold?body:pane;
                side(y,start,start+.49*len,floor+rise*.59,floor+rise*.825,stripe);
                polygon({start+.49*len,y,floor+rise*.59},{start+.64*len,y,floor+rise*.91},
                        {start+.64*len,y,floor+rise*1.142},{start+.49*len,y,floor+rise*.825},stripe);
                side(y,start+.64*len,right-.059*len,floor+rise*.91,floor+rise*1.142,stripe);
                if(lod>=2){
                    side(y,start,start+.39*len,floor+rise*.434,floor+rise*.51,detail);
                    for(int k=0;k<3;k++){
                        double z=roof-.36-.156*k,px=start+.049*k*len;
                        side(y,px,px+.12*len,z-.069,z,stripe);
                    }
                }
            }
            if(lod<2)continue;
            int n=intermodal?(lod==3?int(len*3.55):int(len*1.31)):int(len*(cloth?1.58:.8));
            for(int j=0;j<n;j++){
                double x=left+(j+.5)*len/n;
                if(intermodal){
                    side(s*(w+.013),x-.056,x+.047,floor+.113,roof-.1,tint(sidePaint,.754));
                    if(lod>=3)upper(x-.043,x+.072,-w+.11,w-.11,roof+.029,tint(sidePaint,.876));
                }else if(cloth){
                    side(s*(w+.018),x-.038,x+.038,floor+.095,floor+.281,coal,blacktop);
                    if(lod>=3){
                        side(s*(w+.026),x-.046,x+.049,floor+.208,floor+.248,tin,steel);
                        double pleat=roof-.323-.089*(j%4);
                        tri({x-.108,y,floor+.298},{x+.11,y,floor+.298},
                            {x+.18*std::cos(j*4.),s*(w+.021),pleat},tint(sidePaint,.934));
                    }
                }
            }
            if(lod>=3){
                side(y,right-.088,right-.015,floor,roof,rail,steel);
                for(double k:{.045,.54,.959}){
                    double x=left+len*k;
                    side(s*(w+.027),x-.064,x+.064,floor,floor+.051,amber,lens);
                }
            }
        }
        if(cold){
            double h=lorry?.469:.346;
            box({right+.154,0.,roof-h-.082},{.233,.76,h},tin,paint);
            end(right+.395,-.65,.65,roof-1.66*h,roof-.86*h,coal,blacktop);
            if(lod>=3)for(int k=0;k<6;k++)end(right+.405,-.65,.65,
                       roof-1.62*h+.121*h*k,roof-1.578*h+.121*h*k,bump,steel);
        }
    }
    // Relative to the articulated pin. The two subassemblies have their
    // own local slope and tangent, joined at exactly one world point.
    void trailer(int style){
        constexpr double a=-11.715,b=1.776,w=1.251,floor=1.214;
        if(lod==0)box({(a+b)*.5,0.,1.058},{(b-a)*.5,.958,.164},coal,blacktop);
        if(lod>=1){
            chassis(a+.061,b-.133,.758,1.153);
            for(double s:{-1.,1.}){
                box({-4.53,s*1.146,.85},{2.31,.043,.059},tin,steel);
                box({-4.53,s*1.146,.55},{2.31,.043,.061},tin,steel);
                if(lod>=2){
                    for(double x:{-2.31,-4.741,-6.74})
                        box({x,1.098*s,.859},{.039,.041,.353},rail,steel);
                    box({-2.03,s*.899,.816},{.102,.101,.361},bump,blacktop);
                    box({-2.03,s*.899,.476},{.211,.166,.06},bump,blacktop);
                }
            }
        }
        for(auto& axle:dimensions(Semi,style,true)){
            commercialWheel(axle);
            if(lod>=2)arch(axle,1.234,.537,1.2,coal,false);
        }
        tail(a-.04,1.207,floor,true);
        if(style==5){
            merchantBed(a,b,w-.059,1.268,false);
            return;
        }
        if(style!=4){
            crate(a,style==2?b-.271:b,w,floor,style==3?3.889:style==1?4.391:4.09,style,true);
            return;
        }
        // Spherical end caps approximated by turned rings on the cistern.
        const double r=1.178,h=2.489,from=a+.731,to=b-.706;
        int facets=lod==0?8:lod==1?10:lod==2?16:24;
        auto ring=[&](double x0,double r0,double x1,double r1,P colour){
            auto point=[&](double x,double size,int j){
                double angle=2.*M_PI*j/facets;
                return V{x,std::sin(angle)*size,h+std::cos(angle)*size};
            };
            for(int j=0;j<facets;j++)
                polygon(point(x0,r0,j),point(x1,r1,j),point(x1,r1,j+1),point(x0,r0,j+1),colour,steel);
        };
        ring(from,r,to,r,tin);ring(from-.302,r*.77,from,r,rail);ring(to,r,to+.302,r*.77,rail);
        ring(from-.494,.001,from-.302,r*.77,tin);ring(to+.302,r*.77,to+.494,.001,tin);
        for(double s:{-1.,1.})side(s*(r+.01),from+.07,to-.07,h-.19,h+.19,band);
        if(lod>=1){
            for(double s:{-1.,1.}){
                if(lod>=2){
                    box({from-.59,s*.303,2.563},{.025,.027,1.285},rail,steel);
                    box({-4.957,s*.38,3.722},{5.71,.045,.043},rail,steel);
                }
            }
            box({-4.945,0.,3.672},{5.72,.4,.037},rail,steel);
            for(double x:{from+.711,-6.77,-2.89,to-.603}){
                box({x,0.,1.33},{.176,.638,.188},hubTone,steel);
                for(double s:{-1.,1.})if(lod>=2)
                    rod({x,.496*s,1.206},{x,.938*s,1.791},.098,hubTone,steel,4);
            }
            for(int j=0;j<3;j++){
                double x=from+2.45+j*3.23;
                rod({x,0.,3.643},{x,0.,3.839},.293,band,steel,8,true);
            }
        }
        if(lod>=2){
            for(double h:{1.339,3.619})box({from-.281,0.,h},{.359,.34,.031},rail,steel);
            for(int k=0;k<9;k++)box({from-.614,0.,1.373+.282*k},{.031,.33,.023},tin,steel);
            end(from-.603,.409,.825,1.726,1.964,amber);
            if(lod==3)for(double x:{from+.573,-6.77,-2.89,to-.586})ring(x-.059,r+.012,x+.059,r+.012,rail);
        }
    }
    void goods(Model type,int style){
        auto layout=dimensions(type,style);
        bool delivery=type==Delivery,fire=type==Pump,emergency=type==Ambulance;
        bool light=emergency||delivery;
        double f=layout.front,a=layout.back;
        double width=layout.w;
        double roof=layout.high;
        chassis(a+.148,f-.157,width-.466,light?.635:.84);
        for(auto& axle:layout){
            commercialWheel(axle,&axle==&layout.first(),&axle==&layout.first()&&light?1.013:
                            fire||emergency||&axle==&layout.first()?width:0.);
            if(!fire&&!emergency && &axle!=&layout.first())arch(axle,width-.02,.456,1.22,coal,false);
        }
        if(fire){
            forwardCab(layout,type,style);
            // Shuttered lockers and a two-section ladder.
            double b=f-3.503;
            box({(a+b)*.5,0.,2.041},{(b-a)*.5,width,.918},body);
            skirts(layout,a,b,width,.486,1.138,body,1);
            safety(a+.061,f-.17,width+.022,1.145,.462,10,true);
            for(double s:{1.,-1.}){
                double y=s*(width+.032);
                for(int n=0;n<3;n++){
                    double x=a+.136+n*(b-a-.201)/3.;
                    double endX=x+(b-a-.413)/3.;
                    side(y,x,endX,1.607,2.822,tin,steel);
                    if(lod>=2)side(s*(width+.045),x+.11,endX-.11,1.67,1.724,bump,steel);
                    if(lod==3)for(int j=0;j<11;j++)
                        side(s*(width+.047),x,endX,1.727+j*.101,1.744+j*.101,rail,steel);
                }
                box({-.21,.338*s,3.169},{3.821,.051,.073},tin,steel);
                box({-.34,.246*s,3.261},{3.396,.029,.052},gold,steel);
                if(lod>=2)for(double x:{-3.659,-1.795,.256,1.887})
                    box({x,.418*s,3.062},{.064,.111,.107},hubTone,steel);
                if(lod>=1){
                    box({-1.936,.89*s,3.059},{1.852,.214,.139},rail,steel);
                    box({a+.125,s*.98,3.032},{.104,.121,.098},s<0?beacon0:beacon1,lens);
                }
            }
            for(int k=0;k<(lod==3?23:lod>=1?13:0);k++){
                double x=a+.227+(lod==3?.323:.581)*k;
                box({x,0.,3.165},{.026,.337,.025},rail,steel);
                if(lod==3&&k>2&&k<21)box({x-.146,0.,3.259},{.023,.232,.021},tin,steel);
            }
            blueBar(f-.919,2.966,1.006);
            tail(a-.102,width,.861,false,true);
            if(lod>=1){
                end(a-.029,.823,-.823,1.081,2.827,hubTone,steel);
                end(a-.036,.779,-.779,1.138,2.799,tin,steel);
                if(lod>=2){
                    for(int k=0;k<14;k++)end(a-.051,.772,-.772,1.171+k*.115,1.194+k*.115,rail,steel);
                    for(double s:{-1.,1.}){
                        end(a-.06,.855*s,1.171*s,1.167,2.804,red);
                        for(int k=0;k<6;k++){
                            double z=1.295+k*.246;
                            polygon({a-.064,.851*s,z},{a-.064,1.171*s,z-.121},
                                    {a-.064,1.171*s,z},{a-.064,.851*s,z+.119},jacket);
                        }
                        box({a-.071,1.073*s,2.62},{.041,.097,.067},s<0?beacon0:beacon1,lens);
                    }
                    box({a-.091,0,1.254},{.062,.562,.034},rubber,blacktop);
                }
            }
        }else if(light){
            double c=f-2.601,w=1.012;
            chassisCab(layout,emergency);
            if(emergency)ambulanceBody(layout,c);
            else if(style==1){
                // A two-axle open back for short local building deliveries.
                merchantBed(a+.061,c-.014,width-.066,.891,false);
                tail(a-.031,width-.057,.913,false);
            }else{
                crate(a,c-.047,width,.917,roof,style==2?2:5,false);
                if(lod>=1){
                    Rib q{c+.011,f-1.573,w-.126,2.188,.131};
                    Rib r{c+.043,f-1.836,w-.145,2.721,.121};
                    Rib high{c+.052,c+.324,w-.163,roof-.084,.11};
                    if(style!=2){skin(q,r,body);skin(r,high,body,paint,true);}
                    else{
                        skin(q,{c+.081,f-1.703,w-.156,2.386,.122},body,paint,true);
                        for(double s:{-1.,1.})box({c+.077,s*.754,2.679},{.072,.044,.375},rail,steel);
                    }
                    tail(a-.038,width-.061,.939,false);
                    for(double s:{-1.,1.})
                        box({-.08,s*.966,.677},{.773,.042,.106},bump,blacktop);
                }
            }
        }else{
            forwardCab(layout,type,style);
            if(style==aggregateTipper)stoneBed(layout);
            else if(style==concrete)mixer(layout);
            else if(style==refuse)wasteBody(layout);
            else if(style==dropside)merchantBed(a+.073,f-2.515,width-.071,1.221,true);
            else crate(a,f-2.546,width,1.223,roof,style,false);
            if(style!=refuse)tail(a-.027,width,1.218,false);
            serviceTanks(layout);
        }
    }
    #include "BusGlass.hpp"
    #include "StageBus.hpp"
};
inline int trim(Model m,unsigned seed){
    if(cars::light(m))return cars::choose(m,seed);
    if(m==Semi||m==Rigid){
        if(m==Semi&&seed%42==39)return 5;
        if(m==Rigid){
            unsigned r=seed%57;
            if(r==33)return concrete;
            if(r==26)return refuse;
            if(r==17||r==8)return dropside;
        }
        int n=seed%24;
        return n<8?0:n<13?1:n<17?2:n<(m==Semi?21:19)?3:4;
    }
    if(m==Delivery)return seed%5==2?2:seed%13==10?1:0;
    if(m==Coach||m==DoubleDecker||m==ServiceBus)return seed&1;
    return 0;
}
inline Mesh sculpt(Model m,int style,int level,bool trailer=false,cars::WheelFaces* faces=nullptr,
                   CommercialRims* hubs=nullptr){
    if(!trailer&&cars::light(m)){
        cars::Car v(cars::get(m,style),level);
        v.build();
        if(faces)*faces=v.centreFaces;
        v.parts.shrink_to_fit();
        return std::move(v.parts);
    }
    Vehicle x(level);
    x.hubs=hubs;
    if(trailer)x.trailer(style);
    else if(m==Semi)x.unit(style);
    else if(m==Rigid||m==Delivery||m==Pump||m==Ambulance)x.goods(m,style);
    else if(m==Coach||m==ServiceBus||m==DoubleDecker)x.bus(m,style);

    x.parts.shrink_to_fit();
    return std::move(x.parts);
}
struct Stocks{
    // Pin each individual build to the immutable model number. No cache
    // mutation, locks or device allocation on the frame's drawing thread.
    static constexpr int maxStyles=16;
    static constexpr bool fits(){
        for(int i=Hatch;i<=SUV;i++)if(cars::size(Model(i))>maxStyles)return false;
        return true;
    }
    Mesh body[int(SUV)+1][maxStyles][4],trailer[articStyles][4];
    cars::WheelFaces wheels[int(SUV)+1][maxStyles][4]{};
    CommercialRims hubs[int(SUV)+1][maxStyles]{},bogie[articStyles]{};
    Stocks(){
        for(int l=0;l<4;l++){
            for(int a=0;a<articStyles;a++)trailer[a][l]=sculpt(Semi,a,l,true,nullptr,l==3?&bogie[a]:nullptr);
            for(int i=Hatch;i<=SUV;i++){
                Model m=Model(i);
                if(m==Motorcycle)continue;
                bool needed[maxStyles]={};
                for(int a=0;a<256;a++)needed[trim(m,a)]=true;
                for(int a=0;a<maxStyles;a++)if(needed[a])body[i][a][l]=sculpt(m,a,l,false,&wheels[i][a][l],l==3?&hubs[i][a]:nullptr);
            }
        }
    }
};
static_assert(Stocks::fits(),"new car profile exceeds the stock table");
inline const Stocks& stock(){static const Stocks all;return all;}
} // namespace groundfleet::road
