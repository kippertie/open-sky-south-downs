#include "XCAirspace.hpp"
#include "AtlasGeodesy.hpp"
#include <cassert>
#include <fstream>
#include <iomanip>
// Supply a separately obtained UK AIP archive to run these checks.
// The tests contain no chart features or extracts.
int main(int argc,const char**argv){@autoreleasepool{
    using namespace skychart;
    assert(argc>=2);
    constexpr time_t start=20811LL*86400,end=start+28*86400;
    assert(cycle(start-1)==start-28*86400&&cycle(start)==start&&cycle(end-1)==start&&cycle(end)==end);
    NSData *zip=[NSData dataWithContentsOfFile:[NSString stringWithUTF8String:argv[1]]];
    assert(zip.length>0);
    NSString *why=nil;
    auto ref=argc>3?std::stoll(argv[3]):start;
    auto chart=decode(zip,ref,&why);
    if(!chart){fprintf(stderr,"ERROR %s\n",why.UTF8String);return 1;}
    assert(!chart->current(chart->effective-1)&&!chart->current(chart->effective+28*86400));
    assert(!decode(zip,ref+28*86400,&why)&&!decode(zip,ref-28*86400,&why));
    NSMutableData *broken=[zip mutableCopy];
    ((char*)broken.mutableBytes)[zip.length/2]^=32;
    assert(!decode(broken,ref,&why));
    assert(!decode([zip subdataWithRange:NSMakeRange(0,zip.length-5)],ref,&why));
    std::ofstream dst;
    if(argc>2)dst.open(argv[2]);
    int count[4]={};size_t n=0;
    for(auto&v:chart->zones){
        assert(v.contains(v.label));++count[v.group];
        assert(v.lo>=0&&v.hi>v.lo&&v.group>=0&&v.group<=3);
        assert(visible(v,v.lo,15)&&!visible(v,v.maximum(),15));
        assert(!visible(v,v.lo,15^(1<<v.group)));
        dst<<v.name.UTF8String<<'\t'<<v.kind.UTF8String<<'\t'<<v.category.UTF8String<<'\t'<<v.lo<<'\t'<<v.hi
           <<'\t'<<v.baseAGL<<'\t'<<v.topAGL<<'\t'<<v.group<<'\t'<<std::fixed<<std::setprecision(4);
        for(auto p:v.fill.front()){dst<<p.x+502000<<','<<p.y+108000<<' ';++n;}
        dst<<'\n';
    }
    printf("%s, %zu layers (%d %d %d %d), %zu vertices. Rollover and corruption checks passed.\n",
            dates(chart->effective).UTF8String,chart->zones.size(),count[0],count[1],count[2],count[3],n);
    return 0;
}}
