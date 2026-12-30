#pragma once
// Views of the selected current UK AIP cycle. No operational or clearance logic.
// All distances on the map are local scene metres. Floors and tops retain
// source units on screen. Flight levels use nominal feet only for slicing.
#import <Cocoa/Cocoa.h>
#include <atomic>
#include <memory>
#include <ctime>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "XCDomain.hpp"

namespace skychart {
using Lines=std::vector<std::vector<NSPoint>>;
struct Volume {
    NSString *name,*kind,*category,*flags,*base,*top;
    int group,lo,hi;
    NSPoint label;
    NSRect rect;
    Lines fill,edges;
    bool baseAGL=false,topAGL=false,overWater=false;
    double floorAt(double ground)const{return lo+(baseAGL?ground:0.);}
    double topAt(double ground)const{return hi+(topAGL?ground:0.);}
    int maximum()const{return hi+(topAGL&&!overWater?4600:0);}
    bool contains(NSPoint p)const{
        if(!NSPointInRect(p,rect))return false;
        bool hit=false;
        for(auto& loop:fill){
            NSPoint a=loop.back();
            for(auto b:loop){
                if((a.y>p.y)!=(b.y>p.y)&&p.x<(b.x-a.x)*(p.y-a.y)/(b.y-a.y)+a.x)hit=!hit;
                a=b;
            }
        }
        return hit;
    }
    NSString* limits()const{return [NSString stringWithFormat:@"%@ – %@",base,top];}
    NSString* title()const{
        return category.length?[NSString stringWithFormat:@"%@   ·   Class %@",name,category]:name;
    }
    NSString* tag()const{
        return category.length?[NSString stringWithFormat:@"%@  %@",kind,category]:kind;
    }
    unsigned colour()const{
        return std::array<unsigned,4>{0x89d4ff,0xff8987,0xffc070,0xdab1ff}[group];
    }
};
struct Atlas {
    std::vector<Volume> zones;
    time_t effective=0;
    bool surveyed=false;
    bool current(time_t now)const{
        return !zones.empty()&&effective<=now&&now<effective+28*86400;
    }
};
using Chart=std::shared_ptr<const Atlas>;
time_t cycle(time_t now);
NSString *dates(time_t start);
NSURL *fileURL(time_t start);
Chart decode(NSData *archive,time_t asOf,NSString *__autoreleasing *reason);
Chart cached();
bool stored();
bool remember(NSData *archive,const Chart& data);
void forget();
inline Chart localAtlas;
inline Chart local(){
    auto p=std::atomic_load(&localAtlas);
    return p&&p->current(time(nullptr))?p:nullptr;
}
inline Chart load(NSString *){
    if(auto p=local())return p;
    if(auto p=cached()){std::atomic_store(&localAtlas,p);return p;}
    return std::make_shared<Atlas>();
}
// Converting whole feet to scene metres and back can put an exact
// shelf boundary a few ulps below its nominal value.
inline int sliceFeet(double msl){return std::max(0,int(std::floor(msl+1.e-7)));}
// -1 = every layer, -2 = lower airspace with a base below 6,000 ft.
// At a shared level the shelf starting at that level has priority.
inline bool visible(const Volume& v,int level,int mask){
    // A plan outline covers a whole footprint. Retain it where an AGL top
    // could intersect the slice. The pin, hover readout and profile use terrain.
    return (mask&(1<<v.group))&&(level==-1||(level==-2?v.lo<6000:v.lo<=level&&level<v.maximum()));
}
inline bool atGround(const Volume& v,int level,int mask,double ground){
    if(!(mask&(1<<v.group)))return false;
    if(level==-1)return true;
    if(!v.baseAGL&&!v.topAGL)return visible(v,level,mask);
    ground=std::max(0.,ground);
    if(level==-2)return v.floorAt(ground)<6000;
    double probe=level==0?ground:double(level);
    return v.floorAt(ground)<=probe&&probe<v.topAt(ground);
}
inline NSArray* levels(int height){
    return @[@"Bases below 6,000 ft",@"All heights",[NSString stringWithFormat:@"Glider  ·  %d ft MSL",height],
             @"Surface",@"1,000 ft MSL",@"1,500 ft MSL",@"2,000 ft MSL",@"2,500 ft MSL",@"3,000 ft MSL",
             @"3,500 ft MSL",@"4,000 ft MSL",@"4,500 ft MSL",@"5,000 ft MSL",@"5,500 ft MSL",@"6,000 ft MSL",
             @"7,000 ft MSL",@"8,000 ft MSL",@"10,000 ft MSL",@"12,000 ft MSL",@"15,000 ft MSL"];
}
inline int level(int index,int height){
    int list[]={-2,-1,height,0,1000,1500,2000,2500,3000,3500,4000,4500,5000,5500,6000,7000,8000,10000,12000,15000};
    return list[std::clamp(index,0,19)];
}
inline NSColor* rgb(unsigned c,double a=1.){
    return [NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:a];
}
struct Plot {
    double east,north,scale,w,h;
    NSPoint point(NSPoint p)const{return {(p.x-east)/scale+w*.5,(p.y-north)/scale+h*.5};}
    NSRect area()const{return NSMakeRect(east-scale*w*.5,north-scale*h*.5,scale*w,scale*h);}
    NSBezierPath* path(const Lines& lines,bool close)const{
        auto p=[NSBezierPath bezierPath];p.windingRule=NSWindingRuleEvenOdd;
        p.lineJoinStyle=NSLineJoinStyleRound;
        for(auto& ring:lines){
            [p moveToPoint:point(ring[0])];
            for(size_t i=1;i<ring.size();++i)[p lineToPoint:point(ring[i])];
            if(close)[p closePath];
        }
        return p;
    }
    void paint(const Atlas& data,int level,int mask,const NSPoint *pin=nullptr,bool lcd=false)const{
        NSRect viewport=area();
        for(int pass=0;pass<2;++pass)for(auto& v:data.zones){
            if(!NSIntersectsRect(viewport,v.rect)||!visible(v,level,mask))continue;
            double size=std::max(v.rect.size.width,v.rect.size.height)/scale;
            if(size<1.3)continue;
            bool focus=pin&&v.contains(*pin);
            if(pass==0){
                [rgb(v.colour(),focus?.21:lcd?.11:v.group==1?.115:.071) setFill];
                [path(v.fill,true) fill];continue;
            }
            auto edge=path(v.edges,false);
            CGFloat dash[]={v.group==3?2.4:6.,v.group==3?2.6:3.};
            if(v.group>=2)[edge setLineDash:dash count:2 phase:0];
            edge.lineWidth=focus?3.6:lcd?3.:size<16?1.65:2.55;
            [rgb(0x122234,lcd?.85:.68) setStroke];[edge stroke];
            edge.lineWidth=focus?2.25:lcd?1.85:size<16?.9:1.35;
            [rgb(v.colour(),focus?1.:.94) setStroke];[edge stroke];
        }
    }
};
} // namespace skychart
