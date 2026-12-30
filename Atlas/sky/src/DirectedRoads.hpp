#pragma once
#include <zlib.h>
// In the original southern raster the two directions sometimes shared a
// stroke. The current road mesh follows separate OSM ways. Apply only
// surveyed displacements to the visual path, after indexing travel time.
namespace county {
struct DirectedRoads {
    struct Head{char sig[8];uint32_t points,count,source,hash;};
    struct Row{uint32_t index;int16_t x,y;};
    static_assert(sizeof(Head)==24&&sizeof(Row)==8);
    template<class Net> static bool load(Net& n,const std::string& root){
        const auto path=root+"/Activity/Approaches.bin";
        if(::access(path.c_str(),F_OK)<0)return errno==ENOENT;
        xc::Mapping data,source;
        if(!data.load(path,sizeof(Head)+sizeof(Row),sizeof(Head)+n.shape.size()*sizeof(Row)))return false;
        Head h;
        std::memcpy(&h,data.data(),sizeof h);
        if(std::memcmp(h.sig,"OSFORK01",8)||h.points!=n.shape.size()||h.count>h.points||
            data.size()!=sizeof(Head)+h.count*sizeof(Row))return false;
        if(!source.load(root+"/Journeys.bin",12,256*1024*1024)||
            crc32(0,source.data(),uInt(source.size()))!=h.source)return false;
        auto rows=data.data()+sizeof(Head);
        if(crc32(0,rows,uInt(h.count*sizeof(Row)))!=h.hash)return false;
        const auto* delta=reinterpret_cast<const Row*>(rows);
        unsigned line=0;
        for(unsigned i=0;i<h.count;i++){
            auto& d=delta[i];
            if(d.index>=h.points||(i&&d.index<=delta[i-1].index)||
                int64_t(d.x)*d.x+int64_t(d.y)*d.y>1550*1550)return false;
            while(line+1<n.lines.size()&&n.lines[line+1].first<=d.index)++line;
            auto& r=n.lines[line];
            if(r.kind>3||!r.aligned||!r.one)return false;
            auto& p=n.shape[d.index];
            p.x+=d.x*.01f;p.y+=d.y*.01f;
            r.minX=std::min(p.x,r.minX);r.maxX=std::max(p.x,r.maxX);
            r.minY=std::min(p.y,r.minY);r.maxY=std::max(p.y,r.maxY);
            r.individual=true;
            auto& bin=n.bins[n.row(p.y)*n.W+n.col(p.x)];
            // Route keys are sorted and deduplicated during spatial lookup.
            if(bin.empty()||bin.back()!=line)bin.push_back(line);
        }
        return true;
    }
};
} // namespace county
