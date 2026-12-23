#pragma once
// Terrain, names and turnpoints use the same local grid as the flight.
// A planning aid for this simulator, without real airspace or navigation data.
#include "CupImport.hpp"
#include "Task.hpp"
namespace planning {
using instrument::Site;
using instrument::Task;
enum Type { town, hill, ridge, bga, personal, airfield };
struct Entry {Site p{}; Type type=town; int pop=0;};
inline NSString *name(const Site& p){return [NSString stringWithUTF8String:p.name];}
inline NSString *code(const Site& p){return [NSString stringWithUTF8String:p.code];}
inline NSString *kind(Type t){
    return @[@"Place",@"Landmark",@"Ridge",@"BGA",@"CUP",@"Airfield"][t];
}
inline NSString *const key=@"SoaringTask1";
inline NSArray* encode(const Task& task){
    NSMutableArray *out=[NSMutableArray array];
    for(const auto& p:task.points)[out addObject:@[name(p),code(p),@(p.x),@(p.y)]];
    return out;
}
inline Task decode(NSArray *rows,const Land& land){
    Task task;
    if(![rows isKindOfClass:NSArray.class]||rows.count>Task::capacity)return task;
    for(NSArray *row in rows){
        if(![row isKindOfClass:NSArray.class]||row.count!=4||
           ![row[0] isKindOfClass:NSString.class]||![row[1] isKindOfClass:NSString.class]||
           ![row[2] isKindOfClass:NSNumber.class]||![row[3] isKindOfClass:NSNumber.class])return {};
        Site p{};p.x=[row[2] doubleValue];p.y=[row[3] doubleValue];
        if(!land.within(p.x,p.y)||![row[0] length]||
           strlcpy(p.name,[row[0] UTF8String],sizeof p.name)>=sizeof p.name||
           strlcpy(p.code,[row[1] UTF8String],sizeof p.code)>=sizeof p.code)return {};
        task.points.push_back(p);
    }
    return task;
}
inline Task restore(const Land& land){return decode([NSUserDefaults.standardUserDefaults arrayForKey:key],land);}
inline void save(const Task& task){[NSUserDefaults.standardUserDefaults setObject:encode(task) forKey:key];}
inline std::vector<Entry> catalogue(const Land& land,NSString *path){
    std::vector<Entry> out;
    std::set<std::string> mine;
    for(auto& p:cup::personal)mine.insert(p.code);
    for(int i=0;i<instrument::siteCount;i++){
        const Site& p=instrument::sites[i];
        if(!land.within(p.x,p.y))continue;
        auto t=i<instrument::ridgeCount?ridge:i<instrument::baseCount?airfield:mine.count(p.code)?personal:bga;
        out.push_back({p,t,0});
    }
    if(!out.empty()&&!out.front().p.code[0]){
        strcpy(out.front().p.code,"R00");strcpy(out.front().p.name,"Chanctonbury Ring");
    }
    NSString *input=path?[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil]:nil;
    for(NSString *line in [input componentsSeparatedByString:@"\n"]){
        if(!line.length||[line hasPrefix:@"#"])continue;
        NSArray<NSString*> *v=[line componentsSeparatedByString:@"\t"];
        if(v.count!=6||!v[1].length)continue;
        Site p{};
        if(!cup::locate(land,v[2].doubleValue,v[3].doubleValue,p.x,p.y))continue;
        if(strlcpy(p.name,v[1].UTF8String,sizeof p.name)>=sizeof p.name)continue;
        strlcpy(p.code,v[5].UTF8String,sizeof p.code);
        out.push_back({p,[v[4] hasPrefix:@"PPL"]?town:hill,v[0].intValue});
    }
    return out;
}
inline bool show(const Entry& e,int filter){
    return !filter||(filter==1?(e.type==bga||e.type==personal):e.type==town||e.type==hill||e.type==ridge||e.type==airfield);
}
inline std::vector<int> search(const std::vector<Entry>& list,NSString *query,int filter){
    NSString* q=cup::trim(query);
    std::vector<std::pair<int,int>> hits;
    if(!q.length)return {};
    for(size_t i=0;i<list.size();i++){
        const auto& e=list[i];if(!show(e,filter))continue;
        auto n=name(e.p),c=code(e.p);
        auto match=[&](NSString *s){
            return [s rangeOfString:q options:NSCaseInsensitiveSearch|NSDiacriticInsensitiveSearch];
        };
        NSRange a=match(n),b=match(c);
        if(a.location==NSNotFound&&b.location==NSNotFound)continue;
        int score=b.length==c.length&&b.length?0:a.length==n.length?1:a.location==0?2:b.location==0?3:4;
        hits.emplace_back(score,int(i));
    }
    std::sort(hits.begin(),hits.end());
    std::vector<int> out;for(auto h:hits)out.push_back(h.second);
    return out;
}
// North-up shaded relief, generated once per planning session. Estimate
// slopes from neighbouring cells of a 60 m overview of the flight terrain.
inline NSImage* relief(const Land& land){
    constexpr int W=1800,H=1007;
    auto bmp=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:W pixelsHigh:H
        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
        bytesPerRow:W*4 bitsPerPixel:32];
    if(!bmp)return nil;
    std::vector<float> z(W*H);
    for(int j=0;j<H;++j)for(int i=0;i<W;++i)
        z[j*W+i]=land.height(RangeGrid::west+(i+.5)*108000./W,RangeGrid::north-(j+.5)*60400./H);
    auto data=bmp.bitmapData;
    for(int j=0;j<H;++j)for(int i=0;i<W;++i){
        int k=j*W+i;double h=z[k];
        double de=z[k+(i<W-1)]-z[k-(i>0)],ds=z[k+W*(j<H-1)]-z[k-W*(j>0)];
        double sun=std::clamp(.93+.021*(de+ds),.48,1.55);
        double t=std::clamp(h/245.,0.,1.),p=std::clamp((h-85.)/160.,0.,1.);
        auto byte=[](double val){return (uint8_t)std::clamp(val,0.,255.);};
        auto q=data+4*k;
        if(!RangeGrid::inside(RangeGrid::west+(i+.5)*108000./W,RangeGrid::north-(j+.5)*60400./H)){
            memset(q,0,4);continue;
        }
        if(h<.45){q[0]=21;q[1]=57;q[2]=80;}
        else{
            double contour=std::max(0.,1.-std::abs(std::remainder(h,50.))/1.8);
            sun*=1.-.14*contour;
            q[0]=byte(sun*(46+51*t+73*p));q[1]=byte(sun*(88+48*t+20*p));q[2]=byte(sun*(88+4*t+16*p));
        }
        q[3]=255;
    }
    NSImage *image=[[NSImage alloc]initWithSize:NSMakeSize(W,H)];
    [image addRepresentation:bmp];return image;
}
inline NSColor *rgb(int c,double alpha=1.){
    return [NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:alpha];
}
inline void label(NSString *text,NSPoint at,double size,NSColor *ink,bool centred=false,CGFloat weight=NSFontWeightMedium){
    auto font=[NSFont systemFontOfSize:size weight:weight];
    NSDictionary *attr=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink};
    if(centred)at.x-=[text sizeWithAttributes:attr].width*.5;
    [text drawAtPoint:at withAttributes:attr];
}
inline void stroke(NSPoint a,NSPoint b,NSColor *c,double w){
    NSBezierPath *p=[NSBezierPath bezierPath];[p moveToPoint:a];[p lineToPoint:b];
    [c setStroke];p.lineWidth=w;[p stroke];
}
inline void dot(NSPoint p,double r,NSColor *c){
    [c setFill];[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x-r,p.y-r,r*2,r*2)] fill];
}
}
