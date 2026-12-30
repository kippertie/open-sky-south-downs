#pragma once
#include "ClubSites.hpp"
#include "TrafficAircraft.hpp"
#include "FieldMap.hpp"
#include "ClubDetail.hpp"

namespace airdrome {
using namespace airside;
struct Shed {
    double x,y,l,b,angle,h;
    int kind,id;
};
struct Build {
    Scene& s;
    strike::Survey& site;
    Detail& record;
    double ground(double x,double y){return site.height(x,y,s.land);}
    V groundAt(double x,double y,double z=0){return {x,y,ground(x,y)+z};}
    void finish(size_t start,float limit,bool caster=true){
        if(start>=s.world.size())return;
        auto p=s.world[start].p;
        auto lo=p,hi=p;
        for(size_t k=start+1;k<s.world.size();k++){
            auto v=s.world[k].p;
            lo={std::min(lo.x,v.x),std::min(lo.y,v.y),std::min(lo.z,v.z)};
            hi={std::max(hi.x,v.x),std::max(hi.y,v.y),std::max(hi.z,v.z)};
        }
        auto centre=(xyz(lo)+xyz(hi))*.5;
        s.patches.push_back({point(centre),float((xyz(hi)-centre).length()+.02),limit,
             {int(start),int(s.world.size()-start)}});
        s.patches.back().clubCaster=caster;
    }
    void solid(Frame b,double lx,double ly,double lo,double hi,double rise=0.,Contact type=Contact::Obstacle){
        auto* grid=site.fixtures(b.o.x,b.o.y);
        if(!grid)grid=site.outfield(b.o.x,b.o.y);
        if(grid){
            auto u=b.r.unit();double scale=b.r.length();
            grid->add({float(b.o.x),float(b.o.y),float(u.x),float(u.y),float(.5*lx*scale),float(.5*ly*scale),
                       float(b.o.z+lo*scale),float(b.o.z+hi*scale),float(rise*scale),type});
        }
    }
    // Match the high and low envelope of each footprint. This preserves
    // a horizontal ridge across sloping ground without floating corners.
    void building(Shed q){
        if(lashamMaintenance(q))return;
        if(q.id==15){lashamClubhouse(q);return;}
        lashamSurvey(q);
        bool lashamHangar=(q.id>=9&&q.id<=14)||(q.id>=40&&q.id<=42)||q.id==44||q.id==47;
        double l=.5*q.l,d=.5*q.b,h=q.h;
        Frame b{groundAt(q.x,q.y),-q.angle*pi/180.};
        double zmax=0,zmin=0;
        for(double x:{-l,0.,l})for(double y:{-d,0.,d}){
            V p=b.at(x,y,0);double dz=ground(p.x,p.y)-p.z;
            zmax=std::max(zmax,dz);zmin=std::min(zmin,dz);
        }
        bool club=q.kind==2,round=q.kind==3,maint=q.kind==4,store=q.kind==5;
        bool hangar=q.kind==1||maint||round||store;
        double rise=club?.13:round?std::min(.41*h,.095*q.b):std::min((maint?.24:.26)*h,.145*q.b);
        if(q.id==12)rise=2.34;
        if(q.id==13)rise=.93;
        if(q.id==14)rise=1.14;
        if(q.id==47)rise=.62;
        if(q.id>=40&&q.id<=42)rise=.39+.1*(q.id-40);
        double eave=std::max(h-rise,zmax+2.48),foot=zmin-.51;
        auto m=s.world.size();Shape a{s.world,b};
        solid(b,q.l,q.b,foot,eave,rise,Contact::Building);
        record.buildings++;
        Paint steelWall=maint?Paint{173,178,177}:store?Paint{130,144,122}:round?Paint{143,151,146}:Paint{117,135,128};
        Paint siding=club?Paint{132,86,63}:hangar?steelWall:Paint{135,114,92};
        Paint door=maint?Paint{69,108,144}:q.id==52?Paint{101,127,102}:Paint{115,131,136};
        Paint sheet=club?Paint{109,111,104}:maint?Paint{164,172,173}:store?Paint{131,140,138}:Paint{134,143,143};
        if(q.id==12){sheet={126,133,133};siding={121,131,124};door={109,118,115};}
        if(q.id==13){sheet={141,147,144};siding={142,153,143};door={163,169,162};}
        if(q.id==14){sheet={127,141,134};siding={118,135,123};door={137,147,141};}
        if(q.id==47){sheet={117,134,124};siding={116,139,125};door={122,140,130};}
        if(q.id>=40&&q.id<=42){sheet={117,132,124};siding={114,134,120};door={123,138,125};}
        if(q.id>=9&&q.id<=11){sheet={124,139,127};siding={95,121,97};door={110,134,106};}
        // Apply existing physical-scale corrugation and blockwork to the
        // larger faces. The roof silhouettes stay real at every level.
        auto panel=[&](V p,V r,V t,V u,Paint col,V normal,int tile,double w=5.8,double k=6.2,float ao=.76f){
            size_t start=s.world.size();a.face(p,r,t,u,col,normal,ao);
            if(lashamHangar&&tile==ridge::Zinc)return;
            V origin=b.at(p),axis=b.rotate((r-p).unit()),up=b.rotate((u-p).unit());
            for(size_t i=start;i<s.world.size();i++){
                auto& v=s.world[i];auto rel=xyz(v.p)-origin;
                v.n={float(.09+rel.dot(axis)/w),float(.04-rel.dot(up)/k),float(tile)};
                v.kind=1.5f;
            }
        };
        int type=club?ridge::Brick:hangar?ridge::Zinc:ridge::Shiplap;
        for(double side:{-1.,1.}){
            panel({l*side,-d,foot},{l*side,d,foot},{l*side,d,eave},{l*side,-d,eave},
                 siding,{side,0,0},type);
            if(side>0||!hangar)panel({-l,side*d,foot},{l,side*d,foot},{l,side*d,eave},
                 {-l,side*d,eave},siding,{0,side,0},type);
        }
        int pieces=round?10:2;
        auto roof=[&](double t){return eave+rise*(round?1.-t*t:1.-std::abs(t));};
        double ends=club?.47:.18;
        for(int i=0;i<pieces;i++){
            double u=2.*i/pieces-1.,v=2.*(i+1)/pieces-1.;
            double y0=d*u,y1=d*v,h0=roof(u),h1=roof(v);
            panel({-l-ends,y0,h0},{l+ends,y0,h0},{l+ends,y1,h1},{-l-ends,y1,h1},
                  tone(sheet,.94+.05*ridge::grain(q.id*741+i)),{0,0,1},ridge::Zinc,6.33,8.,.98);
            if(lashamHangar){
                for(double x=-l+.48;x<l-.25;x+=1.39){
                    auto colour=tone(sheet,.735+.104*ridge::grain(int(x*10)+q.id*61));
                    a.face({x-.018,y0,h0+.008},{x+.018,y0,h0+.008},
                           {x+.018,y1,h1+.008},{x-.018,y1,h1+.008},colour,{0,0,1});
                }
            }
            for(double side:{-l,l}){
                double x=side;
                if(h0>eave)a.tri({x,y0,eave},{x,y1,eave},{x,y0,h0},siding,{side,0,0});
                if(h1>eave)a.tri({x,y0,h0},{x,y1,eave},{x,y1,h1},siding,{side,0,0});
            }
        }
        bool open=q.id==12||q.id==11||q.id==52||q.id==56||q.id==49||q.id==29||q.id==61||q.id==68;
        double share=open?(maint?.29:q.id==52?.22:q.id==12?.34:.54):0.;
        int bays=std::clamp(int(q.l/(store?3.7:maint?8.:5.9)+.55),2,40);
        double width=q.l/bays;
        if(hangar){
            a.box({-l-.23,-d-.54,eave-.19},{l+.23,-d+.02,eave+.06},tone(door,.69));
            double toe=std::max(zmax+.015,.02);
            if(open){
                // Real recess and truss, with a shaded floor, back and sides.
                a.face({-l,-d,foot},{l,-d,foot},{l,-d,toe},{-l,-d,toe},steel);
                a.face({-l,-d,toe},{l,-d,toe},{l,d-.1,toe},{-l,d-.1,toe},{58,58,54});
                a.face({-l,d-.08,foot},{l,d-.08,foot},{l,d-.08,eave},{-l,d-.08,eave},{29,33,35},{0,-1,0});
                a.face({-l,-d+.32,eave-.06},{l,-d+.32,eave-.06},{l,d,eave-.06},{-l,d,eave-.06},{45,47,48},{0,0,-1});
                for(double end:{-l+.06,l-.06})
                    a.face({end,-d,toe},{end,d,toe},{end,d,eave},{end,-d,eave},{46,48,49});
                for(double t=.12;t<.90;t+=.29){
                    double Y=d*(2*t-1);
                    a.box({-l,Y-.11,eave-.18},{l,Y+.11,eave+.12},{55,62,61},false);
                }
            }
            int count=std::max(1,int(std::round(bays*share)));
            int begin=q.id==52?bays-2-count:(bays-count+1)/2;
            for(int i=0;i<bays;i++){
                double x=-l+i*width;
                if(open&&i>=begin&&i<begin+count)continue;
                double y=-d-.06-.042*(i%2);
                panel({x,y,foot},{x+width,y,foot},{x+width,y,eave},{x,y,eave},tone(door,.91+.10*ridge::grain(i*76+q.id)),
                      {0,-1,0},ridge::Zinc,4.5,6.1,.73);
                a.face({x-.054,y-.021,foot},{x+.054,y-.021,foot},{x+.054,y-.021,eave},{x-.054,y-.021,eave},tone(door,.62));
            }
        }
        if(club){
            a.box({-l-.6,-d-2.4,eave-.18},{l+.6,-d+.4,eave+.09},cream);
            size_t terrace=s.world.size();
            a.box({-l-.28,-d-3.7,foot},{l+.28,-d+.1,.11+zmax},{163,159,145},false);
            // The first face is the top. Keep the lip and exposed riser
            // solid on a sloping site. Measure joints in the shed frame.
            for(size_t i=terrace;i<terrace+6;i++){
                auto& v=s.world[i];V r=xyz(v.p)-b.o;
                v.n={float(r.dot(b.r)+l+.28),float(-r.dot(b.f)-d),43.f};
                v.kind=1.75f;
            }
            int n=std::max(4,int(q.l/1.54));
            for(int j=0;j<n;j++){
                auto x=-l+.32+(q.l-.64)*j/n,y=x+(q.l-.64)/n-.11;
                a.face({x,-d-.03,.28},{y,-d-.03,.28},{y,-d-.03,eave-.42},{x,-d-.03,eave-.42},
                    tone(glass,.72+.49*ridge::grain(j*123)),{0,-1,0},.48);
                if(j%3==0)a.beam({x,-d-1.9,zmin},{x,-d-1.9,eave-.14},.063,.063,cream,5);
            }
        }
        finish(m,hangar?6280.f:3320.f);
        // Near fittings fade as a group without removing the door openings.
        m=s.world.size();
        for(double side:{-1.,1.}){
            a.beam({-l,side*d,eave},{l,side*d,eave},.1,.1,light,5);
            for(double x:{-l,l})a.beam({x,side*d,foot},{x,side*d,eave},.081,.081,steel,5);
        }
        if(hangar){
            if(!store&&h>4.4&&(!lashamHangar||q.id==13||q.id==14||q.id==44))for(double sgn:{-1.,1.}){
                for(double x=-l+.42;x<l-.4;x+=2.54){
                    double y=d*sgn+sgn*.17,z=eave-1.08;
                    a.face({x,y,z},{std::min(l,x+2.35),y,z},{std::min(l,x+2.35),y,z+.51},{x,y,z+.51},
                         tone(glass,sgn<0?.72:1.04),{0,sgn,0});
                }
            }
            if(!round&&q.b>16&&(!lashamHangar||q.id==14||q.id==9||q.id==11))for(double x=-l+4.5;x<l-1.;x+=7.44)
             for(double k:{-1.,1.}){
                double y0=.21*d*k,y1=.77*d*k,z0=roof(.21)+.037,z1=roof(.77)+.037;
                a.face({x,y0,z0},{x+.97,y0,z0},{x+.97,y1,z1},{x,y1,z1},{171,179,178},{0,0,1});
             }
            if(open){
                for(double x=-l+.1;x<l-1;x+=2.6){
                    a.beam({x,-d+.28,eave-.14},{x+1.29,-d+.29,eave-.71},.042,.042,steel,3);
                    a.beam({x+1.29,-d+.29,eave-.71},{x+2.6,-d+.28,eave-.14},.04,.04,steel,3);
                }
                a.beam({-l,-d+.29,eave-.74},{l,-d+.29,eave-.74},.052,.052,steel,4);
            }
            double t=eave*.61;
            a.face({l+.04,-d+.31,zmin},{l+.04,-d+1.36,zmin},{l+.04,-d+1.36,t},{l+.04,-d+.31,t},tone(door,.73),{1,0,0});
            ridge::opening(s.world,ridge::Door);
        }else if(!club){
            for(double side:{-1.,1.})for(double x=-l+1.21;x<l-.86;x+=3.12){
                a.face({x-.68,side*(d+.031),eave-1.93},{x+.68,side*(d+.031),eave-1.93},
                     {x+.68,side*(d+.031),eave-.52},{x-.68,side*(d+.031),eave-.52},light,{0,side,0});
                ridge::opening(s.world,ridge::Casement);
            }
        }
        finish(m,935.f,false);
        surroundings(q,b,eave,zmax,club,hangar);
    }
    #include "ClubEdges.hpp"
    #include "LashamBuildings.hpp"
    #include "LashamGround.hpp"
    #include "LashamAircraft.hpp"
    #include "Apron.hpp"
    #include "RegionalClubs.hpp"
};
}
