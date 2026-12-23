#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <sstream>
#include <memory>
#include <locale>
#include <iomanip>
#include <tuple>
#include "FilmResponse.hpp"

namespace graphics {
struct Tone {
    float exposure=0, contrast=1, shadows=0, highlights=0, saturation=1, warmth=0;
    auto values()const{return std::make_tuple(exposure,contrast,shadows,highlights,saturation,warmth);}
    bool operator==(const Tone& other)const{return values()==other.values();}
};

// Other LUT readers skip this optional camera metadata as a comment.
struct Optics {
    int flare=-1;
    float vignette=0, grain=0, canopy=0, reflections=-1;
    static constexpr const char *tag="# SOUTH_DOWNS_OPTICS_V1 ";
    static Optics read(const std::string& line){
        std::istringstream in(line.substr(std::char_traits<char>::length(tag)));
        in.imbue(std::locale::classic());
        Optics v;
        std::string f,b,g,c,extra;
        if(!(in>>f>>v.flare>>b>>v.vignette>>g>>v.grain>>c>>v.canopy)||
           f!="flare"||b!="vignette"||g!="grain"||c!="canopy"||
           v.flare<0||v.flare>2||
           !(v.vignette>=0&&v.vignette<=.45f&&v.grain>=0&&v.grain<=.08f&&v.canopy>=0&&v.canopy<=2))return {};
        // Older tables have no reflection value. Preserve the current
        // strength when opening one of those looks.
        if(in>>extra){
            if(extra!="reflections"||!(in>>v.reflections)||!(v.reflections>=0&&v.reflections<=3)||in>>extra)return {};
        }
        return v;
    }
};

struct Cube {
    int edge=0;
    std::vector<float> rgba;
    // SDR .cube files, RGB triplets in red-fastest order, 0..1 domain.
    bool load(std::istream& file,Optics *settings=nullptr){
        Optics optics;
        int comments=0;
        std::string line;
        std::vector<float> values;
        int size=0;
        while(std::getline(file,line)){
            if(line.size()>4096)return false;
            // Ignore unrecognised, malformed or repeated camera comments.
            if(settings&&!size&&line.rfind(Optics::tag,0)==0)
                optics=++comments==1?Optics::read(line):Optics{};
            auto pos=line.find('#');if(pos!=std::string::npos)line.resize(pos);
            std::istringstream row(line);
            std::string key,extra;
            if(!(row>>key)||key=="TITLE")continue;
            if(key=="LUT_3D_SIZE"){
                if(size||!(row>>size)||size<2||size>65||row>>extra)return false;
                values.reserve(4*size*size*size);
            }else if(key=="DOMAIN_MIN"||key=="DOMAIN_MAX"){
                float expected=key=="DOMAIN_MIN"?0.f:1.f,v;
                for(int i=0;i<3;i++)if(!(row>>v)||v!=expected)return false;
                if(row>>extra)return false;
            }else{
                if(!size||int(values.size())>=4*size*size*size)return false;
                std::istringstream entry(line);
                for(int i=0;i<3;i++){
                    float value;
                    if(!(entry>>value)||!std::isfinite(value))return false;
                    values.push_back(std::clamp(value,0.f,1.f));
                }
                if(entry>>extra)return false;
                values.push_back(1.f);
            }
        }
        if(file.bad()||size<2||int(values.size())!=4*size*size*size)return false;
        if(settings)*settings=optics;
        edge=size;rgba.swap(values);return true;
    }
    void build(int look){
        edge=33;
        rgba.resize(4*edge*edge*edge);
        int i=0;
        for(int b=0;b<edge;++b)for(int g=0;g<edge;++g)for(int r=0;r<edge;++r){
            float x=r/32.f,y=g/32.f,z=b/32.f,l=.2126f*x+.7152f*y+.0722f*z;
            if(look==0||look==4){
                rgba[i++]=x;rgba[i++]=y;rgba[i++]=z;rgba[i++]=1.f;
                continue;
            }
            float warm=look==2?1.f:0.f;
            // Lower the toe gently and retain detail in the top stop.
            float curve=l*(1.f-l)*(2.f*l-1.f)*(.19f-.12f*l);
            float sat=.955f-.08f*warm-.065f*std::max(0.f,l-.5f);
            auto tone=[&](float v,float tint){
                float a=l+(v-l)*sat;
                float knee=std::max(0.f,a-.72f);
                return std::clamp(a-.42f*knee*knee+.005f*(1.f-a)+warm*tint+curve,0.f,1.f);
            };
            rgba[i++]=tone(x,.024f*l);
            rgba[i++]=tone(y,.003f*l);
            rgba[i++]=tone(z,.011f-.045f*l);
            rgba[i++]=1.f;
        }
    }
    // A compact imported table needs enough knots for nonlinear adjustments.
    // Preserving all its original sample positions keeps trilinear interpolation
    // identical before editing. Expand once, only when loading the file.
    void refine(){
        if(edge<2||edge>=33)return;
        int factor=(31+edge-1)/(edge-1),side=(edge-1)*factor+1;
        std::vector<float> values(4*side*side*side,0.f);
        int i=0;
        for(int b=0;b<side;++b)for(int g=0;g<side;++g)for(int r=0;r<side;++r,i+=4){
            int x=std::min(r/factor,edge-2),y=std::min(g/factor,edge-2),z=std::min(b/factor,edge-2);
            float u=float(r-x*factor)/factor,v=float(g-y*factor)/factor,w=float(b-z*factor)/factor;
            for(int k=0;k<8;k++){
                int j=4*(x+(k&1)+edge*(y+((k>>1)&1)+edge*(z+(k>>2))));
                float weight=(k&1?u:1-u)*(k&2?v:1-v)*(k&4?w:1-w);
                for(int c=0;c<3;c++)values[i+c]+=rgba[j+c]*weight;
            }
            values[i+3]=1;
        }
        edge=side;rgba.swap(values);
    }
    void adjust(const Tone& t){
        if(t==Tone{})return;
        // SDR values taper exposure in display space. A warm shift follows
        // luminance so that blank skies and deep blacks stay neutral.
        float gain=std::exp2(t.exposure/2.2f);
        for(size_t i=0;i<rgba.size();i+=4){
            float *v=&rgba[i];
            float l=.2126f*v[0]+.7152f*v[1]+.0722f*v[2];
            float y=std::clamp(l*gain,0.f,1.f);
            float lift=t.shadows*(1-y)*(1-y)+t.highlights*y*y;
            float tint=t.warmth*.44f*y*(1-y);
            float mid=(l*gain-.45f)*t.contrast+.45f+lift;
            for(int c=0;c<3;c++){
                float x=mid+(v[c]-l)*gain*t.contrast*t.saturation;
                v[c]=std::clamp(x+(1-c)*tint,0.f,1.f);
            }
        }
    }
    std::string encode(const Optics& settings={})const{
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out<<std::setprecision(9);
        if(settings.flare>=0){
            out<<Optics::tag<<"flare "<<settings.flare<<" vignette "<<settings.vignette
               <<" grain "<<settings.grain<<" canopy "<<settings.canopy;
            if(settings.reflections>=0)out<<" reflections "<<settings.reflections;
            out<<'\n';
        }
        out<<"TITLE \"South Downs\"\nLUT_3D_SIZE "<<edge<<"\nDOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 1 1\n";
        for(size_t i=0;i<rgba.size();i+=4)out<<rgba[i]<<' '<<rgba[i+1]<<' '<<rgba[i+2]<<'\n';
        return out.str();
    }
};
constexpr int resolutions[]={50,60,67,75,85,100};
// Follow the recorded scene clock. A paused repaint keeps the same exposure.
// A new flight, a different day or a seek meters its first frame afresh.
struct MeterClock {
    double time=0, start=0;
    int ordinal=0;
    bool active=false;
    float step(double now,double epoch,int date,bool automatic,bool changedView){
        double dt=now-time;
        bool reset=!active||epoch!=start||date!=ordinal||dt<0||dt>.5||(dt==0&&changedView);
        active=automatic;time=now;start=epoch;ordinal=date;
        return reset?-1.f:float(dt);
    }
};
struct Look {
    static constexpr float minEV=-18.f,maxEV=10.f,minStops=6.f,maxStops=30.f;
    static constexpr float normalStops=14.f,normalReflections=.30f;
    int resolution=5,scaler=2,grade=1,lens=1,haze=1;
    std::shared_ptr<const Cube> custom;
    Tone tone{};
    float vignette=.045f,grain=0.f,canopy=1.f,reflections=normalReflections;
    // Camera stops are applied independently of all colour table settings.
    // Manual exposure is absolute. In auto mode the same dial is compensation.
    bool autoExposure=true;
    float sceneEV=0, autoSpeed=.80f, sensorStops=normalStops;
    void adjustExposure(int steps){
        sceneEV=std::clamp(sceneEV+steps/3.f,minEV,maxEV);
        if(std::abs(sceneEV)<1.e-5f)sceneEV=0;
    }
    Cube colourCube()const{
        Cube out;
        if(grade==3&&custom)out=*custom;
        else out.build(grade==5?1:grade);
        if(grade==5){
            // Bake the capture curve and the non-spatial film print into the
            // existing 33-cube. There is no second pass over the screen.
            out.adjust(Tone{0.f,1.015f,0.f,0.f,.971f,0.f});
            for(size_t i=0;i<out.rgba.size();i+=4){
                float* v=&out.rgba[i];
                double l=(54.*v[0]+183.*v[1]+19.*v[2])/256.;
                auto p=FilmResponse::measure(255.*l,1);
                double base[]={p.r,p.g,p.b};
                for(int j=0;j<3;++j)
                    v[j]=std::clamp(float(base[j]/255.+(v[j]-l)*p.sat),0.f,1.f);
            }
        }
        if(grade!=0)out.adjust(tone);
        return out;
    }
    std::string exportCube()const{
        return colourCube().encode({lens,vignette,grain,canopy,reflections});
    }
    bool importCube(std::istream& file){
        Optics settings;
        auto imported=std::make_shared<Cube>();
        if(!imported->load(file,&settings))return false;
        imported->refine();
        custom=imported;grade=3;tone={};
        if(settings.flare>=0){
            lens=settings.flare;vignette=settings.vignette;
            grain=settings.grain;canopy=settings.canopy;
            if(settings.reflections>=0)reflections=settings.reflections;
        }
        return true;
    }
    void resetColour(){
        grade=1;lens=1;tone={};vignette=.045f;grain=0.f;canopy=1.f;reflections=normalReflections;
        autoExposure=true;sceneEV=0;autoSpeed=.80f;sensorStops=normalStops;
    }
    void useFilmCamera(){
        resetColour();
        grade=5;sceneEV=-.19f;sensorStops=14.8f;
        vignette=.084f;reflections=.32f;canopy=.91f;
    }
    auto cameraValues()const{
        return std::make_tuple(grade,lens,tone.values(),vignette,grain,canopy,reflections,
                               autoExposure,sceneEV,autoSpeed,sensorStops,custom);
    }
    bool filmCamera()const{
        Look film=*this;film.useFilmCamera();
        return cameraValues()==film.cameraValues();
    }
    int percent()const{return resolutions[std::clamp(resolution,0,5)];}
    float density()const{return haze==0?.76f:haze==1?1.f:1.36f;}
};

// One level of recall during this session, including the user's imported LUT.
// Never change draw resolution, upscaling or atmospheric haze on recall.
struct CameraPreset {
    Look previous{};
    bool ready=false;
    bool available(const Look& look)const{return ready&&previous.cameraValues()!=look.cameraValues();}
    bool change(Look& look,bool recall){
        if(recall){
            if(!available(look))return false;
            previous.resolution=look.resolution;previous.scaler=look.scaler;previous.haze=look.haze;
            std::swap(previous,look);
        }else{
            if(look.filmCamera())return false;
            previous=look;ready=true;look.useFilmCamera();
        }
        return true;
    }
};
}
