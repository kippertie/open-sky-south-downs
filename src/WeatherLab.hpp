#pragma once
#include "Session.hpp"
#include "Convection.hpp"

// Inspection only. Weather, aircraft and observer all sample the same
// world. Drawing an overlay must never trigger or suppress a release.
namespace weatherlab {
using namespace soaring;
struct Mark {
    double x=0,y=0,z=0,w=0,r=0,arrival=0;
};
struct Column {
    uint32_t id=0;
    Mark slice{},anchor{};
    std::vector<Mark> path;
    double age=0,base=0,top=0,water=0,range=0;
    bool wet=false,local=false;
    const char* stage="Rising";
};
struct Source {
    Mark position;
    double fraction,light,flux;
};
struct Grid {
    static constexpr int size=49;
    double west=0,south=0,step=0;
    std::array<float,size*size> data{};
    float at(int x,int y)const{return data[y*size+x];}
};
// Vertical section through the current probe. The abscissa increases
// downwind. Sample spacing is exactly 50 m in both directions.
struct Section {
    static constexpr int nx=81,nz=45;
    struct Cell {double total=0,thermal=0,water=0;};
    std::array<Cell,nx*nz> cells{};
    std::array<double,nx> ground{},east{},north{};
    const Cell& at(int i,int j)const{return cells[nx*j+i];}
    void build(const Weather& air,const Land& land,double t,double x,double y){
        double dx=-sin(air.from),dy=-cos(air.from);
        Weather background=air;background.day=0;background.thermal=0;
        cells.fill({});
        for(int i=0;i<nx;++i){
            east[i]=x+(i-40)*50.*dx;north[i]=y+(i-40)*50.*dy;
            ground[i]=land.flowHeight(east[i],north[i]);
            for(int j=0;j<nz;++j){
                if(j*50.<=ground[i])continue;
                auto& cell=cells[j*nx+i];
                cell.total=background.sample(land,east[i],north[i],j*50.,t).z;
                if(!air.day&&air.thermal>0.){
                    cell.thermal=air.sample(land,east[i],north[i],j*50.,t).z-cell.total;
                    cell.total+=cell.thermal;
                }
            }
        }
        if(!air.day)return;
        auto& world=convection::world(air,land,t);
        for(auto& a:world.active){
            double age=t-a.start;
            if(age<0||age>=a.crestAt+a.feed+39.)continue;
            for(int j=1;j<nz;++j){
                double z=50*j;
                if(z<=a.h||z>=a.peak)continue;
                auto q=a.at(z);
                if(age<q.time-30.||age>q.time+a.feed+39.)continue;
                double cx,cy;a.centre(world.env,z,age,q.time,cx,cy);
                double r=6.*a.scale(z);
                double side=(cx-x)*dy-(cy-y)*dx;
                if(fabs(side)>r)continue;
                double s=(cx-x)*dx+(cy-y)*dy;
                int left=std::max(0,40+int(std::floor((s-r)/50.)));
                int right=std::min(nx-1,40+int(std::ceil((s+r)/50.)));
                for(int i=left;i<=right;++i){
                    if(z<=ground[i])continue;
                    Wind v{};a.contribute(world.env,east[i],north[i],z,z-ground[i],t,v);
                    auto& c=cells[j*nx+i];c.total+=v.z;c.thermal+=v.z;
                }
            }
        }
        Field water;
        clouds(land,air,t,x,y,3000,water);
        for(auto& c:water){
            for(int j=0;j<nz;j++){
                double u=(j*50.-c.base)/c.depth;
                if(u<=0||u>=1)continue;
                double X=c.x+u*c.shearX,Y=c.y+u*c.shearY;
                for(int i=0;i<nx;++i){
                    double ax=(east[i]-X)/c.rx,ay=(north[i]-Y)/c.ry;
                    double rho=4*u*(1-u)-ax*ax-ay*ay;
                    if(rho>0)cells[j*nx+i].water+=c.water*rho;
                }
            }
        }
    }
};
enum Command {
    play=100,speedStep,backMinute,aheadMinute,jump,backToPlane,launchProbe,
    dayStep,monthStep,preset,seed,wind,angle,gain,humidity,probeHeight,
    togglePlumes,toggleShade,toggleClouds,toggleSlice,toggleChart,
    toggleTop,homeView,toggleFollow,toggleHelp,nextCore,hide,closeHelp,
    toggleSection,block,coreTag=1000
};
struct Observer {
    // The lab is an instrument with its own camera, controls and clock.
    // The parked Session owns the flight and any recording throughout.
    Weather air{};
    double utc=12*3600,alt=650,x=11800,y=4460;
    double heading=-.42,elevation=.255,distance=4350,fov=74;
    double oldEl=.255,oldYaw=-.42,oldRange=4350;
    static constexpr int rates[]={1,5,15,30,60,120,300,600};
    int speed=3,slice=0;  // 0 off, 1 convection, 2 vertical air including ridge and gusts
    bool active=false,paused=false,plan=false,clean=false,help=false;
    bool plumes=true,fields=false,heat=false,clouds=true,profile=true,fast=false;
    bool following=false,releaseFollow=false;
    uint32_t target=0;
    bool held[128]{};
    double aspect=1.75;
    ViewCam camera{};
    Sun sun{};
    Wind probe{};
    double thermal=0,ground=0,transmission=1.,lastGrid=-1;
    double gridX=0,gridY=0,gridAlt=0,gridScale=0;
    int gridMode=-1;
    Grid field{};
    Section cut{};bool sectionOn=false;
    std::vector<Column> columns;
    std::vector<Source> sources,collectors;
    double baseLevel=0,mixedCap=0;
    std::array<Mark,37> profileAir{};
    int mature=0;
    double fps=0,frameTime=0;
    int frames=0;
    Observer(){air.ordinal=172;air.day=Fair;air.speed=5;}
    double seconds()const{return utc-43200.;}
    void clearKeys(){std::fill(std::begin(held),std::end(held),false);fast=false;}
    void invalidate(){gridMode=-1;}
    void release(){following=false;releaseFollow=false;target=0;}
    void home(){
        release();plan=false;heading=-.42;elevation=.255;distance=4350;fov=74;
        x=11800;y=4460;alt=650;invalidate();
    }
    void topView(){
        if(plan){heading=oldYaw;elevation=oldEl;distance=oldRange;}
        else{oldYaw=heading;oldEl=elevation;oldRange=distance;heading=0;elevation=M_PI/2;distance=std::max(distance,4800.);}
        plan=!plan;invalidate();
    }
    double west=RangeGrid::west+100.,south=RangeGrid::south+100.;
    double east=RangeGrid::east-100.,north=RangeGrid::north-100.;
    void extentFor(const Land& land){
        west=land.region?RangeGrid::west+100.:100.;south=land.region?RangeGrid::south+100.:100.;
        east=land.region?RangeGrid::east-100.:23900.;north=land.region?RangeGrid::north-100.:8900.;
    }
    bool inRange(double u,double v)const{return u>=west&&u<=east&&v>=south&&v<=north&&RangeGrid::inside(u,v,100.);}
    void limit(){
        x=std::clamp(x,west,east);y=std::clamp(y,south,north);
        if(!RangeGrid::inside(x,y,100.)){
            if(x-RangeGrid::armEast<y-RangeGrid::shoulder)x=RangeGrid::armEast-100.;
            else y=RangeGrid::shoulder-100.;
        }
        distance=std::clamp(distance,55.,10800.);alt=std::clamp(alt,100.,2200.);
        elevation=std::clamp(elevation,-.4,1.5707963267948966);
        fov=std::clamp(fov,20.,105.);
    }
    void move(double right,double forward){
        if(!right&&!forward)return;
        release();
        x+=right*cos(heading)+forward*sin(heading);
        y+=forward*cos(heading)-right*sin(heading);
        limit();
    }
    void drag(double dx,double dy,bool pan,double width){
        if(pan){
            double scale=2*distance*std::tan(fov*M_PI/360.)/std::max(1.,width);
            move(-dx*scale,dy*scale);
        }else{
            if(plan){plan=false;elevation=1.51;}
            heading-=dx*.005;elevation+=dy*.0045;limit();
        }
    }
    void dolly(double steps,bool lens=false){
        if(lens)fov*=exp(steps*.055);else distance*=exp(steps*.105);
        limit();
    }
    void setTime(double t){
        utc=std::clamp(t,0.,86399.);
        if(air.day==Single)utc=std::clamp(utc,43200.-300.,43200.+810.);
        invalidate();
    }
    void change(int item,int by=1){
        bool isolated=air.day==Single;
        switch(item){
        case play:paused=!paused;break;
        case speedStep:speed=std::clamp(speed+by,0,7);break;
        case backMinute:setTime(utc-(isolated?10.:60.)*by);break;
        case aheadMinute:setTime(utc+(isolated?10.:60.)*by);break;
        case probeHeight:alt=british::metres(100.*(std::round(british::feet(alt)/100.)+by));limit();break;
        case togglePlumes:
            if(plumes&&!fields&&!isolated)fields=true;
            else{plumes=!plumes;fields=false;}
            break;
        case toggleShade:heat=!heat;break;
        case toggleClouds:clouds=!clouds;break;
        case toggleChart:profile=!profile;break;
        case toggleSection:sectionOn=!sectionOn;break;
        case toggleSlice:slice=(slice+3+by)%3;break;
        case toggleTop:topView();break;
        case homeView:home();break;
        case toggleFollow:if(following)release();else nearest();break;
        case nextCore:nearest();break;
        case toggleHelp:help=!help;clearKeys();break;
        case closeHelp:help=false;break;
        case hide:clean=!clean;help=false;break;
        case preset:
            air.pattern=fronts::Ordinary;air.mixingDepth=1.;
            air.day=air.day?1+(air.day+by+3)%4:(by>0?Fair:Shear);
            air.thermal=0.;
            air.speed=air.day==Shear?8.5:5.;
            air.from=.42;air.moisture=0.;air.heating=1.;
            if(air.day==Single){utc=43245.;air.seed=17;home();x=11350;y=4400;distance=2950;}
            else if(isolated)utc=43200.;
            release();break;
        case seed:if(!isolated){air.seed=1+(int(air.seed)-1+99+by)%99;release();}break;
        case dayStep:air.ordinal=ordinalDay(air.ordinal+by);release();break;
        case monthStep:air.ordinal=addMonth(air.ordinal,by);release();break;
        case gain:if(!isolated){air.heating=std::clamp(air.heating+by*.10,.3,1.6);release();}break;
        case humidity:if(!isolated){air.moisture=std::clamp(air.moisture+by*.00025,-.0025,.0015);release();}break;
        case wind:if(!isolated){air.speed=std::clamp(british::mps(std::round(british::knots(air.speed))+by),0.,british::mps(31.));release();}break;
        case angle:if(!isolated){air.from=std::fmod(air.from+2*M_PI+by*M_PI/12.,2*M_PI);release();}break;
        }
        invalidate();
    }
    void seek(double f){setTime(air.day==Single?42900.+1110.*f:86399.*f);}
    void tick(double dt){
        dt=std::clamp(dt,0.,.5);
        if(dt>0){
            ++frames;frameTime+=dt;
            if(frameTime>.6){fps=frames/frameTime;frames=0;frameTime=0.;}
        }
        if(!paused){
            utc+=dt*rates[speed];
            if(air.day==Single){
                if(utc>44010.){utc=42900.+std::fmod(utc-42900.,1110.);release();}
            }else if(utc>=86400.){
                utc=std::fmod(utc,86400.);air.ordinal=ordinalDay(air.ordinal+1);release();invalidate();
            }
        }
        double step=dt*(fast?3.8:1.)*std::clamp(distance*.40,80.,2900.);
        move(step*(held[2]-held[0]),step*(held[13]-held[1]));
        alt+=dt*(fast?610.:205.)*(held[14]-held[12]);limit();
    }
    bool travelling()const{return held[2]||held[0]||held[13]||held[1]||held[14]||held[12];}
    void aim(const Land& land){
        extentFor(land);
        limit();
        double cs=cos(heading),sn=sin(heading),ce=cos(elevation),se=sin(elevation);
        double ex=x-distance*ce*sn,ey=y-distance*ce*cs;
        double ez=std::max(land.height(ex,ey)+32.,alt+distance*se);
        double angle=std::atan2(ez-alt,std::max(.0001,distance*ce));
        ce=cos(angle);se=sin(angle);
        camera.eye={float(ex),float(ey),float(ez)};
        camera.right={float(cs),float(-sn),0};
        camera.front={float(sn*ce),float(cs*ce),float(-se)};
        camera.up={float(sn*se),float(cs*se),float(ce)};
        camera.tanH=float(tan(fov*M_PI/360.));camera.time=float(seconds());camera.sun=sun;
    }
    struct Point {double u=0,v=0;bool visible=false;};
    Point project(double X,double Y,double Z)const{
        auto dot=[&](Vec3 a){return (X-camera.eye.x)*a.x+(Y-camera.eye.y)*a.y+(Z-camera.eye.z)*a.z;};
        const double d=dot(camera.front)*camera.tanH;
        if(d<2)return {};
        return {.5+.5*dot(camera.right)/d,.5+.5*aspect*dot(camera.up)/d,true};
    }
    void pick(double u,double v){
        double du=(2*u-1)*camera.tanH,dv=(2*v-1)*camera.tanH/aspect;
        auto ray=[&](float a,float b,float c){return a+b*du+c*dv;};
        auto& c=camera;
        double dz=ray(c.front.z,c.right.z,c.up.z);
        if(fabs(dz)<1.e-6)return;
        double length=(alt-c.eye.z)/dz;
        if(length<=0||length>20000.)return;
        x=c.eye.x+length*ray(c.front.x,c.right.x,c.up.x);
        y=c.eye.y+length*ray(c.front.y,c.right.y,c.up.y);
        release();limit();invalidate();
    }
    static Mark section(const convection::Pulse& a,const convection::World& world,double z,double t,const Land& land){
        auto c=a.axis(world.env,z,t);
        Wind v;
        a.contribute(world.env,c.x,c.y,z,z-land.flowHeight(c.x,c.y),t,v);
        return {c.x,c.y,z,v.z,c.radius,a.at(z).time};
    }
    void inspect(const Land& land){
        extentFor(land);limit();
        const double t=seconds();
        sun=sunlight(air.ordinal,t);
        columns.clear();sources.clear();collectors.clear();mature=0;
        // A ridge-only release has no convective world. Sample the same
        // slope flow, gusts and optional practice lift as the aircraft.
        if(!air.day){
            release();baseLevel=mixedCap=0.;ground=land.flowHeight(x,y);
            thermal=0.;transmission=sun.z>0?1.:0.;
            probe=alt>ground?air.sample(land,x,y,alt,t):Wind{};
            if(air.thermal>0.&&alt>ground){
                Weather background=air;background.thermal=0.;
                thermal=probe.z-background.sample(land,x,y,alt,t).z;
            }
            finishProbe(land,nullptr,t);
            return;
        }
        auto& world=convection::world(air,land,t);
        std::vector<float> bases;
        baseLevel=0;mixedCap=world.env.cap;
        for(auto& a:world.active){
            double age=t-a.start;
            if(age<0||t>a.end()+39)continue;
            bool tracked=following&&target==a.id;
            if(a.local&&!tracked&&(!plumes||!fields||clean))continue;
            Cloud c{};
            bool wet=a.body(world.env,t,c);
            // Cull only on horizontal position. Unsaturated pulses must
            // still be visible in the lab, even before a first wisp.
            auto mark=section(a,world,alt,t,land);
            if(!tracked&&(std::abs(mark.x-x)>13000.||std::abs(mark.y-y)>13000.))continue;
            Column p;
            p.range=std::hypot(mark.x-x,mark.y-y);
            if(a.local&&!land.within(mark.x,mark.y))continue;
            if(a.local&&!tracked&&(p.range>4900.||mark.w<.15))continue;
            // Gate by this pulse, then report all convection at the mark.
            // A neighbouring return flow can substantially reduce local lift.
            if(mark.w>.025&&land.within(mark.x,mark.y)){
                Wind v{};
                world.local(mark.x,mark.y,alt,alt-land.flowHeight(mark.x,mark.y),t,v);
                mark.w=v.z;
            }
            p.id=a.id;p.age=age;p.wet=wet;p.local=a.local;p.slice=mark;p.anchor=mark;
            if(wet){
                p.base=c.base;p.top=c.base+c.depth;p.water=c.water;
                if(land.within(mark.x,mark.y)){
                    ++mature;
                    if(c.water>.05f&&age<=a.wetAt+a.feed)bases.push_back(c.base);
                }
            }
            p.stage=a.local?(age>mark.arrival+a.feed?"Fading":"Field"):wet?(age>a.wetAt+a.feed?"Fading":age<a.crestAt?"Growing":"Mature"):
                    (age>a.crestAt+a.feed?"Spent":a.lcl&&age<a.wetAt?"Rising":"Blue");
            // Keep individual short trails close to the probe. Distant
            // local releases remain visible as rings on the sampled plane.
            if(p.range<(a.local?1800.:10500.)||tracked){
                for(int i=1;i<a.n;i+=2){
                    Mark m=section(a,world,a.h+convection::slab*i,t,land);
                    if(m.w>.025){
                        p.path.push_back(m);
                        if(m.w>p.anchor.w)p.anchor=m;
                    }
                }
            }
            if(!wet&&p.path.empty()&&mark.w<.03)continue;
            if(mark.w>.15)p.anchor=mark;
            else if(wet&&p.path.empty())p.anchor={c.x,c.y,c.base,0.,c.rx};
            columns.push_back(std::move(p));
        }
        std::sort(columns.begin(),columns.end(),[](const auto& a,const auto& b){return a.range<b.range;});
        if(following){
            bool found=false;
            for(auto& p:columns)if(p.id==target){
                x=p.slice.x;y=p.slice.y;found=true;break;
            }
            if(!found||!inRange(x,y)){release();releaseFollow=true;}
        }
        limit();ground=land.flowHeight(x,y);
        if(!bases.empty()){
            auto middle=bases.begin()+bases.size()/2;
            std::nth_element(bases.begin(),middle,bases.end());
            baseLevel=*middle;
        }
        for(auto& p:world.sites){
            if(std::abs(p.x-x)>14000.||std::abs(p.y-y)>14000.)continue;
            double beam=p.shade,flux=p.incident*(.235+.765*p.shade);
            if(p.count){
                beam=flux=0;
                for(size_t k=p.first;k<p.first+p.count;k++){
                    auto& a=world.collectors[k];auto& b=world.stores[k];
                    double sunlit=b.incoming*(.235+.765*b.shade);
                    beam+=b.shade;flux+=sunlit;
                    if(a.mapped&&heat){
                        double charge=fields?b.mixedHeat/world.thresholdFor(a,b):b.heat/p.threshold;
                        collectors.push_back({{a.x,a.y,a.h+3},charge,b.shade,sunlit});
                    }
                }
                beam/=p.count;flux/=p.count;
            }
            if(land.within(p.x,p.y))
                sources.push_back({{p.x,p.y,p.h+5},p.H/p.threshold,beam,flux});
        }
        thermal=0;
        if(alt>ground){
            Wind only{};
            world.local(x,y,alt,alt-ground,t,only);thermal=only.z;
            probe=air.sample(land,x,y,alt,t);
        }else probe={};
        transmission=sun.z>0?1.:0.;
        for(auto& a:world.active){Cloud c;if(a.body(world.env,t,c))transmission*=transmittance(c,x,y,ground,sun);}
        if(sun.z>0){
            Field high;
            double dx=sun.sx(),dy=sun.sy();
            upperClouds(air,t,x+(4800.-ground)*dx,y+(4800.-ground)*dy,2300.*std::hypot(dx,dy),high);
            for(auto& c:high)transmission*=transmittance(c,x,y,ground,sun);
        }
        finishProbe(land,&world,t);
    }
    void finishProbe(const Land& land,convection::World* state,double t){
        if(profile){
            for(int i=0;i<int(profileAir.size());++i){
                double z=i*60.;
                profileAir[i]={x,y,z,z>ground?air.sample(land,x,y,z,t).z:0};
            }
        }
        aim(land);
        if(slice&&!clean)sampleGrid(land,state,t);
        if(sectionOn&&!clean)cut.build(air,land,t,x,y);
    }
    void sampleGrid(const Land& land,convection::World* state,double t){
        double extent=std::clamp(distance*.85,850.,5900.);
        if(gridMode==slice&&std::abs(lastGrid-t)<.001&&gridX==x&&gridY==y&&gridAlt==alt&&gridScale==extent)return;
        gridX=x;gridY=y;gridAlt=alt;gridScale=extent;lastGrid=t;gridMode=slice;
        field.west=x-extent;field.south=y-extent;
        field.step=2*extent/(Grid::size-1);
        // Splat the compact support of each live slice, with the same
        // cut-off as Pulse::contribute. A full nearest-neighbour scan at
        // every grid point would dominate the time cost in plan view.
        constexpr int N=Grid::size;
        std::array<double,N*N> h{};
        Weather ambient=air;ambient.day=0;ambient.thermal=0;
        field.data.fill(0);
        for(int j=0;j<N;++j)for(int i=0;i<N;++i){
            double X=field.west+i*field.step,Y=field.south+j*field.step;
            if(!land.within(X,Y))continue;
            h[j*N+i]=alt-land.flowHeight(X,Y);
            if(h[j*N+i]<=0)continue;
            if(!state&&air.thermal>0.){
                double total=air.sample(land,X,Y,alt,t).z;
                field.data[j*N+i]=float(slice==2?total:total-ambient.sample(land,X,Y,alt,t).z);
            }else if(slice==2)field.data[j*N+i]=float(ambient.sample(land,X,Y,alt,t).z);
        }
        if(!state)return;
        auto& world=*state;
        for(auto& a:world.active){
            if(alt<=a.h||alt>=a.peak)continue;
            auto q=a.at(alt);
            double age=t-a.start;
            if(age<q.time-30.||age>q.time+a.feed+39.)continue;
            double cx,cy;
            a.centre(world.env,alt,age,q.time,cx,cy);
            double r=6.*a.scale(alt);
            auto index=[&](double v){return std::clamp(int(floor(v/field.step)),0,N);};
            int i0=index(cx-r-field.west),i1=std::min(N,index(cx+r-field.west)+1);
            int j0=index(cy-r-field.south),j1=std::min(N,index(cy+r-field.south)+1);
            for(int j=j0;j<j1;++j)for(int i=i0;i<i1;++i)if(h[j*N+i]>0){
                Wind v{};
                a.contribute(world.env,field.west+i*field.step,field.south+j*field.step,
                             alt,h[j*N+i],t,v);
                field.data[j*N+i]+=float(v.z);
            }
        }
    }
    bool exportSection(const Land& land,const std::string& path){
        cut.build(air,land,seconds(),x,y);
        std::ofstream f(path);
        if(!f)return false;
        f<<"ordinal,utc_s,preset,seed,from_deg,wind_mps,heating,humidity_offset_kgkg,along_wind_m,east_m,north_m,msl_m,terrain_m,thermal_mps,vertical_air_mps,water_proxy,probe_msl_m,msl_ft,terrain_ft,thermal_kt,air_kt,pressure_hpa,wind_kt,probe_ft\n";
        f<<std::setprecision(14);
        for(int j=0;j<Section::nz;++j)for(int i=0;i<Section::nx;++i){
            if(j*50.<=cut.ground[i])continue;
            auto& c=cut.at(i,j);
            f<<air.ordinal<<','<<utc<<','<<air.day<<','<<air.seed<<','<<air.from*180./M_PI
             <<','<<air.speed<<','<<air.heating<<','<<air.moisture<<','<<(i-40)*50<<','
             <<cut.east[i]<<','<<cut.north[i]<<','<<j*50<<','<<cut.ground[i]<<','
             <<c.thermal<<','<<c.total<<','<<c.water<<','<<alt<<','<<british::feet(j*50.)<<','<<british::feet(cut.ground[i])
             <<','<<british::knots(c.thermal)<<','<<british::knots(c.total)
             <<','<<british::hPa(convection::Profile::pressure(j*50.))<<','<<british::knots(air.speed)<<','<<british::feet(alt)<<'\n';
        }
        f.close();return bool(f);
    }
    void focus(uint32_t id){
        for(auto& p:columns)if(p.id==id){
            following=true;releaseFollow=false;target=id;
            x=p.slice.x;y=p.slice.y;limit();invalidate();return;
        }
    }
    void nearest(){
        const Column* best=nullptr;double score=-1.;
        for(auto& c:columns){
            if(!inRange(c.slice.x,c.slice.y)||c.id==target)continue;
            double quality=(std::max(0.,c.slice.w)+.11*std::max(0.,c.anchor.w)+.02*c.water)/(600.+c.range);
            if(quality>score){score=quality;best=&c;}
        }
        if(best)focus(best->id);
    }
    void launch(Session& s,const Land& land)const{
        s.route=0;s.wind=air.day?Session::dayWind(Day(air.day)):(air.thermal>0?4:air.speed==0?3:0);s.weatherSeed=int(air.seed);s.fieldSources=air.fieldSources;
        s.reset();
        s.fromLab=true;s.air=air;s.air.epoch=seconds();
        auto& f=s.f;f.x=x;f.y=y;f.z=std::max(alt,land.height(x,y)+120.);
        f.hdg=std::remainder(heading,2*M_PI);
        f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.setAxes();
        s.traceVisibility=1;s.paused=true;
    }
    void present(Scene& scene,double ratio){
        aspect=ratio;
        inspect(scene.land);
        scene.observe(camera,ratio,air,seconds(),!clouds);
    }
};
}
