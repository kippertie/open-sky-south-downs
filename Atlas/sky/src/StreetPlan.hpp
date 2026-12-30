#pragma once
#include <zlib.h>
// The final few metres of a slip road and the through lane can have two
// survey traces but only one painted lane. These sparse intervals describe
// that overlap, and the separation of lanes on either side of a median.
namespace county::flow {
struct StreetPlan {
    struct Header {char signature[8];uint32_t rows,motion,survey,check;};
    struct Stroke {
        uint32_t part,index;
        uint8_t type,lane;uint16_t extra;
        float from,to,entry,exit,metres;
    };
    static_assert(sizeof(Header)==24&&sizeof(Stroke)==32);
    struct Span {uint32_t start=0,n=0;};
    std::vector<Span> spans[3];
    std::vector<Stroke> strokes;
    struct Plan {
        const Stroke* data=nullptr;
        uint32_t count=0;
        void apply(double s,int lane,double& offset,double& fade)const{
            for(uint32_t i=0;i<count;i++){
                auto& b=data[i];
                if(b.lane!=255&&b.lane!=lane)continue;
                if(s<b.from-b.entry||s>b.to+b.exit)continue;
                double u=s<b.from?1.-(b.from-s)/std::max(.001f,b.entry):
                         s>b.to?1.-(s-b.to)/std::max(.001f,b.exit):1.;
                if(!b.type)fade=std::min(fade,1.-u*u*(3.-2.*u));
                else offset+=u*b.metres;
            }
        }
    };
    Plan plan(int part,uint32_t index)const{
        if(spans[part].empty())return {};
        auto span=spans[part][index];
        return {strokes.data()+span.start,span.n};
    }
    template<class Schedule>
    bool load(const std::string& root,const Schedule& schedule){
        auto folder=root+"/Activity/";
        auto path=folder+"StreetPlan.bin";
        if(::access(path.c_str(),F_OK)<0)return errno==ENOENT;
        xc::Mapping map,lines;
        if(!map.load(path,sizeof(Header)+sizeof(Stroke),128u<<20))return false;
        Header h;
        std::memcpy(&h,map.data(),sizeof h);
        if(std::memcmp(h.signature,"OSLANE01",8)||!h.rows||h.motion!=schedule.header.crc||
           map.size()!=sizeof(Header)+h.rows*sizeof(Stroke)||
           !lines.load(folder+"Approaches.bin",24,64u<<20)||crc32(0,lines.data(),uInt(lines.size()))!=h.survey)return false;
        auto p=map.data()+sizeof(Header);
        if(crc32(0,p,uInt(h.rows*sizeof(Stroke)))!=h.check)return false;
        strokes.resize(h.rows);
        std::memcpy(strokes.data(),p,h.rows*sizeof(Stroke));
        for(int k=0;k<3;k++)spans[k].resize(schedule.header.lines[k]);
        for(uint32_t i=0;i<h.rows;i++){
            auto& s=strokes[i];
            if(s.part>2||s.index>=spans[s.part].size()||s.type>1||s.extra)return false;
            auto& line=schedule.parts[s.part].lines[s.index];
            if(line.group>=4||(s.lane!=255&&s.lane>=line.lanes)||!(s.from>=0.&&s.from<=s.to&&s.to<=line.metres+.21&&
                s.entry>=0&&s.exit>=0&&s.entry<=300.&&s.exit<=300.&&std::abs(s.metres)<=4.))return false;
            auto& span=spans[s.part][s.index];
            if(!span.n)span.start=i;
            else if(span.start+span.n!=i)return false;
            ++span.n;
        }
        return true;
    }
};
}
