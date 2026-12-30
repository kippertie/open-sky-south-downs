#pragma once
#include "FigureActions.hpp"

namespace activity::places {
inline Colour combine(Colour a,Colour b,double mix){
    return {float(tween(mix,a.x,b.x)),float(tween(mix,a.y,b.y)),float(tween(mix,a.z,b.z))};
}
inline void skinOrb(Shape& a,V p,double scale,Colour c,int lod){
    sphereMesh(a,p,scale,c,lod);
}

inline void torso(Shape& m,const Limb& o,const Fit& fit,const Kit& kit,int lod,uint32_t key){
    const int n=lod>1?14:lod?8:6;
    const V hip=o.hip,chest=o.chest;
    const double zip=layered(kit.cut)?.009:.0;
    constexpr double walks[]={-.059,.155,.341,.55,.762,.917,1.068};
    constexpr double broad[]={1.119,1.043,.921,.954,1.012,1.031,.405};
    constexpr double thick[]={1.159,1.061,.931,1.01,1.064,.947,.557};
    const V spine=(chest-hip).unit(),forward=spine.cross({1.,0.,0.}).unit();
    auto ring=[&](int section,double angle){
        const double front=std::sin(angle);
        double across=(section<2?fit.seat:fit.chest)*broad[section]*std::cos(angle);
        double depth=fit.depth*thick[section]*front+std::max(0.,front)*zip*fit.size;
        if(section<2&&front<0.)depth*=1.+std::min(.28,.579*std::abs(o.bend));
        if(section<2){
            // Keep the hem over the waistband when the trunk bends. The
            // shoulders can turn well before the pelvis follows through.
            const double cuff=layered(kit.cut)?-.041:kit.cut==RaceVest?.027:0.;
            const double h=(walks[section]*.482+(section==0?cuff:0.))*fit.size;
            V seat=hip+V{across,depth,h};
            if(section==0)return seat;
            const double m=.687-.588*std::abs(std::sin(o.bend));
            return seat+(bodyPoint(hip,chest,walks[section],o.twist,across,depth)-seat)*m;
        }
        const V p=bodyPoint(hip,chest,walks[section],o.twist,across,depth);
        if(section==5){
            // The top seams pull up as a hand is raised.
            const double lift=std::max(0.,o.shoulder[across>0.].z-chest.z+.041*fit.size);
            return p+vertical*(std::abs(std::cos(angle))*.74*lift);
        }
        return p;
    };
    auto outward=[&](double angle,double tilt,int h){
        const double az=angle+o.twist*walks[h];
        return V{std::cos(az)*.701,0.,0.}+forward*std::sin(az)+spine*tilt;
    };
    for(int j=0;j<6;j+=lod?1:2)for(int i=0;i<n;++i){
        const double u=i*2.*pi/n,v=(i+1)*2.*pi/n,w=(u+v)*.5;
        const int next=j+(lod?1:2);
        const auto a=ring(j,u),b=ring(j,v),c=ring(next,v),d=ring(next,u);
        const V normal=outward(w,.112+(j==5?.59:0.),j);
        Colour dye=kit.top;
        const bool front=std::sin(w)>.32,back=std::sin(w)<-.31;
        if((kit.cut==RugbyHoops&&(j==1||j==3))||
           (kit.cut==LakelandBackhold&&j<5&&!front&&back)||
           (kit.cut==RaceVest&&(!front&&!back)&&j>0))
            dye=kit.trim;
        if(kit.cut==HighlandDance&&front&&j>2)dye=combine(kit.top,kit.trim,.27+j*.085);
        if(kit.cut==VillageApron&&front&&j<5)dye=kit.trim;
        if(kit.cut==BowlsKnit&&j==0)dye=tone(kit.trim,.87);
        if(kit.cut==CricketWhite&&j==0)dye=tone(kit.top,.91);
        auto cloth=tone(dye,.968+.035*unit(key+uint32_t(i)*158u+uint32_t(j)*29u));
        {
            auto norm=[&](int j,double angle){
                double z=j<3?0.02:j==3?-.093:j==4?.087:j==5?.68:1.49;
                return outward(angle,z,j);
            };
            softPanel(m,a,b,c,d,norm(j,u),norm(j,v),norm(next,v),norm(next,u),cloth);
        }
        if(lod>1&&j==5&&kit.cut!=RaceVest){
            const auto lerp=[](V l,V r,double u){return l+(r-l)*u;};
            const V g=normal*.0024;
            m.face(lerp(d,a,.215)+g,lerp(c,b,.215)+g,c+g,d+g,tone(kit.trim,.89),normal);
        }
    }
    if(!lod&&kit.cut==RaceVest){
        auto base=ring(3,.5*pi);
        auto up=ring(4,.5*pi);
        const V off{fit.chest*.468,0.,0.};
        m.face(base-off,base+off,up+off,up-off,white,forward);
    }
    if(lod){
        if(layered(kit.cut)||kit.cut==VillageApron){
            if(kit.cut==VillageApron){
                const V half{fit.seat*.94,0.,0.};
                const V belt=hip+V{0.,fit.depth*1.19,.035*fit.size};
                const V hem=belt+V{0.,.021,-.292}*fit.size;
                m.face(belt-half,belt+half,hem+half*.87,hem-half*.87,tone(kit.trim,.959),{0.,1.,0.});
                if(lod>1){
                    const V pocket=hem+V{0.,.007,.055}*fit.size;
                    m.face(pocket-half*.651,pocket+half*.651,pocket+half*.68+vertical*.105,
                           pocket-half*.68+vertical*.105,tone(kit.trim,.842),{0.,1.,0.});
                }
            }else for(int j=0;j<5;++j){
                auto p=ring(j,pi*.50)+forward*.004,q=ring(j+1,pi*.50)+forward*.004;
                m.beam(p,q,.005,.005,tone(kit.top,.52),4);
            }
            if(lod>1)for(double side:{-1.,1.}){
                const V u=ring(2,pi*.50-side*.54)+forward*.005;
                const V v=u+V{side*.037,-.016,.062};
                m.beam(u,v,.005,.005,tone(kit.top,.71),4);
            }
        }else if(kit.cut==RaceVest||kit.cut==RugbyHoops||kit.cut==ClubKit){
            // Attach the number to the front panels rather than
            // laying a rectangle through the runner's bent torso.
            const bool bib=kit.cut==RaceVest;
            auto at=[&](double x,double z){
                double a=pi*.50 + (bib?.643*x:.427+.136*x);
                V low=ring(3,a),up=ring(4,a);
                return low+(up-low)*(bib?z:.33+.483*z)+forward*.004;
            };
            int sectors=bib?6:2;
            for(int k=0;k<sectors;++k){
                double u=k*2./sectors-1.,v=(k+1)*2./sectors-1.;
                m.face(at(u,0.),at(v,0.),at(v,1.),at(u,1.),bib?white:kit.trim,{0,1,0});
            }
            if(bib&&lod>1)for(int digit=0;digit<3;digit++){
                double x=-.519+.519*digit;
                V d=forward*.007;
                constexpr int numbers[10]={63,6,91,79,102,109,125,7,127,111};
                int mask=numbers[(key/(digit==0?100:digit==1?10:1))%10];
                auto stroke=[&](int i,double a,double b,double u,double v){
                    if((mask>>i)&1)m.beam(at(x+.123*a,.5+.31*b)+d,at(x+.123*u,.5+.31*v)+d,.004,.004,{59,74,85},4);
                };
                stroke(0,-1,1,1,1);stroke(1,1,1,1,0);stroke(2,1,0,1,-1);
                stroke(3,1,-1,-1,-1);stroke(4,-1,-1,-1,0);stroke(5,-1,0,-1,1);stroke(6,-1,0,1,0);
            }
        }
    }
}

inline void head(Shape& a,V c,double scale,uint32_t key,const Kit& kit,int lod){
    const Colour skin=complexion[key%std::size(complexion)],shade=hair[(key>>3)%std::size(hair)];
    const bool shell=kit.cut==CricketHelmet||kit.cut==CricketKeeper;
    const bool beret=kit.cut==PipingUniform;
    const bool soft=(kit.extras&SoftHat)!=0;
    const bool hood=kit.cut==Raincoat&&soft&&unit(key+553u)>.38;
    const bool capped=kit.cap||shell||beret||soft;
    const double cranial=.922+.101*unit(key+666u);
    const bool fringe=!capped&&unit(key+813u)>.54;
    const bool braid=!capped&&unit(key+382u)>.70;
    const bool beard=!capped&&!braid&&unit(key+889u)>.77;
    const auto cap=shell?Colour{49,66,79}:beret?Colour{43,48,56}:hood?tone(kit.top,.96):kit.trim;
    if(!lod){
        LimbSkin patch(a,6,{1.,0.,0.});
        patch.ring(c+V{0,.017,-.098}*scale,vertical,.056*scale,.062*scale,skin);
        patch.ring(c+V{0,.002,.011}*scale,vertical,.089*scale,.097*scale,skin);
        patch.ring(c+vertical*.069*scale,vertical,(shell?.114:.093)*scale,.093*scale,skin);
        patch.ring(c+vertical*.112*scale,vertical,.061*scale,.064*scale,capped?cap:shade);
        patch.close(c+vertical*.129*scale,vertical,capped?cap:shade);
        if(hood||shell){
            a.beam(c+V{0,-.054,-.103}*scale,c+V{0,-.041,.073}*scale,.082*scale,.09*scale,cap,5);
        }
        if(capped&&!beret&&!hood)a.tri(c+V{-.073,.032,.063}*scale,c+V{.073,.032,.063}*scale,c+V{0,.152,.049}*scale,cap,vertical);
        if(braid)a.beam(c+V{0,-.077,.051}*scale,c+V{.01,-.112,-.082}*scale,.041*scale,.027*scale,shade,5);
        return;
    }
    struct Ring {double z,rx,ry,y;};
    constexpr Ring bands[]={{-.109,.037,.051,.032},{-.069,.064,.078,.015},{-.029,.077,.088,.008},
        {.021,.083,.093,.001},{.058,.085,.091,-.007},{.091,.074,.078,-.011},{.112,.039,.043,-.013}};
    const int n=lod>1?16:8;
    auto p=[&](V v){return c+V{v.x*cranial,v.y,v.z}*scale;};
    auto ring=[&](const Ring& q,double u){return p({q.rx*std::cos(u),q.y+q.ry*std::sin(u),q.z});};
    const auto hairTone=combine(shade,{135,123,112},std::max(0.,unit(key+443u)-.75)*2.);
    for(int j=0;j<6;++j)for(int i=0;i<n;++i){
        const double u=i*2.*pi/n,v=(i+1)*2.*pi/n,w=(u+v)*.5;
        const V p0=ring(bands[j],u),q=ring(bands[j],v),r=ring(bands[j+1],v),s=ring(bands[j+1],u);
        const double fringeLine=fringe?.68+.22*std::cos(w):.444;
        const bool covered=j>=5||(j>=4&&std::sin(w)<fringeLine)||(j>=3&&std::sin(w)<.202)||
            (j>=1&&std::sin(w)<-.34)||(j==2&&std::sin(w)<.012);
        const Colour colour=covered?(capped&&j>=5?cap:hairTone):beard&&(j==0||(j==1&&std::sin(w)<.49))?
                     combine(skin,hairTone,.622):skin;
        {
            auto norm=[&](int j,double angle){
                constexpr double slope[]={-.811,-.509,-.147,-.043,.158,.51,1.369};
                return V{std::cos(angle),std::sin(angle),slope[j]};
            };
            softPanel(a,p0,q,r,s,norm(j,u),norm(j,v),norm(j+1,v),norm(j+1,u),colour);
        }
        if(j==5)a.tri(s,r,p({0,-.011,.1135}),capped?cap:hairTone,vertical);
    }
    if(capped){
        const double radius=shell?.114:beret?.093:hood?.107:soft?.092:.096;
        const double brimHeight=beret?.089:.058,rim=shell?.099:soft?.061:.101;
        if(lod>1){
            const double w=radius*scale;
            V top=p({beret?-.028:.0,-.011,beret?.136:shell?.155:.134});
            figurePart(a,p({0,-.005,brimHeight-.005}),top,{1,0,0},cap,16,
                {{-.124,w*.904,w*.929},{0.,w,w*1.052},{.358,w*.979,w*1.026},
                 {.711,w*.837,w*.874},{.918,w*.526,w*.634},{1.,w*.019,w*.021}});
        }else a.beam(p({0,-.005,brimHeight-.003}),p({0,-.011,.121+(shell?.023:0.)}),
               radius*scale,radius*.926*scale,cap,8,true);
        if(hood){
            for(int i=0;i<n;++i){
                const double u=i*2.*pi/n,v=(i+1)*2.*pi/n;
                if(std::sin((u+v)*.5)>.71)continue;
                const V lo=p({.079*std::cos(u),.074*std::sin(u)-.044,-.152});
                const V r=p({.079*std::cos(v),.074*std::sin(v)-.044,-.152});
                a.face(lo,r,p({.101*std::cos(v),.097*std::sin(v)-.010,.081}),
                       p({.101*std::cos(u),.097*std::sin(u)-.010,.081}),cap,
                       V{std::cos(u),std::sin(u),0});
                if(lod>1&&std::sin((u+v)*.5)>.50)
                    a.beam(lo,p({.116*std::cos(u),.111*std::sin(u)-.014,.089}),.005,.005,
                           tone(cap,.78),5);
            }
        }else if(!beret){
            const double run=soft?2.*pi:pi;
            auto edge=[&](double v){return p({radius*std::cos(v),.048+rim*std::sin(v),brimHeight-.014*std::sin(v)});};
            for(int i=0;i<n;++i)a.tri(p({0,.041,brimHeight}),edge(run*i/n),edge(run*(i+1)/n),cap,vertical);
        }else if(lod>1){
            a.beam(p({-.066,.047,.089}),p({-.066,.059,.089}),.024*scale,.021*scale,{174,166,141},8,true);
        }
    }
    if(braid){
        const double end=-.117-.103*unit(key+523u);
        a.beam(p({0,-.069,.034}),p({.022,-.129,-.051}),.041*scale,.031*scale,hairTone,7,true);
        a.beam(p({.022,-.129,-.051}),p({.042,-.098,end}),.031*scale,.016*scale,hairTone,7,true);
        if(lod>1)a.beam(p({.027,-.121,-.075}),p({.032,-.115,-.089}),.028*scale,.022*scale,tone(kit.trim,.76),7,true);
    }
    if(shell){
        constexpr Colour wire{149,160,158};
        for(double side:{-1.,1.}){
            a.beam(p({side*.097,.053,.040}),p({side*.091,.127,-.069}),.006*scale,.006*scale,wire,5);
            a.beam(p({side*.094,.029,-.054}),p({side*.091,.127,-.068}),.006*scale,.006*scale,wire,5);
            a.beam(p({side*.091,.127,-.068}),p({side*.047,.143,-.083}),.005*scale,.005*scale,wire,5);
        }
        a.beam(p({-.047,.144,-.083}),p({.047,.144,-.083}),.005*scale,.005*scale,wire,5);
        if(lod>1)for(double z:{-.046,-.016,.011})
            a.beam(p({-.092,.129,z}),p({.092,.129,z}),.004*scale,.004*scale,wire,5);
    }
    if(lod>1){
        if(!capped){
            const bool waves=unit(key+1139u)>.426;
            double hairline=fringe?.049:.074;
            auto lock=[&](double u,double c){
                double az=u-.159*c,front=std::sin(az),back=std::min(front,0.);
                double h=hairline-.017*(1.-front)+back*.079+.007*std::sin(3.*u+key%6);
                double radius=std::cos(c*1.514)*(1.+.034*std::cos(4.*u+c));
                return p({(.077+.007*waves)*radius*std::cos(az)+.008*c,
                         -.011+(.088+.009*waves)*radius*front-.011*c,
                         h+(.126+.008*waves-h)*std::sin(1.57*c)});
            };
            for(int i=0;i<12;i++){
                double u=i*pi/6,v=u+pi/6;
                for(int j=0;j<3;j++){
                    double w=j/3.,z=(j+1)/3.;
                    auto direction=[&](double i,double t){return (lock(i,t)-c).unit();};
                    softPanel(a,lock(u,w),lock(v,w),lock(v,z),lock(u,z),
                              direction(u,w),direction(v,w),direction(v,z),direction(u,z),
                              tone(hairTone,.923+.11*unit(key+uint32_t(i)*1481u)));
                }
            }
        }
        const double nose=.108+.009*unit(key+543u);
        a.tri(p({-.018,.087,-.035}),p({.016,.088,-.034}),p({0,nose,-.017}),skin,{0,1,0});
        a.tri(p({-.018,.087,.019}),p({-.018,.087,-.035}),p({0,nose,-.017}),skin,{0,1,0});
        a.tri(p({.018,.087,.019}),p({0,nose,-.017}),p({.016,.088,-.034}),skin,{0,1,0});
        for(double x:{-.033,.033}){
            const double ey=.087;
            a.face(p({x-.012,ey,.014}),p({x+.012,ey,.018}),p({x+.009,ey+.001,.024}),p({x-.009,ey,.022}),
                   combine(skin,white,.273),{0,1,0});
            a.beam(p({x+.002,ey+.003,.014}),p({x+.002,ey+.003,.021}),.004,.0037,tone(shade,.72),5);
            a.beam(p({x-.013,ey,.032}),p({x+.013,ey,.033}),.0035,.0035,tone(shade,.83),5);
        }
        a.beam(p({-.019,.094,-.058}),p({.019,.094,-.059}),.0026,.0021,combine(skin,{130,67,64},.34),5);
        if(!shell)for(double side:{-1.,1.}){
            a.beam(p({side*.078,-.002,-.041}),p({side*.081,-.004,.004}),.0112*scale,.012*scale,skin,6,true);
            a.beam(p({side*.085,.003,-.031}),p({side*.087,.003,-.008}),.0055*scale,.004*scale,tone(skin,.81),5);
        }
        if(kit.extras&Eyewear){
            const Colour rimColour{58,65,70};
            for(double side:{-1.,1.}){
                const V mid{side*.039,.097,.021};
                auto point=[&](int i){return p(mid+V{.026*std::cos(i*pi/4.),0.,.020*std::sin(i*pi/4.)});};
                for(int i=0;i<8;++i)a.beam(point(i),point(i+1),.0037,.0037,rimColour,4);
                a.beam(p({side*.070,.10,.032}),p({side*.086,.018,.035}),.0047,.0047,rimColour,4);
            }
            a.beam(p({-.018,.098,.026}),p({.018,.098,.026}),.0036,.0036,rimColour,4);
        }
    }
}

inline void kilt(Shape& a,V hip,double scale,const Kit& kit,Gesture g,double t,uint32_t seed,int lod){
    const double twirl=std::sin(2.*pi*g.u);
    const bool dancing=g.action==Fling;
    const double flare=dancing?.087+.104*std::abs(twirl):.037;
    const V waist=hip+V{0,-.006,.071}*scale;
    const V rim=hip+V{.042*twirl,dancing?.061:.032,-.378}*scale;
    const int n=lod>1?20:lod?13:8,bands=lod?6:3;
    const double shift=kit.cut==HeavyKilt?.019:.0;
    for(int j=0;j<bands;++j)for(int i=0;i<n;++i){
        auto ring=[&](int k,int b){
            const double u=k*2.*pi/n,f=double(b)/bands;
            const double pleat=1.+(k%2?.082:-.021)*f*f;
            const double swing=twirl*.12*f+dancing*.047*std::sin(u*3.+t*3.1)*f;
            return waist+(rim-waist)*f+V{(tween(f,.148,.203)+flare*f)*std::cos(u+swing)*pleat,
                (tween(f,.104,.165)+flare*f)*std::sin(u+swing)*pleat,
                f*.023*std::cos(u+1.93)+shift+(dancing?.084*f*std::max(0.,-twirl*std::cos(u)):0.)}*scale;
        };
        const V p=ring(i,j),q=ring(i+1,j),r=ring(i+1,j+1),s=ring(i,j+1);
        const V normal{std::cos((i+.5)*2.*pi/n),std::sin((i+.5)*2.*pi/n),-.23};
        Colour cloth=kit.shorts;
        const int cross=(i+int(seed%7u))%6, horizontal=(j+2)%5;
        if(cross==0||horizontal==1)cloth=combine(cloth,kit.trim,cross==0&&horizontal==1?.58:.34);
        if(cross==2||horizontal==3)cloth=combine(cloth,{45,49,57},.37);
        if(j==0)cloth=tone(cloth,.83);
        a.face(p,q,r,s,tone(cloth,.87+(i%2)*.17),normal);
    }
    if(lod){
        const V q=waist+V{0,.112,-.036}*scale;
        const Colour leather{54,49,44};
        a.beam(q+V{-.079,0,0}*scale,q+V{.079,0,0}*scale,.027*scale,.027*scale,leather,6,true);
        a.beam(q+V{0,.010,-.033}*scale,q+V{.005,.031,-.19}*scale,.071*scale,.050*scale,
               kit.cut==HighlandDance?tone(kit.trim,.92):Colour{124,114,98},8,true);
        if(lod>1)for(double side:{-1.,0.,1.})
            a.beam(q+V{side*.035,.069,-.029}*scale,q+V{side*.032,.084,-.121}*scale,
                   .009*scale,.006*scale,leather,5);
    }
}

inline void shirtGear(Shape& a,const Limb& o,const Fit& fit,const Kit& kit,int lod){
    if(!lod){
        if(kit.extras&ScoutPack){
            auto base=bodyPoint(o.hip,o.chest,.18,o.twist,0.,-fit.depth*1.33);
            auto top=bodyPoint(o.hip,o.chest,.85,o.twist,0.,-fit.depth*1.46);
            a.beam(base,top,fit.chest*.633,fit.chest*.673,tone(kit.trim,.65),5,true);
        }
        return;
    }
    const V chest=o.chest,hip=o.hip;
    const double w=fit.chest,size=fit.size;
    auto front=[&](double side,double frac,double layer=0.){
        double radius=std::sqrt(std::max(0.,1.-side*side));
        return bodyPoint(hip,chest,frac,o.twist,side*w,fit.depth*(radius*(1.012+.053*frac)+layer));
    };
    if(kit.extras&ScoutPack){
        const V b=bodyPoint(hip,chest,.105,o.twist,0.,-1.41*fit.depth);
        const V c=bodyPoint(hip,chest,.91,o.twist,0.,-1.16*fit.depth);
        const V f=V{1,0,0}.cross(hip-chest).unit();
        auto hoseColour=tone(kit.trim,.68);
        figurePart(a,b,c,{1,0,0},hoseColour,lod>1?9:6,{{0.,w*.451,w*.293},
            {.178,w*.73,w*.51},{.713,w*.711,w*.46},{.899,w*.641,w*.433},{1.,w*.369,w*.215}});
        if(lod>1){
            for(auto side:{-1.,1.}){
                const V p=front(side*.637,.895,.085),q=front(side*.692,.339,.051);
                a.beam(p,q,.016*size,.023*size,hoseColour,6,true);
                a.beam(p,p-f*(.178*size)+vertical*.032,.017*size,.022*size,hoseColour,5,true);
            }
        }
    }
    if(kit.extras&Collar||kit.cut==PipingUniform)
        a.beam(chest+vertical*(.025*size),chest+vertical*(.069*size),.069*size,.059*size,kit.trim,9,true);
    if(kit.cut==MorrisWhite||kit.cut==PipingUniform){
        for(double k:{-1.,1.}){
            if(k>0.&&kit.cut==PipingUniform)break;
            for(int j=0;j<7;j++){
                auto sash=[&](double i,double s){
                    return front((.641-i*1.282)*k+s,.918-.787*i,k>0.?.136:.095);
                };
                const double u=j/7.,v=(j+1)/7.;
                a.face(sash(u,-.135),sash(u,.135),sash(v,.135),sash(v,-.135),kit.trim,{0,1,0});
            }
        }
    }
    if(kit.cut==BowlsKnit){
        const auto a0=front(-.504,.887,.048),b=front(0.,.623,.043),c=front(.504,.887,.048);
        a.beam(a0,b,.009,.009,kit.trim,5);
        a.beam(b,c,.009,.009,kit.trim,5);
    }
}
inline void armWithFabric(Shape& a,V shoulder,V elbow,V hand,const Fit& fit,
                          const Kit& kit,Colour skin,int lod,Action action,double side){
    const int sides=lod>1?8:lod?6:4;
    const bool coat=layered(kit.cut)||kit.cut==MatchOfficial||kit.cut==VillageApron;
    const double size=fit.size,r=fit.sleeve;
    const double reach=coat?1.304:kit.cut==RaceVest?.087:kit.cut==TennisKit?.52:
        kit.longLeg&&!kit.pads?.86:.64;
    const auto sleeve=reach>1.?elbow+(hand-elbow)*(reach-1.)*2.53:shoulder+(elbow-shoulder)*reach;
    const bool gloved=kit.pads||kit.keeper;
    const V arm=(elbow-shoulder).unit(),wrist=(hand-elbow).unit();
    const V across{side,0.,0.};
    if(lod<2){
        const double pad=r*(lod?1.034:1.119);
        LimbSkin seam(a,lod?6:4,across);
        const auto fore=coat?kit.top:skin;
        const auto top=kit.cut==RaceVest?skin:kit.top;
        const auto flexed=(arm+wrist).unit();
        seam.ring(shoulder-arm*.921*pad,arm,pad*.27,pad*.32,top);
        seam.ring(shoulder,arm,pad,pad,top);
        if(!coat){
            const auto width=pad*(.979-.191*reach);
            if(lod)seam.ring(sleeve-arm*(.018*size),arm,width*1.021,width*1.01,top);
            seam.ring(sleeve,arm,width,width,lod&&reach>.1?kit.trim:top);
        }
        const auto width=pad*(coat?.797:.627);
        if(lod&&reach<.73)seam.ring(elbow-arm*(.057*size),arm,width*1.089,width*1.071,fore);
        seam.ring(elbow,flexed,width,width*1.1,fore);
        if(lod)seam.ring(elbow+wrist*(.085*size),wrist,width*1.086,width*1.07,fore);
        const auto palm=gloved?white:skin;
        seam.ring(hand-wrist*(.065*size),wrist,pad*(coat?.54:.455),pad*.48,fore);
        seam.ring(hand,wrist,(gloved?.05:.038)*size,(gloved?.042:.031)*size,palm);
        seam.ring(hand+wrist*.062*size,wrist,.011*size,.012*size,palm);
        return;
    }
    if(lod>1){
        const Colour armColour=coat?kit.top:skin;
        // The fitted sleeve overlaps both the shirt and the bare arm.
        const V cap=shoulder-V{side*.008*size,0,0};
        const Colour dye=kit.cut==RaceVest?skin:kit.top;
        figurePart(a,cap-arm*(1.05*r),shoulder+arm*(.37*r),across,dye,8,
            {{0.,.025*r,.038*r},{.138,.579*r,.67*r},{.383,.891*r,.938*r},
             {.718,1.017*r,1.023*r},{1.,.957*r,.96*r}});
        if(coat){
            figurePart(a,shoulder,elbow,across,kit.top,9,{
                {0.,r*1.031,r},{.239,r*.976,r*.969},{.43,r*.917,r*.916},
                {.785,r*.841,r*.819},{1.,r*.735,r*.724}});
        }else{
            const double taper=r*(.971-.197*reach);
            figurePart(a,shoulder,sleeve,across,kit.top,9,{
                {0.,r*1.011,r},{.357,r*.985,r},{.786,taper*1.028,taper*1.066},
                {1.,taper,taper}});
            figurePart(a,sleeve,elbow,across,skin,9,{
                {-.127,taper*.851,taper*.867},{.252,taper*.87,taper*.871},
                {.566,taper*.842,taper*.834},{.87,r*.597,r*.629},{1.,r*.567,r*.546}});
        }
        double jointRadius=r*(coat?.759:.591);
        fabricOval(a,elbow,arm+wrist,across,jointRadius*1.07,jointRadius,jointRadius,armColour,8);
        V end=hand-wrist*(.045*size);
        V cuff=coat?sleeve:end;
        figurePart(a,elbow,cuff,across,tone(armColour,.986),8,{
            {-.022,jointRadius*.981,jointRadius*.979},
            {.218,r*(coat?.763:.639),r*(coat?.741:.644)},
            {.479,r*(coat?.674:.597),r*(coat?.707:.59)},
            {.836,r*(coat?.572:.449),r*(coat?.561:.416)},
            {1.,r*(coat?.521:.401),r*(coat?.521:.341)}});
        if(coat)a.beam(sleeve-wrist*.012*size,end,r*.464,.028*size,skin,sides);
    }
    const auto hem=sleeve-(coat?wrist:arm)*.021*size;
    const double radius=reach>1.?r*.552:r*(.998-.177*reach);
    if(reach>.10)a.beam(hem,sleeve,radius,radius,tone(kit.trim,.92),sides);
    const bool extended=action==Catch||action==Clap||action==Fling||action==Umpire||
               (action==Serve&&side<0.);
    const bool hold=action==Bat||action==Backhold||action==Bowl||action==Tug||action==Piping||action==CaberLift||
        action==PointFlag||action==Sip||action==MorrisStep||action==Swing||action==Carry||action==Deliver||
        (action==Serve&&side>0.);
    figureHand(a,hand,wrist,size,side,skin,kit.trim,gloved,hold,extended,lod);
}

inline void legWithFabric(Shape& a,V root,V knee,V foot,int i,double size,double build,
                          const Kit& kit,Colour skin,int lod,double toe){
    const double wide=size*std::sqrt(build)*.941;
    const int sides=lod>1?8:lod?6:4;
    const bool kilted=skirt(kit.cut);
    const double shortSpan=kit.cut==RaceVest?.49:kit.cut==RugbyHoops?.60:kit.cut==TennisKit?.61:.73;
    const V thigh=kit.longLeg?knee:root+(knee-root)*shortSpan;
    const Colour fabric=kit.shorts;
    const V across{1.,0.,0.};
    if(lod>1){
        auto colour=kit.longLeg?fabric:skin;
        if(!kilted){
            figurePart(a,root,thigh,across,fabric,10,{
                {-.097,.062*wide,.056*wide},{0.,.087*wide,.093*wide},
                {.27,.095*wide,.101*wide},{.623,.086*wide,.095*wide},
                {.934,.079*wide,.081*wide},{1.,.074*wide,.076*wide}});
            if(!kit.longLeg&&kit.cut!=LakelandBackhold)
                a.beam(thigh+(root-thigh).unit()*(.026*size),thigh,.083*wide,.078*wide,tone(fabric,.858),10);
        }
        if(!kit.longLeg||kilted){
            V bare=kilted?knee+(root-knee)*.666:thigh;
            figurePart(a,bare,knee,across,skin,9,{
                {-.214,.065*wide,.067*wide},{.12,.072*wide,.073*wide},
                {.44,.063*wide,.072*wide},{.78,.056*wide,.06*wide},{1.,.053*wide,.051*wide}});
        }
        double w=wide*(kit.longLeg?.073:.053);
        fabricOval(a,knee,foot-root,across,1.214*w,w,1.081*w,colour,9);
    }
    const bool tall=kilted||kit.cut==MorrisWhite;
    const double tuck=kit.longLeg?0.:tall?.091:kit.cut==RaceVest?.86:kit.cut==TennisKit?.71:.26;
    const V sock=knee+(foot-knee)*tuck;
    const auto sockDye=kit.longLeg?kit.shorts:kit.sock;
    if(lod>1){
        if(!kit.longLeg){
            auto skinRadius=wide*(tuck>.59?.036:.056);
            figurePart(a,knee,sock,across,skin,sides,{
                {0.,.051*wide,.052*wide},{.283,.054*wide,.056*wide},
                {.504,.055*wide,.061*wide},{.828,skinRadius*1.034,skinRadius*1.068},
                {1.,skinRadius,skinRadius}});
        }
        const double width=wide*(kit.longLeg?.073:tuck>.59?.041:.058);
        const double narrow=wide*(kit.longLeg?.056:.035);
        figurePart(a,sock,foot,across,sockDye,9,{
            {-.047,width*.914,width*.957},{.076,width,width},
            {.265,width*1.01,width*1.132,-.01*size},{.472,width*.939,width},
            {.831,narrow*.972,narrow*.987},{1.,narrow,narrow*1.05}});
        if(!kit.longLeg)
            a.beam(sock,sock+(foot-sock)*.081,width*1.035,width*1.028,tone(sockDye,.874),sides,true);
    }else{
        LimbSkin seam(a,lod?6:4,across);
        const V up=(knee-root).unit(),shin=(foot-knee).unit(),mid=(up+shin).unit();
        const double fill=wide*(lod?1.049:1.119);
        if(!kilted){
            seam.ring(root-up*.038*size,up,.079*fill,.091*fill,fabric);
            if(lod||kit.longLeg)seam.ring(root+(knee-root)*.32,up,.093*fill,.097*fill,fabric);
            if(!kit.longLeg)seam.ring(thigh,up,.076*fill,.079*fill,fabric);
        }else seam.ring(knee-up*.23*size,up,.071*fill,.073*fill,skin);
        double w=fill*(kit.longLeg?.076:.057);
        seam.ring(knee,mid,w,w*1.107,kit.longLeg?fabric:skin);
        if(!kit.longLeg&&tuck<.68)seam.ring(sock,shin,.056*fill,.06*fill,skin);
        if(lod||tuck>.68)seam.ring(knee+(foot-knee)*.383,shin,(kit.longLeg?.071:.055)*fill,
                (kit.longLeg?.079:.063)*fill,tuck>.68?skin:sockDye);
        if(tuck>.68)seam.ring(sock,shin,.039*fill,.042*fill,skin);
        seam.ring(foot,shin,fill*(kit.longLeg?.054:.036),fill*(kit.longLeg?.057:.037),sockDye);
    }
    if(kit.pads){
        const V guard=(foot-knee).unit().cross({-1.,0.,0.}).unit();
        const V p=knee+guard*(.057*size),q=foot+guard*(.058*size)+(knee-foot)*.092;
        a.beam(p,q,.080*size,.056*size,tone(white,.94),sides,true);
        if(lod)for(double side:{-.042,0.,.042})
            a.beam(p+(V{side,0,0}+guard*.067)*size,q+(V{side,0,0}+guard*.047)*size,.007*size,.006*size,tone(white,.78),5);
        if(lod>1)
            for(double at:{.27,.68}) {
                const V z=p+(q-p)*at-V{0,.033,0}*size;
                a.beam(z+V{-.052,0,0}*size,z+V{.052,0,0}*size,.015*size,.015*size,tone(white,.79),6);
            }
    }else if(tall&&lod){
        const auto t=sock+V{0,.003,-.052}*size;
        a.beam(sock,t,.053*wide,.050*wide,tone(kit.trim,.87),sides);
        if(kit.cut==MorrisWhite||kit.cut==HighlandDance){
            for(int j=0;j<(lod>1?5:2);++j){
                const V p=sock+(foot-sock)*(.114+(j%3)*.16)+V{(j&1?.03:-.030),.047,0.}*size;
                a.beam(p,p+vertical*(.027*size),.012*size,.011*size,kit.cut==MorrisWhite?
                       Colour{185,146,68}:kit.trim,6,true);
            }
        }
    }
    const bool field=kit.cut==ClubKit||kit.cut==RugbyHoops||kit.cut==RaceVest;
    const double side=i==0?-1.:1.;
    Shape shoeFrame{a.m,a.basis,a.sun};
    shoeFrame.basis.o=a.at(foot);
    const V up=a.basis.u,forward=a.basis.f;
    shoeFrame.basis.f=forward*std::cos(toe)-up*std::sin(toe);
    shoeFrame.basis.u=up*std::cos(toe)+forward*std::sin(toe);
    const Colour shoe=kit.pads||kit.cut==TennisKit||kit.cut==BowlsKnit?Colour{219,216,202}:
        field?combine({46,52,57},kit.trim,.21):Colour{57,56,52};
    if(lod>1){
        figureShoe(shoeFrame,{},size,wide,side,shoe,field?kit.trim:tone(shoe,.69),
                   kit.trim,field,kit.pads||kit.cut==TennisKit);
    }else{
        V b=V{-.007*side,-.071,-.019}*size,tip=V{.019*side,.184,-.035}*size;
        if(lod)figurePart(shoeFrame,b,tip,{-1,0,0},shoe,6,
            {{0.,.027*wide,.043*size},{.25,.048*wide,.061*size,.018*size},
             {.711,.058*wide,.039*size},{1.,.026*wide,.024*size}});
        else figurePart(shoeFrame,b,tip,{-1.,0.,0.},shoe,4,
            {{0.,.03*size,.042*size},{.239,.058*wide,.061*size,.019*size},
             {.762,.063*wide,.037*size},{1.,.012*wide,.017*size}});
    }

}

inline void rugbyBall(Shape& a,V centre,V axis,double s,int lod,Colour trim){
    const V f=axis.unit(),d=f*(.147*s);
    V across=f.cross(vertical);
    if(across.dot(across)<.002)across=f.cross({1.,0.,0.});
    across=across.unit();
    const V up=f.cross(across);
    if(lod>1){
        constexpr int ends=10,panels=14;
        auto ring=[&](int i,int j){
            double x=pi*(i+.016)/(ends+.032),u=j*(2.*pi/panels);
            return centre+d*std::cos(x)+(across*std::cos(u)+up*std::sin(u))*(.092*s*std::sin(x));
        };
        auto norm=[&](V p){
            const V radial=p-centre;
            return (radial-f*(.606*radial.dot(f))).unit();
        };
        for(int i=0;i<ends;++i)for(int j=0;j<panels;++j){
            auto q=ring(i,j),r=ring(i+1,j),v=ring(i+1,j+1),w=ring(i,j+1);
            auto dye=(j%7==0||j%7==3)?combine(trim,white,.47):i==1||i==8?combine(trim,white,.72):white;
            softPanel(a,q,r,v,w,norm(q),norm(r),norm(v),norm(w),dye);
        }
    }else figurePart(a,centre-d,centre+d,across,white,lod?8:5,
        {{0.,.004*s,.004*s},{.19,.071*s,.071*s},{.5,.091*s,.091*s},{.81,.071*s,.071*s},{1.,.004*s,.004*s}});
}
inline void caber(Shape& a,V heel,V axis,double scale,int lod,uint32_t seed){
    const auto step=axis*(caberLength*scale);
    const Colour wood{165,125,82};
    a.beam(heel,heel+step,.061*scale,.114*scale,wood,lod>1?12:lod?8:6,true);
    if(lod>1){
        V side=axis.cross({1.,0.,0.});
        if(side.dot(side)<.05)side=axis.cross({0.,1.,0.});
        side=side.unit();
        for(int i=1;i<=4;++i){
            const double u=unit(seed+uint32_t(i)*317u)*2.*pi;
            const V normal=(side*std::sin(u)+axis.cross(side)*std::cos(u))*scale;
            a.beam(heel+step*.043+normal*.063,heel+step*.92+normal*.109,.004,.003,tone(wood,.774),4);
        }
    }
}
inline void towline(Shape& a,V p,V q,int lod){
    const V span=q-p;
    if(span.dot(span)<1.e-8)return;
    const double r=.017;
    a.beam(p,q,r,r,{179,153,113},lod>1?8:5,true);
    if(lod>1){
        const V along=span.unit(),side=along.cross(vertical).unit()*r;
        const V top=side.cross(along);
        // Light and dark strands suggest the lay of the hemp without
        // running a helical surface down the full twelve-person rope.
        a.beam(p+top*.894+side*.346,q+top*.894+side*.346,.003,.003,{208,187,139},4);
        a.beam(p-side*.918,q-side*.918,.003,.003,{132,111,83},4);
    }
}
inline void playerProp(Shape& a,const Limb& o,const Kit& kit,Gesture g,double t,uint32_t seed,double scale,int lod){
    const double stroke=sweep(g);
    const V hand=o.hands[1];
    if(g.action==Deliver&&g.u<bowlRelease){
        const V ball=greenBowl(o,scale);
        sphereMesh(a,ball,.069*scale,{80,71,57},lod>1?3:lod?1:0);
        if(lod>1){
            const auto c=ball+V{0,.066,.005};
            a.beam(c+V{-.017,0,0},c+V{.017,0,0},.006,.006,kit.trim,5);
        }
    }
    if(g.showBall&&((g.action==Bowl&&g.u<cricketRelease)||g.action==Stand||g.action==Jog))
        sphereMesh(a,cricketBall(o,scale),.039*scale,{157,57,42},lod>1?2:0);
    if(g.action==Kick&&g.showBall){
        const double action=ease((g.u-.45)/.325);
        // The ball leaves the toe at the end of the forward swing.
        const V centre=V{.134,.476+.549*action,.108+.255*std::sin(pi*action)}*scale;
        if(lod>1)stitchedBall(a,centre,.108*scale,{221,224,204});
        else sphereMesh(a,centre,.108*scale,{221,224,204},0);
    }
    if(g.action==Bat||kit.cut==CricketHelmet){
        const V f=g.action==Bat?batAxis(stroke):V{.052,-.606,-.79}.unit();
        const V grip=hand-f*.16*scale,start=hand+f*.144*scale,end=hand+f*.789*scale;
        const V wide=f.cross({0,.35,.94}).unit()*(.058*scale),rim=f.cross(wide).unit()*.020*scale;
        a.beam(grip,start,.014*scale,.018*scale,{58,62,58},lod?7:5,true);
        a.face(start-wide*.73,start+wide*.74,end+wide*.92,end-wide*.93,{192,166,120},rim);
        a.face(start+wide*.74-rim,start-wide*.73-rim,end-wide*.93-rim,end+wide*.92-rim,{164,139,99},rim*(-1));
        for(double side:{-1.,1.}){
            const V w=wide*side;
            a.face(start+w*.74,start+w*.74-rim,end+w*.92-rim,end+w*.92,{149,116,79},w);
        }
        if(lod>1){
            const V p=end+(start-end)*.096;
            a.face(start-wide*.41+rim*.03,start+wide*.41+rim*.03,p+wide*.36+rim*.03,p-wide*.36+rim*.03,
                   {153,119,80},rim,.91f);
        }
    }else if(g.action==Serve||g.action==Swing){
        const V f=racketAxis(g),right=f.cross({0,1,0}).unit();
        const V h=hand+f*.149*scale,centre=racketCentre(o,g,scale);
        const V radius=f*(.158*scale),wide=right*(.113*scale);
        a.beam(hand-f*.072*scale,h,.012*scale,.011*scale,dark,lod?7:5,true);
        a.beam(h-f*.02*scale,centre-radius*.8315+wide*.5556,.006*scale,.006*scale,{163,177,169},5);
        a.beam(h-f*.02*scale,centre-radius*.8315-wide*.5556,.006*scale,.006*scale,{163,177,169},5);
        V last=centre+radius;
        const int rings=lod>1?16:lod?12:8;
        for(int i=1;i<=rings;++i){
            const double u=i*2.*pi/rings;
            const V q=centre+radius*std::cos(u)+wide*std::sin(u);
            a.beam(last,q, .009*scale,.009*scale,kit.trim,6);last=q;
        }
        if(lod>1){
            for(int i=-4;i<=4;++i){
                const double u=i*.201,n=std::sqrt(1.-u*u)*.996;
                const V p=centre+radius*u,q=centre+wide*u;
                a.beam(p-wide*n,p+wide*n,.0023,.0023,white,4);
                a.beam(q-radius*n,q+radius*n,.0023,.0023,white,4);
            }
        }
    }else if(g.action==Carry&&g.strength>.5){
        const V p=(o.hands[0]+o.hands[1])*.5+V{.0,.038,.009}*scale;
        rugbyBall(a,p,o.hands[1]-o.hands[0],scale,lod,kit.trim);
    }else if(g.action==PointFlag){
        const V pole=V{.11,.175,.84}.unit()*(.477*scale),p=hand+pole;
        a.beam(hand-pole*.20,p,.012*scale,.009*scale,{87,89,72},6,true);
        const V warp{.235*scale,.031*std::sin(t*4.1),.061*scale};
        const V z=pole*.52,centre=p-z*.46+warp*.49;
        a.tri(p,p-z,centre,{221,151,45});
        a.tri(p,p+warp,centre,{212,78,47});
        a.tri(p+warp,p+warp-z,centre,{221,151,45});
        a.tri(p+warp-z,p-z,centre,{208,78,52});
    }else if(g.action==CaberLift&&g.u<caberRelease){
        caber(a,caberHeel(o,scale),caberAxis(g.u),scale,lod,seed);
    }else if(g.action==MorrisStep){
        for(int i=0;i<2;++i){
            const V p=o.hands[i];
            const double side=i?1.:-1.;
            const double ph=4.*pi*g.u+i*pi;
            const V billow{side*.238,.082*std::cos(ph),.104*std::sin(ph)+.033};
            auto cloth=[&](double u,double v){
                double z=(.028*std::sin(u*5.2+ph+v)+.047*std::cos(v*3.1+ph)-.064*u)*u;
                return p+(billow*u+V{side*.026*std::sin(v*3.14+ph),.11*v,.034*v+z}*u)*scale;
            };
            const int strips=lod>1?5:lod?3:2;
            const int folds=lod>1?4:lod?3:1;
            for(int j=0;j<strips;++j){
                const double v=2.*j/strips-1.,w=2.*(j+1)/strips-1.;
                auto clothDye=tone(white,j%2?.944:1.);
                a.tri(p,cloth(1./folds,v),cloth(1./folds,w),clothDye,vertical);
                for(int f=1;f<folds;f++)
                    a.face(cloth(double(f)/folds,v),cloth(double(f+1)/folds,v),
                           cloth(double(f+1)/folds,w),cloth(double(f)/folds,w),clothDye,vertical);
            }
        }
    }else if(g.action==Piping){
        const V bag=o.chest+V{-.171,.061,-.207}*scale;
        const Colour tartan=tone(kit.shorts,.89);
        const V a0=bag+V{-.026,-.149,-.057}*scale,b=bag+V{.078,.149,.033}*scale;
        figurePart(a,a0,b,{1.,0.,0.},tartan,lod>1?11:7,{{0.,.026*scale,.037*scale},
            {.252,.072*scale,.114*scale},{.619,.061*scale,.109*scale},
            {.901,.044*scale,.049*scale},{1.,.024*scale,.027*scale}});
        const V along=(o.hands[0]-hand).unit();
        const V flute=hand-along*(.173*scale),top=o.hands[0]+along*(.064*scale);
        a.beam(flute,top,.015*scale,.011*scale,dark,6,true);
        a.beam(flute,flute+along*.049,.03*scale,.016*scale,dark,8,true);
        a.beam(top,b,.023*scale,.026*scale,dark,7,true);
        const V mouth=o.face+V{-.024,.104,-.060}*scale;
        a.beam(bag+V{.091,.031,.039}*scale,mouth,.012*scale,.010*scale,dark,6);
        for(int i=0;i<3;++i){
            const V base=bag+V{-.006-.014*i,-.026-.041*i,.047}*scale;
            const V pipe=base+V{-.056-.079*i,-.248-.024*i,.561+.164*i}*scale;
            a.beam(base,pipe,.024*scale,.023*scale,dark,lod?7:5,true);
            a.beam(pipe-(pipe-base).unit()*.14,pipe,.031*scale,.034*scale,{153,155,149},lod?8:6,true);
            if(lod>1)
                a.beam(base+(pipe-base)*.58,base+(pipe-base)*.66,.030*scale,.028*scale,{170,154,115},7,true);
        }
    }else if(g.action==Sip){
        a.beam(hand+V{0,.031,-.030}*scale,hand+V{0,.030,.084}*scale,
               .033*scale,.043*scale,{181,171,147},lod?10:6,true);
    }else if(g.action==Scorecard){
        const V p=o.hands[0]+V{.102,.031,.019}*scale;
        const V w{.111*scale,0,0.},v{0,.111*scale,.079*scale};
        const V normal=w.cross(v).unit();
        a.face(p-w-v,p+w-v,p+w+v,p-w+v,{118,100,76},normal);
        const auto q=p+normal*.004;
        a.face(q-w*.931-v*.877,q+w*.931-v*.877,
               q+w*.931+v*.817,q-w*.931+v*.817,white,normal);
        if(lod){
            a.beam(q+v*.877-w*.36,q+v*.877+w*.36,.011,.011,{139,143,143},6,true);
            const V pen=hand+V{.046,-.077,.087}*scale;
            const V to=q+w*.36+v*(.069+.138*std::sin(t*3.7));
            a.beam(to,hand,.004*scale,.006*scale,dark,5);
            a.beam(hand,pen,.006*scale,.005*scale,dark,5);
        }
    }
}

inline void seatCloth(Shape& a,V hip,const Fit& fit,const Kit& kit,int lod){
    const double w=fit.seat,d=fit.depth,s=fit.size;
    const V lo=hip-vertical*(.097*s),hi=hip+vertical*(.041*s);
    if(lod>1)
        figurePart(a,lo,hi,{1.,0.,0.},kit.shorts,10,
            {{0.,w*.45,d*.65},{.217,w*.863,d*.961},{.489,w*1.003,d*1.086},
             {.803,w*.998,d*.962},{.963,w*.945,d*.935},{1.,w*.929,d*.901}});
    else
        figurePart(a,lo,hi,{1.,0.,0.},kit.shorts,lod?7:6,
            {{0.,w*.634,d*.695},{.449,w,d*1.071},{1.,w*.958,d*.975}});
}

// Below about ten screen pixels the same skeleton is skinned with very
// few rings. Keep the colour break at the hair, kit, shorts and footwear.
inline void distantPerson(Shape& a,const Limb& m,const Fit& fit,const Kit& kit,Colour skin,uint32_t seed,Gesture g){
    const double s=fit.size;
    const V spine=(m.chest-m.hip).unit(),across{1.,0.,0.};
    const bool coat=layered(kit.cut)||kit.cut==VillageApron||kit.cut==MatchOfficial;
    const bool flared=skirt(kit.cut);
    LimbSkin torso(a,flared?8:5,across);
    const double flare=kit.cut==HighlandDance?.099+.089*std::abs(std::sin(2.*pi*g.u)):0.;
    V hem=m.hip-vertical*(flared?.373:.086)*s;
    if(flared)hem=hem+V{.042*std::sin(2.*pi*g.u),.055,.008}*s;
    torso.ring(hem,vertical,((flared?.251:.185)+flare)*s,
               ((flared?.196:.122)+flare)*s,kit.shorts);
    torso.ring(m.hip,vertical,fit.seat*1.173,fit.depth*1.21,kit.shorts);
    if(kit.cut==RugbyHoops){
        torso.ring(m.hip+(m.chest-m.hip)*.43,spine,fit.chest,fit.depth,kit.top);
        torso.ring(m.hip+(m.chest-m.hip)*.66,spine,fit.chest,fit.depth,kit.trim);
    }
    torso.ring(m.chest-spine*(.064*s),spine,fit.chest*1.207,fit.depth*1.115,kit.top);
    torso.ring(m.chest+spine*(.024*s),spine,.089*s,.066*s,kit.top);
    torso.ring(m.face-vertical*(.082*s),vertical,.078*s,.082*s,skin);
    torso.ring(m.face+vertical*(.046*s),vertical,.098*s,.105*s,skin);
    Colour hairDye=kit.cap||kit.extras&SoftHat?kit.trim:hair[(seed>>3)%std::size(hair)];
    torso.ring(m.face+vertical*(.102*s),vertical,.086*s,.087*s,hairDye);
    torso.close(m.face+vertical*(.129*s),vertical,hairDye);
    if(kit.extras&ScoutPack)
        a.beam(bodyPoint(m.hip,m.chest,.202,m.twist,0.,-.151*s),
               bodyPoint(m.hip,m.chest,.834,m.twist,0.,-.155*s),.102*s,.115*s,tone(kit.trim,.65),4,true);
    for(int i=0;i<2;i++){
        LimbSkin arm(a,4,across),leg(a,4,across);
        V upper=(m.elbow[i]-m.shoulder[i]).unit(),lower=(m.hands[i]-m.elbow[i]).unit();
        V thigh=(m.knee[i]-m.pelvis[i]).unit(),shin=(m.ankles[i]-m.knee[i]).unit();
        auto w=fit.sleeve;
        arm.ring(m.shoulder[i]-upper*(.73*w),upper,w*1.021,w*1.095,kit.top);
        arm.ring(m.elbow[i],(upper+lower).unit(),w*.832,w*.916,kit.cut==RaceVest?skin:kit.top);
        arm.ring(m.hands[i]+lower*(.043*s),lower,.036*s,.036*s,coat?kit.top:skin);
        leg.ring(m.pelvis[i],thigh,.111*s,.115*s,kit.shorts);
        if(!kit.longLeg&&!flared)leg.ring(m.pelvis[i]+(m.knee[i]-m.pelvis[i])*(kit.cut==RaceVest?.493:.637),
                              thigh,.091*s,.089*s,kit.shorts);
        leg.ring(m.knee[i],(thigh+shin).unit(),.079*s,.079*s,kit.longLeg?kit.shorts:skin);
        if(kit.pads){
            const V outward=shin.cross({-1,0,0}).unit()*(.067*s);
            a.beam(m.knee[i]+outward,m.ankles[i]+outward-shin*(.049*s),.082*s,.062*s,white,4);
        }
        leg.ring(m.ankles[i],shin,.048*s,.045*s,kit.longLeg?kit.shorts:
                 kit.cut==RaceVest||kit.cut==TennisKit?skin:kit.sock);
        V down=vertical*(.024*s),dir{0.,std::cos(m.toe[i]),-std::sin(m.toe[i])};
        a.beam(m.ankles[i]-down-dir*(.059*s),m.ankles[i]-down+dir*(.166*s),.052*s,.044*s,
               kit.pads||kit.cut==TennisKit?white:dark,4);
    }
}

template<class Ground>
inline void personFigure(Shape& a,const Kit& kit,Gesture g,double t,uint32_t seed,int lod,Ground floorAdjust){
    const Fit fit=fitFor(kit,seed);
    const double scale=fit.size;
    auto motion=pose(g,t,seed,scale);
    for(auto& p:motion.ankles)p.z+=floorAdjust(a.at(p));
    articulate(motion,g,fit);
    const Colour skin=complexion[seed%std::size(complexion)];
    if(lod<0){
        distantPerson(a,motion,fit,kit,skin,seed,g);
        playerProp(a,motion,kit,g,t,seed,scale,0);
        return;
    }
    const V hip=motion.hip,chest=motion.chest,face=motion.face;
    torso(a,motion,fit,kit,lod,seed);
    const int sides=lod>1?8:lod?6:4;
    if(lod>1)
        figurePart(a,chest,face-vertical*(.057*scale),{1.,0.,0.},skin,11,
            {{0.,.074*scale,.056*scale},{.288,.06*scale,.056*scale},
             {.647,.051*scale,.053*scale},{.94,.055*scale,.048*scale},{1.,.035*scale,.041*scale}});
    else a.beam(chest+vertical*.013,face-vertical*(.071*scale),.053*scale,.048*scale,skin,sides);
    if(g.action!=Piping){
        double tilt=g.action==Scorecard?-.421:g.action==Serve?.201*sweep(g):g.action==Kick?-.152:
            g.action==Bat?-.138:g.action==Backhold?-.273:-motion.bend*.147;
        double look=g.action==Backhold?-.38:g.action==Scorecard?.06:
                    g.action==Tug?.153:(unit(seed+549u)-.5)*.227;
        Frame gaze{{},look,tilt};
        Shape portrait{a.m,a.basis,a.sun};
        portrait.basis.o=a.at(face);
        portrait.basis.f=a.basis.rotate(gaze.f);
        portrait.basis.r=a.basis.rotate(gaze.r);
        portrait.basis.u=a.basis.rotate(gaze.u);
        head(portrait,{},scale,seed,kit,lod);
    }else head(a,face,scale,seed,kit,lod);
    shirtGear(a,motion,fit,kit,lod);
    if(skirt(kit.cut))kilt(a,hip,scale,kit,g,t,seed,lod);
    else seatCloth(a,hip,fit,kit,lod);
    for(int i=0;i<2;++i){
        const double side=i?1.:-1.;
        legWithFabric(a,motion.pelvis[i],motion.knee[i],motion.ankles[i],i,scale,kit.build,kit,skin,lod,motion.toe[i]);
        armWithFabric(a,motion.shoulder[i],motion.elbow[i],motion.hands[i],fit,kit,skin,lod,g.action,side);
    }
    playerProp(a,motion,kit,g,t,seed,scale,lod);
}

inline void person(Scene& s,V p,double facing,const Kit& kit,Gesture g,double t,uint32_t seed,
                   double apparent,bool surveyedYard=false,int maxDetail=2){
    if(!openGround(s,p,surveyedYard))return;
    const V root=onGround(s,p,0.);
    const double visualHeight=g.action==CaberLift?3.21:.92;
    if(!sphere(s,root+vertical*visualHeight,visualHeight+.61))return;
    const int lod=std::min(maxDetail,apparent<25.?2:apparent<66.?1:apparent<147.?0:-1);
    V eye=vector(s.cam.eye);
    const size_t first=s.moving.size();
    Shape a{s.moving,Frame{root-eye,facing},light(s)};
    personFigure(a,kit,g,t,seed,lod,[&](V q){return std::clamp(floor(s,q.x+eye.x,q.y+eye.y)-root.z,-.19,.19);});
    for(size_t i=first;i<s.moving.size();++i)s.moving[i].kind=elements::localActorTag(s.moving[i].kind);
}
} // namespace activity::places
