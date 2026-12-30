#pragma once
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

// Per-scene tables. The airfield geometry is shared by all four launch
// layouts, but its world positions and crew poses are different each time.
namespace station {
struct Range {
    unsigned offset=0,count=0; // 16-bit elements, not bytes
};
struct Span {
    size_t first,vertices;
    Range order;
};
struct Index {
    static constexpr unsigned vehicles=3,bands=3,bodies=6;
    std::array<std::array<Range,bands>,vehicles> truck{};
    struct Body {
        std::vector<uint32_t> corner;
        Range order;
    };
    std::array<Body,bodies> crew{};
    // Three kinds of vehicles, the watch, and the apron. Fall back to
    // ordinary triangles if a future layout needs more runs.
    std::array<Span,64> spans{};
    size_t used=0;
    bool enabled=false;
    void begin(){used=0;}
    static Range append(std::vector<uint16_t>& bank,const std::vector<uint16_t>& triangles){
        if(bank.size()%2)bank.push_back(0);
        Range result{unsigned(bank.size()),unsigned(triangles.size())};
        bank.insert(bank.end(),triangles.begin(),triangles.end());
        return result;
    }
    static size_t padded(size_t n){return (n+2)/3*3;}
    bool add(size_t first,size_t vertices,Range order){
        if(!enabled||!order.count||!vertices||used>=spans.size())return false;
        assert(!used||spans[used-1].first+spans[used-1].vertices<=first);
        spans[used++]={first,padded(vertices),order};
        return true;
    }
    // Preserve the original order in the eye and both moving-shadow maps.
    // Each range either contains a complete indexed section or misses it.
    template<class Plain,class Indexed>
    void draw(size_t first,size_t end,Plain plain,Indexed indexed)const{
        for(size_t i=0;i<used;i++){
            const auto& part=spans[i];
            if(part.first>=end)break;
            if(part.first+part.vertices<=first)continue;
            assert(part.first>=first&&part.first+part.vertices<=end);
            if(first<part.first)plain(first,part.first);
            indexed(part);
            first=part.first+part.vertices;
        }
        if(first<end)plain(first,end);
    }
};
}
