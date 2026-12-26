#include "Aircraft.hpp"
#include "FlightPortrait.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>

int main(int argc,char** argv){
    FlightPortrait pilot;
    assert(argc==2&&pilot.load(argv[1]));
    for(int i=0;i<4;++i){
        Flight f;
        f.time=3.19*i;f.pitch=.11*i;f.bank=.27*i;f.setAxes();
        const auto* face=i%2?&pilot:nullptr;
        Mesh ref,test,scratch;
        cockpit::HandRanges a{},b{};
        b.indexExterior=true;
        drawAircraft(ref,f,{},false,0,{},scratch,&a,face,true);
        drawAircraft(test,f,{},false,0,{},scratch,&b,face,true);
        auto order=exteriorOrder(face);
        auto span=b.exterior;
        assert(span.count&&span.portrait==bool(face)&&span.first+span.count<=test.size());
        assert(ref.size()==test.size()+order.size()-span.count);
        size_t j=0;
        auto check=[&](size_t k){assert(!memcmp(&test.at(k),&ref.at(j++),sizeof(Vertex)));};
        for(size_t k=0;k<span.first;k++)check(k);
        for(auto k:order){assert(k<span.count);check(k+span.first);}
        for(size_t k=span.first+span.count;k<test.size();k++)check(k);
        assert(j==ref.size()&&a.used==b.used);
        for(unsigned k=0;k<b.used;k++){
            auto x=a.spans[k],y=b.spans[k];
            assert(x.first==y.first+order.size()-span.count&&x.count==y.count&&x.mirrored==y.mirrored);
        }
        printf("Pose %d, %zu source vertices from %zu uploads. Exact ordering and attributes.\n",i,ref.size(),test.size());
    }
}
