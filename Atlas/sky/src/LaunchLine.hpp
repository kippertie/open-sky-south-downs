#pragma once
#include "LaunchPlan.hpp"

// The mobile station and its queues are built on the surveyed ground,
// once per runway direction and surface choice. Never depend on a tile
// being visible to an observer for an obstruction to have a footprint.
namespace airdrome::line {
constexpr Paint signal{174,43,42},chalk{219,222,214},green{49,102,54},rim{225,181,30},
                amber{252,151,32},tint{67,91,102},black{35,39,38},dull{126,132,130};
struct Setup {
    Build& b;
    Plan p;
    Detail::Line& out;
    strike::Grid& grid;
    Frame place(double x,double y,double h=0.,double z=0.,double ahead=1.4,double side=.77){
        auto pos=p.at(x,y);
        return b.stand(pos.x,pos.y,p.bearing()+h,z,ahead,side);
    }
    Shape shape(Frame t,Mesh& m){
        Shape a{m,t};a.enamel=true;return a;
    }
    void hit(Frame t,V mid,double width,double length,double height){
        V pt=t.at(mid);
        auto q=t.r;
        grid.add({float(pt.x),float(pt.y),float(q.x),float(q.y),float(.5*width),float(.5*length),
                  float(pt.z-.5*height),float(pt.z+.5*height),0,Contact::Obstacle});
    }

    // Short-range loss of skylight under a body and around each contact
    // patch. Built once on the actual runway surface. The moving sun
    // shadow still comes entirely from the meshes in the depth atlas.
    void contactPatch(Frame t,double x,double y,double w,double l,float density){
        auto corner=[&](double u,double v){
            V p=t.at(x+u*w,y+v*l,0.);
            p.z=b.ground(p.x,p.y)+.017;
            return Vertex{point(p),{0,0,1},{float(u),float(v),density},5.8125f};
        };
        int rows=l>1.?6:1,cols=w>1.?3:1;
        for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){
            double x0=2.*j/cols-1.,x1=2.*(j+1)/cols-1.;
            double y0=2.*i/rows-1.,y1=2.*(i+1)/rows-1.;
            auto a=corner(x0,y0),b0=corner(x1,y0),c=corner(x1,y1),d=corner(x0,y1);
            out.underbody.insert(out.underbody.end(),{a,b0,c,a,c,d});
        }
    }
    void footprint(const pickup::Truck& rig,double w,double l){
        contactPatch(rig.pose,0.,0.,w,l,.247f);
        for(double s:{-1.,1.})for(double y:{rig.feet.forward,rig.feet.rear})
            contactPatch(rig.pose,s*rig.feet.track,y,.237,.344,.53f);
    }

    #include "LaunchStation.hpp"

    void buggy(double x,double y,double bearing){
        auto t=place(x,y,bearing,0.,.955,.62);
        auto& cart=out.carts.at(out.cartCount++);
        cart.pose=t;
        cart.feet.set(t,b,.955,-.955,.62);
        b.record.retriever.place(pickup::Glass,t,out.windows);
        // Stow the retrieve line in some boxes, leaving others empty as
        // in the launch-line photos. No ropes trail into the aircraft lane.
        if(out.cartCount%2==0){
            auto a=shape(t,out.near);
            auto turn=[](int j){
                double q=j*(2.*pi/17.);
                return V{.21+.232*cos(q),-.905+.283*sin(q),.777+.00093*j};
            };
            for(int i=0;i<55;++i)
                a.beam(turn(i),turn(i+1),.009,.009,{202,173,104},5);
            a.beam(turn(55),{.044,-.585,.778},.009,.009,cream,5);
            a.beam({.044,-.585,.778},{-.06,-.619,.778},.016,.013,steel,6,true);
            a.box({-.527,-1.191,.769},{-.231,-.724,.901},graphite);
            a.box({-.535,-1.20,.901},{-.224,-.716,.947},{74,78,76});
            a.box({-.4,-1.018,.948},{-.362,-.873,.98},black);
            for(double y:{-.797,-1.09})
                a.box({-.538,y,.883},{-.516,y+.046,.939},alloy);
        }
        hit(t,{0.,-.017,.986},1.518,2.899,1.80);
    }
    // Two club support vehicles share the single-cab geometry. The one
    // opposite the winch queue has a shuttered equipment pod. Hold their
    // centre and yaw in the same positions as the original layout.
    void truck(double x,double y,double yaw,bool fire){
        auto& v=out.support[fire?1:0];
        auto t=place(x,y,yaw,0.,1.543,.755);
        t.o=t.at(0.,-(pickup::rearAxle+pickup::frontAxle)*.5,0.);
        v.pose=t;v.service=true;
        v.feet.set(t,b,pickup::frontAxle,pickup::rearAxle,pickup::halfTrack);
        b.record.singleCab.place(pickup::Glass,t,out.windows);
        auto a=shape(t,out.far),d=shape(t,out.medium),fine=shape(t,out.near);
        for(double s:{-1.,1.}){
            a.box({s*.406-.046,.282,1.757},{s*.406+.046,.418,1.826},black);
            d.beam({s*.455,.358,1.843},{s*.49,.358,1.843},.078,.07,ink,10,true);
            for(int i=0;i<5;i++){
                double u=(i+.33)*.091;
                d.box({u*s,.276,1.843},{(u+.067)*s,.428,1.908},i==0?cream:amber);
                fine.beam({s*(u+.013),.269,1.843},{s*(u+.013),.269,1.91},.004,.004,light,5);
            }
        }
        a.box({-.487,.265,1.818},{.487,.431,1.853},black);
        a.box({-.477,.285,1.853},{.477,.424,1.911},{206,107,23});
        a.finish=d.finish=fine.finish=wear::Finish::parked(wear::Pickup,t.o);
        if(fire){
            a.box({-.783,-2.361,1.187},{.783,-.191,1.737},signal);
            a.box({-.799,-2.374,1.723},{.799,-.172,1.763},light);
            for(double sign:{-1.,1.}){
                for(double y0:{-2.271,-1.243}){
                    double x0=sign*.784;
                    d.box({x0,y0,1.247},{x0+.019*sign,y0+.948,1.686},dull);
                    for(int k=0;k<10;k++){
                        double z=1.268+.043*k;
                        d.beam({x0+.024*sign,y0,z},{x0+.024*sign,y0+.948,z},.008,.008,light,4);
                    }
                    d.beam({x0+.045*sign,y0+.372,1.297},{x0+.045*sign,y0+.581,1.297},.015,.015,ink,6);
                }
                for(int i=0;i<4;i++){
                    double u=i*.166;
                    a.face({sign*u,-2.374,1.265},{sign*(u+.092),-2.374,1.265},
                           {sign*(u+.252),-2.374,1.69},{sign*(u+.16),-2.374,1.69},rim,{0,-1,0});
                }
            }
            a.box({-.735,-2.355,1.077},{.735,-.198,1.218},black);
            hit(t,{0.,-1.269,1.458},1.62,2.209,.616);
        }else{
            a.box({-.741,-2.416,1.135},{.741,-.135,1.221},graphite);
            d.box({-.757,-2.419,1.194},{.757,-.134,1.231},rubber);
            for(int j=1;j<6;j++){
                double at=-.125-.379*j;
                d.beam({-.724,at,1.23},{0.,at,1.253},.013,.017,black,6);
                d.beam({0.,at,1.253},{.724,at,1.23},.017,.013,black,6);
            }
        }
        hit(t,{0.,0.,.773},1.77,5.255,1.05);
        hit(t,{0.,.594,1.59},1.567,1.421,.661);
    }

    void person(double x,double y,double h,int id){
        using namespace launchview;
        auto kit=clubKit(id);
        // Keep people vertical on the surveyed slope. Set the height of
        // each shoe independently so the same pose fits all four layouts.
        Frame t{place(x,y,h,0.,.17,.16).o,p.bearing()+h};
        double scale=id==11?1.:kit.fitted()?.941+.029*sin(1.4*id):.994+.052*sin(1.74*id);
        hit(t,{0.,0.,.877*scale},.49,.441,1.753*scale);
        if(id==11)lectern(t);
        t.u=t.u*scale;
        t.r=t.r*(id==11?1.:.98+.058*cos(1.47*id));
        t.f=t.f*(id==11?1.:.988+.061*cos(.91*id));
        auto& member=out.crew.emplace_back();
        member.centre=t.at(0,0,.93);
        member.phase=id*1.536+x*.241;
        member.apron=t;member.id=id;
        Pose pose=waiting(id);
        double shoe[2];
        for(int j=0;j<2;j++){
            auto foot=t.at(pose.leg[j].end);
            shoe[j]=(b.ground(foot.x,foot.y)-t.o.z)/scale;
            contactPatch(t,pose.leg[j].end.x,pose.leg[j].end.y+.057,.105,.222,.44f);
        }
        member.pose=pose=waiting(id,shoe[0],shoe[1]);
        member.neck=t.at(pose.neck);
        distant({shape(t,member.distant),kit.style,false},pose,kit);
        member.close.reserve(34500);
        auto face=uniform({shape(t,member.close),kit.style,true},pose,kit,false);
        member.faceStart=face.begin;member.faceEnd=face.end;
        member.close.shrink_to_fit();member.distant.shrink_to_fit();
    }

    void ship(double x,double y,double angle,int id,bool trainer=false,bool raisedLeft=false){
        const double side=raisedLeft?1.:-1.;
        auto t=standby::fit(place(x,y,angle,.608,2.1,8.3),trainer,side,
                            [&](double x,double y){return b.ground(x,y);});
        auto& parked=out.grid.emplace_back();
        parked.centre=t.o;
        auto a=shape(t,parked.distant),d=shape(t,out.medium);
        bool white=trainer&&id!=4;
        auto accent=trainer?signal:fleet[id%6];
        sailplane(a,1,accent,true,trainer,trainer,white);
        auto front=shape(t,parked.body);
        front.glazing=&parked.acrylic;
        front.parkedCanopy=true;
        sailplane(front,2,accent,true,trainer,trainer,white);
        standby::detail(front,trainer,accent,id);
        parked.distant.shrink_to_fit();
        parked.body.shrink_to_fit();
        parked.acrylic.shrink_to_fit();
        contactPatch(t,0.,.125,.31,.43,.54f);
        contactPatch(t,0.,-4.462,.163,.221,.49f);
        auto wing=standby::wingContact(trainer,side);
        contactPatch(t,wing.x,wing.y,.332,.222,.44f);
        contactPatch(t,0.,.6,.498,trainer?2.65:2.13,.154f);
        contactPatch(t,side*6.8,.031,1.506,.536,.111f);
        if(white){
            // Red competition numbers on the upper white fin.
            for(double s:{-1.,1.}){
                auto stroke=[&](int i,double u,double z,double v,double w){
                    double y=-4.27-s*.167*(i-1);
                    d.beam({.055*s,y-s*u,.661+z},{.055*s,y-s*v,.661+w},.017,.017,signal,4);
                };
                for(int i=0;i<3;i++){
                    stroke(i,-.061,.218,.061,.218);
                    if(i<2){
                        stroke(i,.061,.218,-.038,0);
                    }else{
                        stroke(i,-.061,0,.061,0);stroke(i,-.061,0,-.061,.218);
                        stroke(i,.061,0,.061,.109);stroke(i,-.061,.109,.061,.109);
                        if(id%2)stroke(i,.061,.109,.061,.218);
                    }
                }
            }
        }
        double semispan=trainer?8.5:8.98;
        hit(t,{0.,trainer?-.51:-.896,.025},.721,trainer?7.93:6.73,1.);
        hit(t,{0.,-4.18,.594},.112,1.15,1.24);
        hit(t,{0.,-4.31,1.16},2.91,.573,.127);
        for(double s:{-1.,1.})for(int j=0;j<4;j++){
            double u=(j+.5)*.25;
            double chord=trainer?1.47-.79*u:1.095-.737*u;
            hit(t,{s*semispan*u,-.064,(trainer?.129:.07)+u*(trainer?.22:.322)},
                .251*semispan,chord,.19+.25*semispan*std::abs(t.r.z));
        }
    }

    void assemble(){
        out.centre=place(0.,-39.).o;
        station();
        double lane=p.caravan()+(p.hard()?4.3:5.21);
        truck(lane,-6.48,-.17,false);
        buggy(lane-.32,-14.61,.156);
        buggy(lane+.48,-22.96,-.108);
        buggy(p.caravan()-3.27,-25.19,.295);
        if(p.hard())buggy(p.caravan()+.096,-28.56,.243);
        // Leave more than two spans for crossing. Nothing painted in
        // this gap: the hatching on the club diagram is instructional.
        truck(p.hard()?.7:-5.78,-75.84,.036,true);
        auto q=p.towLane(),r=p.winchLane();
        ship(q-.16,-15.12,.024,2,true);
        ship(q+.045,-31.65,-.023,5);
        if(!p.hard())ship(q+.31,-48.9,.019,10);
        ship(r,15.13,-.011,1,true,true);
        ship(r-.34,.12,.027,4,true,true);
        ship(r+.16,-15.9,.015,3,false,true);
        ship(r+.29,-32.27,-.032,6,true,true);
        if(!p.hard())ship(r-.23,-50.38,.028,13,false,true);
        buggy(r-.02,-75.5,.042);
        ship(10.44,-95.87,-.312,7);
        ship(-9.63,-111.83,-.36,9);
        ship(11.26,-130.,-.303,8);
        person(q-2.75,-13.25,.816,10);person(q-1.78,-13.34,-1.51,4);
        person(q+1.44,-28.92,-1.24,12);
        person(r+2.5,16.7,.123,9);person(r+1.36,17.14,1.89,5);
        person(r-4.51,2.33,.711,8);person(r+1.61,-13.41,-.81,7);
        // Stand well ahead of the watch end, square to the active strip.
        // A clear lane lets the log keeper watch the tow and the signals.
        person(p.caravan()+.82,-2.16,0.,11);
        person(p.caravan()+2.36,-9.65,1.82,13);
        person(p.caravan()-2.46,-9.36,-.79,16);
        person(p.caravan()+2.46,-13.63,1.77,2);
        person(lane+.88,-10.42,-.743,15);
        person(11.41,-92.37,-1.32,6);
        footprint(out.trailer,1.625,4.25);
        footprint(out.truck,1.213,3.229);
        for(auto& v:out.support)footprint(v,1.213,3.229);
        for(size_t i=0;i<out.cartCount;i++)footprint(out.carts[i],.966,1.799);
        for(double side:{-1.,1.})contactPatch(out.trailer.pose,side*1.71,0.,.486,.576,.171f);
        for(auto m:{&out.far,&out.medium,&out.near,&out.windows,&out.underbody})m->shrink_to_fit();
    }
};
inline void assemble(Build& b){
    for(int i=0;i<4;i++){
        Plan p{i};auto pt=p.at(0.,-39.);
        auto& grid=b.site.launch[i];
        grid=std::make_unique<strike::Grid>(int(pt.x)-196,int(pt.y)-196,392,392);
        Setup{b,p,b.record.launch[i],*grid}.assemble();
    }
}
inline void draw(Scene& s){
    if(!s.clubs)return;
    double zoom=std::clamp(double(s.cam.tanH)/.84,.24,1.08);
    // The people just outside the frame can still cast a visible
    // shadow across it. This guard is conservative for a two-metre caster.
    const double guard=s.fineShadows?2.1+std::clamp(1.9/std::max(.105,double(s.cam.sun.z)),0.,14.):2.1;
    auto outside=[&](V offset,double depth){
        double span=std::max(0.,depth)*s.cam.tanH;
        return depth< -guard||std::abs(offset.dot(xyz(s.cam.right)))>span+guard||
               std::abs(offset.dot(xyz(s.cam.up)))>span/std::max(.5,s.rig.aspect)+guard;
    };
    auto packed=s.parked&&s.stationParts.enabled?&s.stationParts:nullptr;
    for(auto& visitor:s.clubs->apronCrew){
        V eye=visitor.frame.o-xyz(s.cam.eye);
        double distance=eye.dot(eye);
        if(distance>390.*390.)continue;
        double z=eye.dot(xyz(s.cam.front));
        if(outside(eye,z))continue;
        distance*=zoom*zoom;
        if(distance>40.*40.){
            s.moving.insert(s.moving.end(),visitor.distant.begin(),visitor.distant.end());
            continue;
        }
        auto kit=launchview::clubKit(visitor.id);
        auto pose=visitor.pose;
        pose.turn+=.14*std::sin(.479*s.airTime+visitor.frame.o.x);
        Shape actor{s.moving,visitor.frame};actor.enamel=true;
        if(s.portraitCrew&&distance<18.*18.){
            launchview::atRest(pose,visitor.id,.81*s.airTime+visitor.frame.o.x);
            s.clubs->people.portrait({actor,kit.style,true},pose,kit,-1,0.,packed);
        }else launchview::uniform({actor,kit.style,false},pose,kit,false);
    }
    const auto& here=s.clubs->launch[plan(s.atmosphere).slot];
    auto delta=here.centre-xyz(s.cam.eye);double d=delta.dot(delta);
    if(d>4280.*4280.||delta.dot(xyz(s.cam.front))< -151.)return;
    auto push=[&](const Mesh& m){s.moving.insert(s.moving.end(),m.begin(),m.end());};
    push(here.far);
    auto viewer=xyz(s.cam.eye);
    for(const auto& plane:here.grid){
        V relative=plane.centre-viewer;
        double depth=relative.dot(xyz(s.cam.front));
        double apparent=relative.dot(relative)*zoom*zoom;
        if(!s.parked||!s.portraitCrew||apparent>83.*83.||depth< -10.){
            push(plane.distant);continue;
        }
        push(plane.body);
        for(size_t j=0;j+2<plane.acrylic.size();j+=3){
            auto p=plane.acrylic.data()+j;
            if((xyz(p->p)-viewer).dot(xyz(p->n)+xyz(p[1].n)+xyz(p[2].n))>=0.)continue;
            for(int k=0;k<3;k++)
                s.nearbyGlass.push_back({point(xyz(p[k].p)-viewer),p[k].n,p[k].c,p[k].kind});
        }
    }
    auto show=[&](const pickup::Truck& item,const pickup::Model& asset,double scale){
        auto band=item.band(s.cam,scale);
        const auto id=unsigned(asset.use)-unsigned(wear::Pickup);
        bool indexed=packed&&id<packed->truck.size()&&
            packed->add(s.moving.size(),asset.part[band].samples.size(),packed->truck[id][band]);
        push(item.mesh(asset,band,indexed));
    };
    show(here.truck,s.clubs->singleCab,1.);
    show(here.trailer,s.clubs->office,1.46);
    for(const auto& vehicle:here.support)show(vehicle,s.clubs->singleCab,.724);
    for(size_t i=0;i<here.cartCount;i++)show(here.carts[i],s.clubs->retriever,.654);
    if(d<210.*210.&&s.parked){
        // Transform only the handful of transparent panes. Metal blends
        // them after drawing the operator, seats and cabin furnishings.
        // Keep outward faces towards the camera to avoid double highlights.
        auto eye=xyz(s.cam.eye);
        if(d<158.*158.)for(const auto& v:here.underbody)
            s.nearbyGlass.push_back({point(xyz(v.p)-eye),v.n,v.c,v.kind});
        for(size_t j=0;j+2<here.windows.size();j+=3){
            auto& v=here.windows[j];
            if((xyz(v.p)-eye).dot(xyz(v.n))>=0.)continue;
            for(int k=0;k<3;k++){
                const auto& p=here.windows[j+k];
                float pane=p.kind==1.046875f?5.6875f:p.kind==1.0546875f?5.5625f:5.625f;
                auto tint=p.kind==1.0546875f?p.c:decltype(p.c){.133f,.167f,.19f};
                s.nearbyGlass.push_back({point(xyz(p.p)-eye),p.n,tint,pane});
            }
        }
    }else push(here.windows);
    if(d<640.*640.){
        push(here.medium);
        for(const auto& person:here.crew){
            V eye=person.centre-xyz(s.cam.eye);
            double z=eye.dot(xyz(s.cam.front));
            if(outside(eye,z))continue;
            // A 65 m subject with a long lens can still be a hundred
            // pixels tall. Let the portrait follow angular size until
            // about 90 metres. The ordinary cockpit range is unchanged.
            double span=std::clamp(30./s.cam.tanH,29.,158.);
            if(eye.dot(eye)>span*span){push(person.distant);continue;}
            bool portrait=s.portraitCrew&&s.clubs->people.ready&&
                eye.dot(eye)<span*span*(.308+.037*std::sin(person.phase));
            if(person.id>=0&&(person.pose.radio||portrait)){
                auto pose=person.pose;
                double phase=person.phase+s.airTime*.81;
                if(pose.radio)launchview::operate(pose,s.airTime);
                else pose.turn+=.057*std::sin(phase)+.205*fronts::fade((std::sin(phase*.61)-.42)/.41);
                auto kit=launchview::clubKit(person.id);
                Shape a{s.moving,person.apron};a.enamel=true;
                if(portrait){
                    launchview::atRest(pose,person.id,phase);
                    s.clubs->people.portrait({a,kit.style,true},pose,kit,-1,0.,packed);
                }else launchview::uniform({a,kit.style,true},pose,kit,false);
                continue;
            }
            auto first=s.moving.size();push(person.close);
            // Look away and back. Poses depend only on the flight clock.
            double time=person.phase+s.airTime*.81;
            double yaw=.057*std::sin(time)+.205*fronts::fade((std::sin(time*.61)-.42)/.41);
            double cy=std::cos(yaw),sy=std::sin(yaw);
            auto turn=[&](V p){return V{cy*p.x+sy*p.y,cy*p.y-sy*p.x,p.z};};
            for(size_t i=first+person.faceStart;i<first+person.faceEnd;i++){
                auto& v=s.moving[i];v.p=point(person.neck+turn(xyz(v.p)-person.neck));
                v.n=point(turn(xyz(v.n)));
            }
        }
    }
    if(d<192.*192.)push(here.near);
}
}
