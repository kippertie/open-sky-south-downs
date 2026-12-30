#pragma once
#include "PoolBirdModels.hpp"
#include "WaterSurface.hpp"
#include <cerrno>
#include <limits>

namespace activity::poolbirds {

struct Header {
    char magic[8];
    uint32_t pools,reserved;
};
struct Pool {
    float x,y,z,major,minor,bearing,period;
    uint32_t key;
    uint8_t species,adults,young,flags;
};
static_assert(sizeof(Header)==16&&sizeof(Pool)==36);

struct Position {
    Axis water,forward;
    uint32_t seed;
};

inline unsigned youngOn(const Pool& p,unsigned ordinal){
    return p.species==Swan&&ordinal>=142&&ordinal<=289?p.young:0;
}

inline Position member(const Pool& p,double seconds,unsigned i,unsigned young){
    const double phase=birds::turn*loop(loop(seconds,p.period)/p.period+birds::unit(p.key+845u),1.);
    const Axis along{std::cos(p.bearing),std::sin(p.bearing),0.};
    const Axis across{-along.y,along.x,0.};
    const Axis centre=Axis{p.x,p.y,p.z}+along*(p.major*std::cos(phase))+across*(p.minor*std::sin(phase));
    const Axis forward=(along*(-p.major*std::sin(phase))+across*(p.minor*std::cos(phase))).unit();
    const Axis left{-forward.y,forward.x,0.};
    const uint32_t key=birds::gene(p.key+i*89477u+7829u);
    const double wandering=std::sin(phase*(i%2?2.:3.)+1.74*birds::centred(key+39u));
    double aft=0.,side=0.;
    if(p.species==Swan){
        if(i<p.adults){
            if(i>0){aft=-.53*(young+1.)-.79;side=.56;}
        }else{
            const unsigned chick=i-p.adults;
            aft=-.82-.64*chick;
            side=(chick&1u)?-.19:.20;
        }
    }else{
        const double pitch=p.species==Greylag?.72:.43;
        aft=-pitch*double(i);
        side=i?((i&1u)?-.66:.66)*pitch*(1.+.17*double(i)):0.;
    }
    side+=.14*wandering+.071*birds::centred(key+233u);
    aft+=.095*std::sin(phase*2.+.7*i);
    return {centre+forward*aft+left*side,forward,key};
}

struct Stats {
    unsigned flocks=0,birds=0,cygnets=0,hidden=0,wakes=0;
    size_t vertices=0;
};

inline void ripples(Scene& scene,Kind species,Position p,double flight,double range,double growth=1.){
    if(range>185.||!scene.detailedTraffic)return;
    const double clock=oscillator(flight,species==Swan?.89:1.46,birds::unit(p.seed+612u));
    const double scale=growth*(species==Swan?1.:species==Greylag?.754:.484);
    const Axis across{-p.forward.y,p.forward.x,0.};
    const Axis eye=(Axis{scene.cam.eye.x,scene.cam.eye.y,scene.cam.eye.z}-p.water).unit();
    const double foreshorten=.32+.68*std::sqrt(std::abs(eye.z));
    const Axis reflected=Axis{eye.x,eye.y,0.}*scale;
    const Vec3 dark{.095f,.148f,.172f},silver{.708f,.813f,.815f};
    const double seam=std::sin(clock);
    // Contact and broad, broken reflection. Neither casts a second shadow.
    water::foamPatch(scene,p.water,p.forward,.571*scale,.217*scale,.439f,p.seed,false,dark);
    if(range<93.){
        const auto tint=species==Swan?Vec3{.805f,.821f,.801f}:Vec3{.357f,.293f,.207f};
        water::foamPatch(scene,p.water+reflected*.143,p.forward,.387*scale,.145*scale,
            float(.224*foreshorten),p.seed+44u,false,tint);
        if(species==Swan)
            water::foamPatch(scene,p.water+reflected*.381+p.forward*(scale*.347),eye.z<.89?
                Axis{eye.x,eye.y,0.}.unit():p.forward,.287*scale,.073*scale,.142f,p.seed+89u,false,tint);
    }
    // Bow compression, a narrow shadow trough, and the smaller ripples
    // made by the two alternating feet. Keep the apex against the breast.
    const double period=.96+.14*birds::centred(p.seed+17u);
    const double angle=.604+.102*birds::centred(p.seed+46u);
    for(double sign:{-1.,1.}){
        const double thrust=.94+.123*seam*sign;
        auto line=[&](double offset,double opacity,Vec3 dye,int n){
            water::wavelet(scene,false,dye,n,[&](double t,Axis& base,Axis& edge){
                double q=t*t*.49+.51*t;
                const double phase=13.*q-clock+sign*.42;
                double behind=2.14*period*q-.366+offset*.161;
                double open=.048+.146*(1.-std::exp(-18.*q))+angle*q*(1.06+.202*q)+offset*(.55+2.41*q);
                open+=.043*std::sin(phase)*q+.012*std::sin(phase*2.)*std::min(1.,q*6.);
                double width=(.030+.057*q)*(.92+.24*std::sin(phase+2.2));
                base=p.water+(across*(sign*open)-p.forward*behind)*scale;
                edge=(p.forward*(.27+.8*std::exp(-13.*q))+across*sign)*width*scale;
                return float(opacity*thrust*std::min(1.,t*8.9)*(1.-q)*(1.-q)*(.76+.24*std::cos(phase)));
            });
        };
        if(range<61.)line(-.038,.363,dark,8);
        line(.0,.388+.057*seam*sign,silver,range<52.?10:5);
        if(range<46.)line(.083,.128*thrust,silver,8);
        if(range>81.)continue;
        for(int i=0;i<2;i++){
            const double q=(i+loop(clock/birds::turn+(sign>0.?.5:0.),1.))*.5;
            const Axis centre=p.water+(across*(sign*.109)-p.forward*(.217+q*1.35))*scale;
            const double diameter=.117+.421*q;
            water::wavelet(scene,false,silver,6,[&](double u,Axis& a,Axis& b){
                double phi=-.145+1.77*u+.071*seam*sign;
                Axis radius=across*(sign*std::cos(phi))-p.forward*std::sin(phi);
                a=centre+radius*(diameter*scale);
                b=radius*((.022+.046*q)*scale*(1.12+.22*std::cos(phi*3.33)));
                return float(.224*std::min(1.,q*9.)*(1.-q)*(1.-q)*std::max(0.,std::sin(u*M_PI)));
            });
        }
    }
}

struct Layer {
    static constexpr int pitch=3000;
    static constexpr int columns=(gb::east-gb::west)/pitch,rows=(gb::north-gb::south)/pitch;
    static constexpr int cells=columns*rows;
    static constexpr const char* name="/Activity/PoolBirds.bin";
private:
    std::shared_ptr<const xc::Mapping> file;
    const uint32_t* starts=nullptr;
    const Pool* pools=nullptr;
    uint32_t count=0;

    static int col(double x){return std::clamp(int((x-gb::west)/pitch),0,columns-1);}
    static int row(double y){return std::clamp(int((y-gb::south)/pitch),0,rows-1);}
public:
    bool load(const std::string& root){
        *this={};
        std::string path=root+name;
        if(::access(path.c_str(),F_OK)<0)return errno==ENOENT;
        constexpr size_t indexBytes=(cells+1)*sizeof(uint32_t);
        constexpr size_t start=sizeof(Header)+indexBytes;
        auto map=std::make_shared<xc::Mapping>();
        if(!map->load(path,start+sizeof(Pool),start+20000ull*sizeof(Pool)))return false;
        Header h{};
        std::memcpy(&h,map->data(),sizeof(h));
        if(std::memcmp(h.magic,"OSPOOL01",8)||h.reserved||!h.pools||h.pools>20000||
           map->size()!=start+h.pools*sizeof(Pool))return false;
        auto offset=reinterpret_cast<const uint32_t*>(map->data()+sizeof(h));
        auto entries=reinterpret_cast<const Pool*>(map->data()+start);
        if(offset[0]||offset[cells]!=h.pools)return false;
        for(int cell=0;cell<cells;++cell){
            if(offset[cell+1]<offset[cell]||offset[cell+1]>h.pools)return false;
            for(uint32_t i=offset[cell];i<offset[cell+1];++i){
                const auto& p=entries[i];
                if(!std::isfinite(p.x)||!std::isfinite(p.y)||!gb::contains(p.x,p.y)||
                   cell!=col(p.x)+columns*row(p.y)||!(p.z>-.50f&&p.z<520.f)||
                   !(p.major>3.5f&&p.major<17.f&&p.minor>2.3f&&p.minor<p.major)||
                   !(p.period>=85.f&&p.period<480.f&&p.bearing>=0.f&&p.bearing<6.284f)||
                   p.species>=Count||!(p.adults>=2&&p.adults<=5)||p.young>4||p.flags||
                   (p.species!=Swan&&p.young)||(p.species==Swan&&p.adults!=2)||
                   (i>offset[cell]&&entries[i-1].key>=p.key))return false;
            }
        }
        starts=offset;pools=entries;count=h.pools;file=std::move(map);
        return true;
    }

    size_t size()const{return count;}

    template<class Visit>
    void nearby(double x,double y,double extent,Visit&& visit)const{
        if(!file||!std::isfinite(x)||!std::isfinite(y)||!(extent>0.&&extent<=2000.)||
           x<gb::west-extent||x>gb::east+extent||y<gb::south-extent||y>gb::north+extent)return;
        const int a=col(x-extent),b=col(x+extent)+1;
        for(int j=row(y-extent);j<=row(y+extent);++j)
            for(uint32_t at=starts[j*columns+a];at<starts[j*columns+b];++at)visit(pools[at]);
    }

    Stats draw(Scene& scene,double flight)const{
        Stats stats;
        if(scene.hideWater||!std::isfinite(flight)||!file)return stats;
        const Axis eye{scene.cam.eye.x,scene.cam.eye.y,scene.cam.eye.z};
        const Axis front{scene.cam.front.x,scene.cam.front.y,scene.cam.front.z};
        const Axis right{scene.cam.right.x,scene.cam.right.y,scene.cam.right.z};
        const Axis up{scene.cam.up.x,scene.cam.up.y,scene.cam.up.z};
        const Axis light{scene.cam.sun.x,scene.cam.sun.y,scene.cam.sun.z};
        const unsigned ordinal=scene.atmosphere.ordinal>0?unsigned(scene.atmosphere.ordinal):174u;
        const double perspective=std::clamp(.8391/std::max(.085f,scene.cam.tanH),.79,1.42);
        std::vector<std::pair<double,const Pool*>> order;
        order.reserve(16);
        nearby(eye.x,eye.y,1350.,[&](const Pool& p){
            const Axis delta=Axis{p.x,p.y,p.z}-eye;
            const double d=delta.length(),f=delta.dot(front),radius=p.major+5.4;
            const double half=std::max(0.,f)*scene.cam.tanH;
            constexpr double far[]={925.,485.,706.};
            if(d>far[p.species]*perspective||f< -radius||
               std::abs(delta.dot(right))>half+radius||
               std::abs(delta.dot(up))>half/std::max(.5,scene.rig.aspect)+radius)return;
            order.emplace_back(d,&p);
        });
        std::sort(order.begin(),order.end(),[](auto a,auto b){
            return a.first==b.first?a.second->key<b.second->key:a.first<b.first;
        });
        constexpr size_t vertexLimit=66000;
        const auto begin=scene.moving.size(),waterBegin=scene.nearbyGlass.size();
        auto countVertices=[&](){return scene.moving.size()-begin+scene.nearbyGlass.size()-waterBegin;};
        for(const auto& entry:order){
            if(stats.flocks>=9||stats.birds>=37)break;
            const Pool& p=*entry.second;
            unsigned seen=0,young=youngOn(p,ordinal);
            const auto species=Kind(p.species);
            for(unsigned i=0;i<p.adults+young&&stats.birds<37;++i){
                auto q=member(p,flight,i,young);
                if(!water::waterPoint(scene,q.water,false)){++stats.hidden;continue;}
                q.water.z-=.028;
                double d=(q.water-eye).length()/perspective;
                int quality=d<46.&&species==Swan?3:d<73.?2:d<178.?1:0;
                if(!scene.detailedTraffic)quality=std::min(quality,1);
                const bool cygnet=i>=p.adults;
                const double size=cygnet?.40+.39*std::clamp((double(ordinal)-144.)/131.,0.,1.):1.;
                Dress dress{cygnet,species==Swan&&i<p.adults?int(i):species==Mallard?int((p.key+i)%2u):-1,size};
                auto before=scene.moving.size();
                swimmer(scene.moving,species,q.seed,quality,q.water,std::atan2(q.forward.x,q.forward.y),
                        flight,ordinal,dress,light,d<205.?&eye:nullptr);
                if(countVertices()>vertexLimit){scene.moving.resize(before);break;}
                ++stats.birds;++seen;
                if(cygnet)++stats.cygnets;
                if(d<185.&&countVertices()+1110<=vertexLimit){
                    size_t waves=scene.nearbyGlass.size();
                    ripples(scene,species,q,flight,d,size);
                    if(scene.nearbyGlass.size()!=waves)++stats.wakes;
                }
            }
            if(seen)++stats.flocks;
        }
        stats.vertices=countVertices();
        return stats;
    }
};

} // namespace activity::poolbirds
